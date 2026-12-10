// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 XODK contributors

// Xbox Kodi file transfers, adapted from the XODK dashboard.

#include "ftp_server.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <xodk/network/network.h>
#include <algorithm>
#include <atomic>
#include <vector>
#include <utility>
#include "utils/log.h"
#include "disk_transfers.hpp"
#include "file_system.hpp"

namespace kodi::ftp {

using file_system::PathParts;

namespace {

// How long a client may say nothing on its control connection, and a data connection may stall, before it is closed.
constexpr int CONTROL_IDLE_SECONDS = 30 * 60;
constexpr int DATA_STALL_SECONDS = 60;
// How long a passive data connection is waited for.
constexpr int PASSIVE_WAIT_SECONDS = 20;
constexpr uint16_t CONTROL_PORT = 21;
constexpr int MAX_SESSIONS = 3;
std::mutex lifecycle;
std::thread listenerThread;
std::string username, password;
std::mutex statusMutex;
Status status;

std::string ToUpper(std::string text)
{
    for (char &character : text) {
        if (character >= 'a' && character <= 'z')
            character = static_cast<char>(character - 'a' + 'A');
    }
    return text;
}

// lwIP descriptors stay on their owning thread until all I/O has stopped.
// Bounded waits let Kodi disable the service or leave the title with clients connected.
std::atomic<bool> stopping{true};

bool NonBlocking(int fd)
{
    return fcntl(fd, F_SETFL, O_NONBLOCK) == 0;
}

bool WaitReady(int fd, bool writing, int seconds)
{
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    while (!stopping.load() && std::chrono::steady_clock::now() < until) {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd, &set);
        timeval delay{0, 250000};
        int result = select(fd + 1, writing ? nullptr : &set, writing ? &set : nullptr, nullptr, &delay);
        if (result != 0)
            return result > 0;
    }
    return false;
}

ssize_t Receive(int fd, void* buffer, size_t length, int idleSeconds)
{
    while (!stopping.load()) {
        const auto result = recv(fd, buffer, length, 0);
        if (result >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK))
            return result;
        if (!WaitReady(fd, false, idleSeconds))
            break;
    }
    return -1;
}

void CloseSocket(int fd)
{
    if (fd >= 0)
        close(fd);
}

// One owner per accepted transfer, including final disk flush and socket cleanup.
class ActiveTransfer {
public:
    explicit ActiveTransfer(int& count) : count(count) {
        std::lock_guard guard(statusMutex);
        ++count;
    }
    ~ActiveTransfer() {
        std::lock_guard guard(statusMutex);
        --count;
    }
    ActiveTransfer(const ActiveTransfer&) = delete;
    ActiveTransfer& operator=(const ActiveTransfer&) = delete;

private:
    int& count;
};

// One client's control connection and what it has set up.
class Session {
public:
    Session(int control, std::string peer) : control(control), peer(std::move(peer)) {}

    void Run()
    {
        Reply(220, "Kodi Omega Xbox FTP ready");
        std::string line;
        while (ReadLine(&line)) {
            if (line.empty())
                continue;
            if (ToUpper(line.substr(0, 4)) == "QUIT") {
                Reply(221, "Bye");
                break;
            }
            Command(line);
        }
        ClosePassive();
    }

private:
    // --- The control connection

    void Reply(int code, const char *format, ...) __attribute__((format(printf, 3, 4)))
    {
        char line[512];
        int length = std::snprintf(line, sizeof(line), "%d ", code);
        va_list arguments;
        va_start(arguments, format);
        length += std::vsnprintf(line + length, sizeof(line) - static_cast<size_t>(length) - 2, format, arguments);
        va_end(arguments);
        if (length > static_cast<int>(sizeof(line)) - 3)
            length = static_cast<int>(sizeof(line)) - 3;
        line[length++] = '\r';
        line[length++] = '\n';
        SendAll(control, line, static_cast<size_t>(length));
    }

