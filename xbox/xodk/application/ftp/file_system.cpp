// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 XODK contributors

// The FTP server's view of the drives (file_system.hpp), on the C library's file calls (<sys/stat.h>, <unistd.h>) and
// xodk::console::storage. LIST's lines follow ls -l's long format, MLSD's and MDTM's times RFC 3659.

#include "file_system.hpp"

#include "platform/xbox/storage/XboxStorageProvider.h"

#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>
#include <xodk/console/storage.hpp>

namespace kodi::ftp::file_system {

namespace {

// What a file with no time (a zero written time) shows: 2014-01-01, as a date no file on the console has.
constexpr time_t NO_TIME_SHOWN = 1388534400;

bool IsDriveListed(char letter)
{
    if (letter == 'D')
        return CXboxStorageProvider::HasReadableDisc();
    for (const char *drive = DRIVE_LETTERS; *drive != '\0'; drive++) {
        if (*drive == letter && xodk::console::storage::IsDriveMounted(letter)) {
            char root[] = {letter, ':', '\\', '\0'};
            struct stat status{};
            return stat(root, &status) == 0 && S_ISDIR(status.st_mode);
        }
    }
    return false;
}

}  // namespace

// --- Paths

bool ResolvePath(const PathParts &folder, const std::string &argument, PathParts *resolved)
{
    bool absolute = !argument.empty() && (argument[0] == '/' || argument[0] == '\\');
    PathParts parts = absolute ? PathParts{} : folder;
    std::string part;
    for (size_t index = 0; index <= argument.size(); index++) {
        char character = index < argument.size() ? argument[index] : '/';
        if (character != '/' && character != '\\') {
            if (static_cast<unsigned char>(character) < 32)
                return false;
            part += character;
            continue;
        }
        if (part == "..") {
            if (!parts.empty())
                parts.pop_back();
        } else if (!part.empty() && part != ".") {
            if (part.find_first_of(":*?\"<>|") != std::string::npos)
                return false;
            parts.push_back(part);
        }
        part.clear();
    }
    if (!parts.empty()) {
        if (parts[0].size() != 1)
            return false;
        parts[0][0] = static_cast<char>(parts[0][0] & ~0x20);
        if (!IsDriveListed(parts[0][0]))
            return false;
    }
    *resolved = std::move(parts);
    return true;
}

std::string FormatFtpPath(const PathParts &parts)
{
    std::string path;
    for (const std::string &part : parts)
        path += "/" + part;
    return path.empty() ? "/" : path;
}

std::string FormatDrivePath(const PathParts &parts)
{
    std::string path = parts[0] + ":\\";
    for (size_t index = 1; index < parts.size(); index++) {
        if (index > 1)
            path += "\\";
        path += parts[index];
    }
    return path;
}

// --- Files and folders

std::optional<uint64_t> AvailableBytes(const PathParts& parts)
{
    if (parts.empty())
        return std::nullopt;
    if (parts.front() == "D")
        return 0;
    const auto space = xodk::console::storage::GetDriveSpace(FormatDrivePath(parts).c_str());
    return space ? std::optional<uint64_t>{space->freeBytes} : std::nullopt;
}

namespace {

// The C library's last error as an error code.
std::error_code LastError()
{
    return std::error_code(errno, std::generic_category());
}

std::error_code ErrorOf(xodk::console::storage::ListResult result)
{
    switch (result) {
    case xodk::console::storage::ListResult::SUCCESS:
        return {};
    case xodk::console::storage::ListResult::NOT_FOUND:
        return std::make_error_code(std::errc::no_such_file_or_directory);
    case xodk::console::storage::ListResult::NOT_A_FOLDER:
        return std::make_error_code(std::errc::not_a_directory);
    case xodk::console::storage::ListResult::FAILED:
        break;
    }
    return std::make_error_code(std::errc::io_error);
}

}  // namespace

EntryInfo GetEntryInfo(const PathParts &parts)
{
    if (parts.size() <= 1)
        return EntryInfo{parts.empty() || IsDriveListed(parts[0][0]), true, 0, 0};
    struct stat status{};
    if (stat(FormatDrivePath(parts).c_str(), &status) != 0)
        return EntryInfo{false, false, 0, 0};
    bool directory = S_ISDIR(status.st_mode);
    return EntryInfo{true, directory, directory ? 0 : static_cast<int64_t>(status.st_size), status.st_mtime};
}

std::error_code ListFolder(const PathParts &parts, std::vector<FolderEntry> *entries)
{
    entries->clear();
    if (parts.empty()) {
        for (const char *drive = DRIVE_LETTERS; *drive != '\0'; drive++) {
            if (IsDriveListed(*drive))
                entries->push_back(FolderEntry{std::string(1, *drive), true, 0, 0});
        }
        return {};
    }
    // The entries come with their kind, size and time from the folder listing itself, so nothing more is read.
    std::vector<xodk::console::storage::DirectoryEntry> found;
    std::error_code error = ErrorOf(xodk::console::storage::ListDirectory(FormatDrivePath(parts).c_str(), &found));
    if (error)
        return error;
    for (const xodk::console::storage::DirectoryEntry &entry : found) {
        entries->push_back(FolderEntry{entry.name, entry.isDirectory, static_cast<int64_t>(entry.size), static_cast<time_t>(entry.lastWriteTime)});
    }
    return {};
}

std::error_code DeleteEntry(const PathParts &parts, bool directory)
{
    if (!IsWritablePath(parts))
        return std::make_error_code(std::errc::permission_denied);
    std::string path = FormatDrivePath(parts);
    struct stat status{};
    if (stat(path.c_str(), &status) != 0)
        return LastError();
    if (directory != S_ISDIR(status.st_mode))
        return std::make_error_code(directory ? std::errc::not_a_directory : std::errc::is_a_directory);
    if ((directory ? rmdir(path.c_str()) : unlink(path.c_str())) != 0)
        return LastError();
    return {};
}

std::error_code MakeFolder(const PathParts &parts)
{
    if (!IsWritablePath(parts))
        return std::make_error_code(std::errc::permission_denied);
    if (mkdir(FormatDrivePath(parts).c_str(), 0777) != 0)
        return LastError();
    return {};
}

std::error_code MoveEntry(const PathParts &from, const PathParts &to)
{
    if (!IsWritablePath(from) || !IsWritablePath(to))
        return std::make_error_code(std::errc::permission_denied);
    std::string source = FormatDrivePath(from);
    std::string target = FormatDrivePath(to);
    struct stat status{};
    if (stat(target.c_str(), &status) == 0)
        return std::make_error_code(std::errc::file_exists);
    if (from[0] != to[0])
        return std::make_error_code(std::errc::cross_device_link);
    if (rename(source.c_str(), target.c_str()) != 0)
        return LastError();
    return {};
}

// --- Text

namespace {

constexpr const char *MONTH_NAMES[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
// ls's "recent": within six months (of 30.4 days) before now, and not more than an hour ahead.
constexpr time_t RECENT_SECONDS = 15'778'476;
constexpr time_t FUTURE_SLACK_SECONDS = 3600;

std::tm BreakDown(time_t written)
{
    time_t shown = written > 0 ? written : NO_TIME_SHOWN;
    std::tm fields{};
    gmtime_r(&shown, &fields);
    return fields;
}

}  // namespace

std::string FormatListTime(time_t written, time_t now)
{
    std::tm fields = BreakDown(written);
    time_t shown = written > 0 ? written : NO_TIME_SHOWN;
    char text[24];
    if (shown <= now + FUTURE_SLACK_SECONDS && now - shown < RECENT_SECONDS)
        std::snprintf(text, sizeof(text), "%s %2d %02d:%02d", MONTH_NAMES[fields.tm_mon], fields.tm_mday, fields.tm_hour, fields.tm_min);
    else
        std::snprintf(text, sizeof(text), "%s %2d  %4d", MONTH_NAMES[fields.tm_mon], fields.tm_mday, fields.tm_year + 1900);
    return text;
}

std::string FormatMachineTime(time_t written)
{
    std::tm fields = BreakDown(written);
    char text[24];
    std::snprintf(text, sizeof(text), "%04d%02d%02d%02d%02d%02d", fields.tm_year + 1900, fields.tm_mon + 1, fields.tm_mday, fields.tm_hour, fields.tm_min,
                  fields.tm_sec);
    return text;
}

std::string DescribeError(std::error_code error)
{
    if (error == std::errc::no_such_file_or_directory)
        return "No such file or folder";
    if (error == std::errc::file_exists)
        return "Already exists";
    if (error == std::errc::permission_denied || error == std::errc::operation_not_permitted)
        return "Access denied";
    if (error == std::errc::directory_not_empty)
        return "Folder not empty";
    if (error == std::errc::device_or_resource_busy)
        return "File in use";
    if (error == std::errc::no_space_on_device)
        return "Disk full";
    if (error == std::errc::filename_too_long || error == std::errc::invalid_argument)
        return "Invalid name";
    if (error == std::errc::is_a_directory)
        return "Is a folder";
    if (error == std::errc::not_a_directory)
        return "Not a folder";
    if (error == std::errc::read_only_file_system)
        return "Read-only";
    return "Failed (" + error.message() + ")";
}

}  // namespace kodi::ftp::file_system