    static bool SendAll(int socket, const char *data, size_t length)
    {
        while (length > 0 && !stopping.load()) {
            ssize_t sent = send(socket, data, length, 0);
            if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK) && WaitReady(socket, true, DATA_STALL_SECONDS))
                continue;
            if (sent <= 0)
                return false;
            data += sent;
            length -= static_cast<size_t>(sent);
        }
        return length == 0;
    }

    // The next command line, without its CR LF; false when the client is gone or sends a line too long.
    bool ReadLine(std::string *line)
    {
        constexpr size_t LONGEST_LINE = 4096;
        for (;;) {
            size_t end = pending.find('\n');
            if (end != std::string::npos) {
                *line = pending.substr(0, end);
                pending.erase(0, end + 1);
                if (!line->empty() && line->back() == '\r')
                    line->pop_back();
                return true;
            }
            char chunk[512];
            ssize_t received = Receive(control, chunk, sizeof(chunk), CONTROL_IDLE_SECONDS);
            if (received <= 0)
                return false;
            pending.append(chunk, static_cast<size_t>(received));
            if (pending.size() > LONGEST_LINE)
                return false;
        }
    }

    // --- Data connections

    void ClosePassive()
    {
        CloseSocket(passive);
        passive = -1;
    }

    // PASV and EPSV: a listening socket on a port lwIP picks (49152-65535, skipping ports still in TIME_WAIT: a closed
    // data connection keeps its port two minutes, and OXOS's first fixed set of 100 ports ran out copying many small files).
    void Passive(bool extended)
    {
        ClosePassive();
        haveActive = false;
        sockaddr_in local{};
        socklen_t localLength = sizeof(local);
        getsockname(control, reinterpret_cast<sockaddr *>(&local), &localLength);
        int listener = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in any{};
        any.sin_family = AF_INET;
        any.sin_addr.s_addr = htonl(INADDR_ANY);
        sockaddr_in bound{};
        socklen_t boundLength = sizeof(bound);
        if (listener < 0 || !NonBlocking(listener) || bind(listener, reinterpret_cast<sockaddr *>(&any), sizeof(any)) != 0 || listen(listener, 1) != 0
            || getsockname(listener, reinterpret_cast<sockaddr *>(&bound), &boundLength) != 0) {
            CloseSocket(listener);
            Reply(425, "No data port free");
            return;
        }
        passive = listener;
        unsigned port = ntohs(bound.sin_port);
        uint32_t address = ntohl(local.sin_addr.s_addr);
        if (extended)
            Reply(229, "Entering Extended Passive Mode (|||%u|)", port);
        else
            Reply(227, "Entering Passive Mode (%u,%u,%u,%u,%u,%u)", address >> 24, address >> 16 & 255, address >> 8 & 255, address & 255, port >> 8,
                  port & 255);
    }

    // The data connection for a transfer; -1 (and 425 sent) when there is none.
    int OpenData()
    {
        int data = -1;
        if (passive >= 0) {
            sockaddr_in remote{};
            socklen_t remoteSize = sizeof(remote);
            if (WaitReady(passive, false, PASSIVE_WAIT_SECONDS)) {
                data = accept(passive, reinterpret_cast<sockaddr*>(&remote), &remoteSize);
                if (data >= 0 && remote.sin_addr.s_addr != inet_addr(peer.c_str())) {
                    CloseSocket(data);
                    data = -1;
                }
            }
            ClosePassive();
        } else if (haveActive) {
            data = socket(AF_INET, SOCK_STREAM, 0);
            if (data >= 0) {
                bool connected = NonBlocking(data);
                if (connected && connect(data, reinterpret_cast<sockaddr*>(&active), sizeof(active)) != 0) {
                    int error = 0;
                    socklen_t length = sizeof(error);
                    connected = errno == EINPROGRESS && WaitReady(data, true, DATA_STALL_SECONDS) &&
                                getsockopt(data, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && error == 0;
                }
                if (!connected) {
                    CloseSocket(data);
                    data = -1;
                }
            }
            haveActive = false;
        }
        if (data < 0) {
            Reply(425, "Use PASV or PORT first");
            return -1;
        }
        if (!NonBlocking(data)) {
            CloseSocket(data);
            Reply(425, "Cannot configure data connection");
            return -1;
        }
        return data;
    }

    // --- Paths

    bool Resolve(const std::string &argument, PathParts *parts)
    {
        if (file_system::ResolvePath(folder, argument, parts))
            return true;
        Reply(553, "Invalid path");
        return false;
    }

    // --- Listings

    enum class ListFormat : uint8_t {
        LIST,  // ls -l lines
        NLST,  // names only
        MLSD,  // RFC 3659 facts
    };

    std::string FormatEntry(const file_system::FolderEntry &entry, ListFormat format, time_t now)
    {
        char line[400];
        if (format == ListFormat::NLST) {
            std::snprintf(line, sizeof(line), "%s\r\n", entry.name.c_str());
        } else if (format == ListFormat::MLSD) {
            std::snprintf(line, sizeof(line), "type=%s;size=%lld;modify=%s; %s\r\n", entry.isDirectory ? "dir" : "file", static_cast<long long>(entry.size),
                          file_system::FormatMachineTime(entry.written).c_str(), entry.name.c_str());
        } else {
            std::snprintf(line, sizeof(line), "%s 1 xbox xbox %13lld %s %s\r\n", entry.isDirectory ? "drwxrwxrwx" : "-rw-rw-rw-",
                          static_cast<long long>(entry.size), file_system::FormatListTime(entry.written, now).c_str(), entry.name.c_str());
        }
        return line;
    }

    void SendList(const std::string &argument, ListFormat format)
    {
        // ls options (LIST -la) are skipped.
        std::string path = argument;
        while (!path.empty() && path[0] == '-') {
            size_t space = path.find(' ');
            path = space == std::string::npos ? "" : path.substr(space + 1);
        }
        PathParts parts;
        if (!Resolve(path, &parts))
            return;
        std::vector<file_system::FolderEntry> entries;
        file_system::EntryInfo info = file_system::GetEntryInfo(parts);
        if (info.exists && !info.isDirectory) {
            entries.push_back(file_system::FolderEntry{parts.back(), false, info.size, info.written});
        } else if (!info.exists || file_system::ListFolder(parts, &entries)) {
            Reply(550, "No such folder");
            return;
        }
        int data = OpenData();
        if (data < 0)
            return;
        Reply(150, "Listing %s", file_system::FormatFtpPath(parts).c_str());
        time_t now = std::time(nullptr);
        std::string text;
        for (const file_system::FolderEntry &entry : entries)
            text += FormatEntry(entry, format, now);
        bool sent = SendAll(data, text.data(), text.size());
        CloseSocket(data);
        if (!sent) {
            Reply(426, "Connection lost");
            return;
        }
        Reply(226, "%u entries", static_cast<unsigned>(entries.size()));
    }

    void SendFacts(const std::string &argument)
    {
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        file_system::EntryInfo info = file_system::GetEntryInfo(parts);
        if (!info.exists) {
            Reply(550, "No such file or folder");
            return;
        }
        char text[400];
        std::snprintf(text, sizeof(text), "250-Listing\r\n type=%s;size=%lld;modify=%s; %s\r\n250 End\r\n", info.isDirectory ? "dir" : "file",
                      static_cast<long long>(info.size), file_system::FormatMachineTime(info.written).c_str(), file_system::FormatFtpPath(parts).c_str());
        SendAll(control, text, std::strlen(text));
    }

    // --- Transfers

    void Retrieve(const std::string &argument)
    {
        // A failed transfer must consume its restart marker too. Otherwise a
        // later file on the same connection silently starts partway through.
        int64_t offset = std::exchange(restartOffset, 0);
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        int file = parts.size() < 2 ? -1 : open(file_system::FormatDrivePath(parts).c_str(), O_RDONLY);
        if (file < 0) {
            Reply(550, "%s", file_system::DescribeError(std::error_code(parts.size() < 2 ? ENOENT : errno, std::generic_category())).c_str());
            return;
        }
        struct stat info{};
        if (offset > 0 && (fstat(file, &info) != 0 || offset > info.st_size ||
                           lseek(file, static_cast<off_t>(offset), SEEK_SET) < 0)) {
            close(file);
            Reply(550, "Cannot start at %lld", static_cast<long long>(offset));
            return;
        }
        int data = OpenData();
        if (data < 0) {
            close(file);
            return;
        }
        ActiveTransfer transfer(status.downloads);
        bool complete = true;
        int readError = 0;
        {
            // The reader ends and frees its blocks before the file closes.
            DiskReader reader;
            if (!reader.Start(file)) {
                close(file);
                CloseSocket(data);
                Reply(451, "Out of memory");
                return;
            }
            Reply(150, "Sending %s", parts.back().c_str());
            for (;;) {
                size_t length = 0;
                char *block = reader.TakeBlock(&length);
                if (block == nullptr || length == 0) {
                    complete = block != nullptr;
                    readError = reader.Error();
                    break;
                }
                bool sent = SendAll(data, block, length);
                reader.ReturnBlock();
                if (!sent) {
                    complete = false;
                    break;
                }
                offset += static_cast<int64_t>(length);
            }
        }
        close(file);
        CloseSocket(data);
        if (!complete) {
            Reply(426, "%s", readError != 0 ? file_system::DescribeError(std::error_code(readError, std::generic_category())).c_str() : "Transfer failed");
            return;
        }
        Reply(226, "Done");
    }

    // STOR and APPE; after REST the file is written from that offset (opened as it is, not emptied).
    void Store(const std::string &argument, bool append)
    {
        const int64_t offset = std::exchange(restartOffset, 0);
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        if (!file_system::IsWritablePath(parts)) {
            Reply(553, "Path is read-only");
            return;
        }
        int data = OpenData();
        if (data < 0)
            return;
        // A resumed upload requires an existing prefix. Losing the original
        // file between SIZE and STOR must not create a zero-filled movie.
        const int flags = append ? O_CREAT : offset > 0 ? 0 : O_CREAT | O_TRUNC;
        int file = open(file_system::FormatDrivePath(parts).c_str(), O_WRONLY | flags, 0666);
        if (file < 0) {
            const int error = errno;
            CloseSocket(data);
            Reply(550, "%s", file_system::DescribeError(std::error_code(error, std::generic_category())).c_str());
            return;
        }
        struct stat info{};
        if ((!append && offset > 0 && (fstat(file, &info) != 0 || offset > info.st_size)) ||
            lseek(file, append ? 0 : offset, append ? SEEK_END : SEEK_SET) < 0) {
            close(file);
            CloseSocket(data);
            Reply(550, "Cannot seek");
            return;
        }
        ActiveTransfer transfer(status.uploads);
        int64_t total = 0;
        bool connectionKept = true;
        int writeError = 0;
        {
            DiskWriter writer;
            if (!writer.Start(file)) {
                close(file);
                CloseSocket(data);
                Reply(451, "Out of memory");
                return;
            }
            Reply(150, "Receiving %s", parts.back().c_str());
            for (bool more = true; more;) {
                char *block = writer.TakeBlock();
                if (block == nullptr)
                    break;
                // Whole blocks: large disk writes.
                size_t filled = 0;
                while (filled < BLOCK_BYTES) {
                    ssize_t received = Receive(data, block + filled, BLOCK_BYTES - filled, DATA_STALL_SECONDS);
                    if (received <= 0) {
                        more = false;
                        connectionKept = received == 0;
                        break;
                    }
                    filled += static_cast<size_t>(received);
                }
                if (filled == 0) {
                    writer.ReturnBlock();
                    continue;
                }
                writer.QueueBlock(filled);
                total += static_cast<int64_t>(filled);
            }
            writeError = writer.Finish();
        }
        if (fsync(file) != 0 && writeError == 0)
            writeError = errno;
        close(file);
        CloseSocket(data);
        if (writeError != 0) {
            std::string reason = file_system::DescribeError(std::error_code(writeError, std::generic_category()));
            Reply(552, "%s", reason.c_str());
            return;
        }
        if (!connectionKept) {
            Reply(426, "Connection lost");
            return;
        }
        Reply(226, "Stored %lld bytes", static_cast<long long>(total));
    }

    // --- Files and folders

    void Delete(const std::string &argument, bool directory)
    {
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        std::error_code error = file_system::DeleteEntry(parts, directory);
        if (error) {
            Reply(550, "%s", file_system::DescribeError(error).c_str());
            return;
        }
        Reply(250, "Deleted");
    }

    void MakeFolder(const std::string &argument)
    {
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        std::error_code error = file_system::MakeFolder(parts);
        if (error) {
            Reply(550, "%s", file_system::DescribeError(error).c_str());
            return;
        }
        Reply(257, "\"%s\" created", file_system::FormatFtpPath(parts).c_str());
    }

    void RenameFrom(const std::string &argument)
    {
        PathParts parts;
        haveRenameFrom = false;
        if (!Resolve(argument, &parts))
            return;
        if (parts.size() < 2 || !file_system::GetEntryInfo(parts).exists) {
            Reply(550, "No such file or folder");
            return;
        }
        renameFrom = parts;
        haveRenameFrom = true;
        Reply(350, "Ready for RNTO");
    }

    void RenameTo(const std::string &argument)
    {
        if (!haveRenameFrom) {
            Reply(503, "RNFR first");
            return;
        }
        haveRenameFrom = false;
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        std::error_code error = file_system::MoveEntry(renameFrom, parts);
        if (error) {
            Reply(550, "%s", file_system::DescribeError(error).c_str());
            return;
        }
        Reply(250, "Renamed");
    }

    void ChangeFolder(const std::string &argument)
    {
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        file_system::EntryInfo info = file_system::GetEntryInfo(parts);
        if (!info.exists || !info.isDirectory) {
            Reply(550, "No such folder");
            return;
        }
        folder = parts;
        Reply(250, "Now in %s", file_system::FormatFtpPath(folder).c_str());
    }

    void SendSize(const std::string &argument, bool time)
    {
        PathParts parts;
        if (!Resolve(argument, &parts))
            return;
        file_system::EntryInfo info = file_system::GetEntryInfo(parts);
        if (!info.exists || info.isDirectory)
            Reply(550, "No such file");
        else if (time)
            Reply(213, "%s", file_system::FormatMachineTime(info.written).c_str());
        else
            Reply(213, "%lld", static_cast<long long>(info.size));
    }

    void SetActive(const std::string &argument)
    {
        unsigned values[6];
        if (std::sscanf(argument.c_str(), "%u,%u,%u,%u,%u,%u", &values[0], &values[1], &values[2], &values[3], &values[4], &values[5]) != 6) {
            Reply(501, "Bad PORT");
            return;
        }
        ClosePassive();
        active = {};
        active.sin_family = AF_INET;
        active.sin_addr.s_addr = htonl(values[0] << 24 | values[1] << 16 | values[2] << 8 | values[3]);
        active.sin_port = htons(static_cast<uint16_t>(values[4] << 8 | values[5]));
        if (std::any_of(std::begin(values), std::end(values), [](unsigned v) { return v > 255; })
            || active.sin_addr.s_addr != inet_addr(peer.c_str()) || ntohs(active.sin_port) < 1024) {
            haveActive = false;
            Reply(501, "Use a data port on the control client");
            return;
        }
        haveActive = true;
        Reply(200, "PORT OK");
    }

    // --- Commands

    void Command(const std::string &line)
    {
        size_t space = line.find(' ');
        std::string verb = ToUpper(line.substr(0, space));
        std::string argument = space == std::string::npos ? "" : line.substr(space + 1);
        if (verb != "RNTO" && verb != "RNFR")
            haveRenameFrom = false;

        if (verb == "USER") {
            authenticated = false;
            selectedUser = argument == username;
            Reply(331, "Password required");
        } else if (verb == "PASS") {
            authenticated = selectedUser && argument == password;
            Reply(authenticated ? 230 : 530, authenticated ? "Logged in" : "Login incorrect");
        } else if (!authenticated) {
            Reply(530, "Log in with USER and PASS");
        } else if (verb == "SYST") {
            Reply(215, "UNIX Type: L8");
        } else if (verb == "FEAT") {
            constexpr char FEATURES[] = "211-Features:\r\n SIZE\r\n MDTM\r\n AVBL\r\n REST STREAM\r\n PASV\r\n EPSV\r\n MLST type*;size*;modify*;\r\n211 End\r\n";
            SendAll(control, FEATURES, sizeof(FEATURES) - 1);
        } else if (verb == "AVBL") {
            PathParts parts;
            if (!Resolve(argument, &parts))
                return;
            const auto bytes = file_system::AvailableBytes(parts);
            if (bytes)
                Reply(213, "%llu", static_cast<unsigned long long>(*bytes));
            else
                Reply(550, "Select a mounted drive or folder");
        } else if (verb == "ALLO") {
            Reply(200, "OK");
        } else if (verb == "OPTS" || verb == "MODE" || verb == "STRU" || verb == "NOOP") {
            Reply(200, "OK");
        } else if (verb == "TYPE") {
            Reply(200, "Type set (always binary)");
        } else if (verb == "PWD" || verb == "XPWD") {
            Reply(257, "\"%s\" is the current folder", file_system::FormatFtpPath(folder).c_str());
        } else if (verb == "CWD" || verb == "XCWD") {
            ChangeFolder(argument);
        } else if (verb == "CDUP" || verb == "XCUP") {
            ChangeFolder("..");
        } else if (verb == "PASV") {
            Passive(false);
        } else if (verb == "EPSV") {
            Passive(true);
        } else if (verb == "PORT") {
            SetActive(argument);
        } else if (verb == "LIST") {
            SendList(argument, ListFormat::LIST);
        } else if (verb == "NLST") {
            SendList(argument, ListFormat::NLST);
        } else if (verb == "MLSD") {
            SendList(argument, ListFormat::MLSD);
        } else if (verb == "MLST") {
            SendFacts(argument);
        } else if (verb == "RETR") {
            Retrieve(argument);
        } else if (verb == "STOR") {
            Store(argument, false);
        } else if (verb == "APPE") {
            Store(argument, true);
        } else if (verb == "REST") {
            restartOffset = 0;
            char* end = nullptr;
            errno = 0;
            const auto offset = std::strtoll(argument.c_str(), &end, 10);
            if (errno == ERANGE || end == argument.c_str() || *end || offset < 0) {
                Reply(501, "Invalid restart offset");
                return;
            }
            restartOffset = offset;
            Reply(350, "Restarting at %lld", static_cast<long long>(restartOffset));
        } else if (verb == "SIZE") {
            SendSize(argument, false);
        } else if (verb == "MDTM") {
            SendSize(argument, true);
        } else if (verb == "DELE") {
            Delete(argument, false);
        } else if (verb == "RMD" || verb == "XRMD") {
            Delete(argument, true);
        } else if (verb == "MKD" || verb == "XMKD") {
            MakeFolder(argument);
        } else if (verb == "RNFR") {
            RenameFrom(argument);
        } else if (verb == "RNTO") {
            RenameTo(argument);
        } else if (verb == "ABOR") {
            Reply(226, "Nothing to abort");

        } else {
            Reply(502, "%s not implemented", verb.c_str());
        }
    }

    bool selectedUser = false;
    bool authenticated = false;
    int control;                   // the control connection
    std::string peer;              // the client's address, for the log
    PathParts folder;              // the current folder (CWD)
    int passive = -1;              // the listening data socket (PASV, EPSV)
    sockaddr_in active{};          // the PORT address
    bool haveActive = false;
    int64_t restartOffset = 0;     // REST
    bool haveRenameFrom = false;   // RNFR
    PathParts renameFrom;
    std::string pending;           // received control bytes that are not a whole line yet
};

void RunSession(int control, std::string peer)
{
    {
        Session session(control, peer);
        session.Run();
    }
    CloseSocket(control);
    std::lock_guard guard(statusMutex);
    --status.connections;
}

void RunServer()
{
    while (!stopping.load()) {
        if (xodk_network_initialize(nullptr) == XODK_NETWORK_INITIALIZE_SUCCESS)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    if (stopping.load())
        return;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    int reuse = 1;
    sockaddr_in any{};
    any.sin_family = AF_INET;
    any.sin_port = htons(CONTROL_PORT);
    any.sin_addr.s_addr = htonl(INADDR_ANY);
    if (listener >= 0)
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    if (listener < 0 || !NonBlocking(listener) || bind(listener, reinterpret_cast<sockaddr *>(&any), sizeof(any)) != 0 || listen(listener, 4) != 0) {
        CloseSocket(listener);
        CLog::Log(LOGERROR, "Xbox FTP cannot listen on port 21");
        return;
    }
    {
        std::lock_guard guard(statusMutex);
        status.listening = true;
    }
    CLog::Log(LOGINFO, "Xbox FTP listening on {}:{}", GetListeningAddress(), CONTROL_PORT);
    while (!stopping.load()) {
        if (!WaitReady(listener, false, 1))
            continue;
        sockaddr_in from{};
        socklen_t fromLength = sizeof(from);
        int control = accept(listener, reinterpret_cast<sockaddr *>(&from), &fromLength);
        if (control < 0)
            continue;
        if (GetStatus().connections >= MAX_SESSIONS) {
            constexpr char BUSY[] = "421 Too many connections\r\n";
            send(control, BUSY, sizeof(BUSY) - 1, 0);
            CloseSocket(control);
            continue;
        }
        int one = 1;
        setsockopt(control, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        if (!NonBlocking(control)) {
            CloseSocket(control);
            continue;
        }
        char peerText[INET_ADDRSTRLEN] = "?";
        inet_ntop(AF_INET, &from.sin_addr, peerText, sizeof(peerText));
        {
            std::lock_guard guard(statusMutex);
            ++status.connections;
        }
        std::thread(RunSession, control, std::string(peerText)).detach();
    }
    {
        std::lock_guard guard(statusMutex);
        status.listening = false;
    }
    CloseSocket(listener);
}

void WaitForStop()
{
    if (listenerThread.joinable())
        listenerThread.join();
    while (GetStatus().connections != 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    password.clear();
}

}  // namespace

Status GetStatus()
{
    std::lock_guard guard(statusMutex);
    Status snapshot = status;
    snapshot.listening = snapshot.listening && !stopping.load();
    return snapshot;
}

std::string GetListeningAddress()
{
    if (!GetStatus().listening)
        return {};
    xodk_network_interface_addresses addresses{};
    xodk_network_get_addresses(&addresses);
    if (!addresses.link_up)
        return {};
    char address[XODK_IPV4_ADDRESS_TEXT_BYTES];
    return xodk_network_format_address(addresses.address, address);
}

void Start(const std::string& user, const std::string& pass)
{
    std::lock_guard guard(lifecycle);
    if (user.empty() || pass.empty() || !stopping.load())
        return;
    WaitForStop();
    username = user;
    password = pass;
    stopping = false;
    listenerThread = std::thread(RunServer);
}

void Stop(bool wait)
{
    std::lock_guard guard(lifecycle);
    stopping.store(true);
    if (wait)
        WaitForStop();
}

} // namespace kodi::ftp
