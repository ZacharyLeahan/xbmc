// SPDX-License-Identifier: GPL-2.0-or-later
#include "NgrokTunnel.h"

#include "server.h"
#include "utils/Base64.h"
#include "utils/StringUtils.h"
#include "utils/log.h"
#pragma push_macro("_WIN32")
#undef _WIN32
#include <libssh2.h>
#pragma pop_macro("_WIN32")
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>

#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

extern "C" int KodiNgrokIdentityPassword(char* output);

namespace kodi::web
{
namespace
{
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
std::atomic<bool> stopping{true};
std::thread worker;
std::mutex lock;
struct Request
{
  std::string body, result;
  bool done{};
};
std::shared_ptr<Request> pending;
int activeSocket{-1};

std::string Reply(const char* status, const std::string& body = {}, const std::string& headers = {})
{
  return std::string("HTTP/1.1 ") + status +
         "\r\nConnection: close\r\nCache-Control: no-store\r\n" + headers +
         "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

bool ReadMore(LIBSSH2_CHANNEL* channel, std::string& input, Clock::time_point deadline)
{
  char buf[2048];
  if (stopping || Clock::now() >= deadline)
    return false;
  auto n = libssh2_channel_read(channel, buf, sizeof(buf));
  if (n <= 0)
    return false;
  input.append(buf, n);
  return true;
}

std::string Response(LIBSSH2_CHANNEL* channel, const std::string& domain, const std::string& token)
{
  const auto deadline = Clock::now() + 10s;
  std::string input;
  size_t end;
  while ((end = input.find("\r\n\r\n")) == input.npos)
    if (input.size() > 8192 || !ReadMore(channel, input, deadline))
      return Reply("400 Bad Request");
  std::istringstream in(input.substr(0, end));
  std::string method, path, version, line;
  in >> method >> path >> version;
  if (path != "/mcp")
    return Reply("404 Not Found");
  std::getline(in, line);
  std::map<std::string, std::string> headers;
  while (std::getline(in, line))
  {
    auto split = line.find(':');
    if (split == line.npos)
      return Reply("400 Bad Request");
    auto key = StringUtils::ToLower(line.substr(0, split));
    auto value = line.substr(split + 1);
    if (!headers.emplace(key, StringUtils::Trim(value)).second)
      return Reply("400 Bad Request");
  }
  if (headers["host"] != domain ||
      (headers.count("origin") && headers["origin"] != "https://" + domain))
    return Reply("403 Forbidden");
  const std::string expected = "Bearer " + token;
  const auto& actual = headers["authorization"];
  unsigned mismatch = actual.size() != expected.size();
  if (!mismatch)
    for (size_t i = 0; i < expected.size(); ++i)
      mismatch |= actual[i] ^ expected[i];
  if (mismatch)
    return Reply("401 Unauthorized", {}, "WWW-Authenticate: Bearer realm=\"Xbox MCP\"\r\n");
  if (method != "POST")
    return Reply("405 Method Not Allowed", {}, "Allow: POST\r\n");
  if (headers.count("mcp-protocol-version") && headers["mcp-protocol-version"] != "2025-11-25")
    return Reply("400 Bad Request");
  if (headers["content-type"].substr(0, 16) != "application/json")
    return Reply("415 Unsupported Media Type");
  const auto& length = headers["content-length"];
  if (headers.count("transfer-encoding") || length.empty() || length.size() > 5 ||
      length.find_first_not_of("0123456789") != length.npos)
    return Reply("400 Bad Request");
  auto size = std::stoul(length);
  if (size > 32768)
    return Reply("413 Payload Too Large");
  input.erase(0, end + 4);
  while (input.size() < size)
    if (!ReadMore(channel, input, deadline))
      return Reply("400 Bad Request");
  if (input.size() != size)
    return Reply("400 Bad Request");
  auto job = std::make_shared<Request>();
  job->body = std::move(input);
  {
    std::lock_guard guard(lock);
    pending = job;
  }
  while (!stopping)
  {
    {
      std::lock_guard guard(lock);
      if (job->done)
        return job->result.empty()
                   ? Reply("202 Accepted")
                   : Reply("200 OK", job->result, "Content-Type: application/json\r\n");
    }
    std::this_thread::sleep_for(10ms);
  }
  return Reply("503 Service Unavailable");
}

std::mutex phaseLock;
std::string phaseText = "Off";
void Report(const char* phase, int code = 0)
{
  {
    std::lock_guard guard(phaseLock);
    phaseText = phase;
  }
  if (FILE* file = fopen("Q:\\ngrok-status.txt", "w"))
  {
    fprintf(file, "%s (%d)\n", phase, code);
    fclose(file);
  }
}

void Serve(int fd, LIBSSH2_SESSION* session, const std::string& domain, const std::string& token)
{
  Report("Handshake");
  libssh2_session_set_timeout(session, 7000);
  if (libssh2_session_handshake(session, fd))
    return;
  auto* hash = libssh2_hostkey_hash(session, LIBSSH2_HOSTKEY_HASH_SHA256);
  if (!hash || Base64::Encode(hash, 32) != "WuVeeGNOGVrcMe/GcdsTUB135MFCe1/aaVYXrpCxSEM=")
  {
    CLog::Log(LOGERROR, "ngrok SSH server key did not match the US regional pin");
    return;
  }
  Report("Loading Xbox identity");
  char pass[65]{};
  std::unique_ptr<FILE, decltype(&fclose)> file(fopen("Q:\\ngrok-identity.pem", "rb"), fclose);
  if (file)
  {
    if (!KodiNgrokIdentityPassword(pass))
      return;
  }
  else
  {
    file.reset(fopen("Q:\\ngrok-local.pem", "rb"));
    if (!file)
    {
      Report("Pair this Xbox in Remote access settings");
      return;
    }
  }
  std::string identity(8192, '\0');
  size_t size = fread(identity.data(), 1, identity.size(), file.get());
  if (!size || size == identity.size())
    return;
  Report("Signing in");
  int auth = libssh2_userauth_publickey_frommemory(session, "v2", 2, nullptr, 0, identity.data(),
                                                   size, pass[0] ? pass : nullptr);
  if (auth)
  {
    Report("Register the public key in your ngrok account", auth);
    CLog::Log(LOGERROR, "ngrok SSH authentication failed ({})", auth);
    return;
  }
  if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
    return;
  libssh2_session_set_blocking(session, 0);
  // ngrok can defer the forward acknowledgement until it receives the HTTP command.
  // Drive both SSH requests while their responses are in flight.
  LIBSSH2_LISTENER* listener = nullptr;
  LIBSSH2_CHANNEL* command = nullptr;
  bool started = false;
  const auto deadline = Clock::now() + 20s;
  Report("Negotiating HTTPS endpoint");
  while (!stopping && Clock::now() < deadline)
  {
    if (!listener)
    {
      listener = libssh2_channel_forward_listen_ex(session, domain.c_str(), 443, nullptr, 4);
      if (!listener && libssh2_session_last_errno(session) != LIBSSH2_ERROR_EAGAIN)
      {
        Report("Forward declined", libssh2_session_last_errno(session));
        return;
      }
    }
    if (!command)
    {
      command = libssh2_channel_open_session(session);
      if (!command && libssh2_session_last_errno(session) != LIBSSH2_ERROR_EAGAIN)
      {
        Report("Command channel declined", libssh2_session_last_errno(session));
        return;
      }
    }
    if (command && !started)
    {
      int rc = libssh2_channel_exec(command, "http");
      if (rc && rc != LIBSSH2_ERROR_EAGAIN)
      {
        Report("HTTP command declined", rc);
        return;
      }
      started = !rc;
    }
    if (started && listener) break;
    std::this_thread::sleep_for(20ms);
  }
  if (!started || !listener) return;
  CLog::Log(LOGINFO, "ngrok SSH connected for https://{}/mcp", domain);
  Report("Accepting HTTPS requests");
  libssh2_keepalive_config(session, 1, 15);
  while (!stopping)
  {
    libssh2_session_set_blocking(session, 0);
    auto* channel = libssh2_channel_forward_accept(listener);
    if (!channel)
    {
      if (libssh2_session_last_errno(session) != LIBSSH2_ERROR_EAGAIN ||
          libssh2_channel_eof(command))
        break;
      // Drain the agent's status stream so control-channel flow control stays open.
      char status[1024];
      libssh2_channel_read(command, status, sizeof(status));
      int next;
      if (libssh2_keepalive_send(session, &next) < 0)
        break;
      std::this_thread::sleep_for(50ms);
      continue;
    }
    libssh2_session_set_blocking(session, 1);
    auto response = Response(channel, domain, token);
    size_t written = 0;
    while (!stopping && written < response.size())
    {
      auto n = libssh2_channel_write(channel, response.data() + written, response.size() - written);
      if (n <= 0)
        break;
      written += n;
    }
    libssh2_channel_send_eof(channel);
    libssh2_channel_free(channel);
  }
}
void Connect(const std::string& domain, const std::string& token)
{
  addrinfo hints{}, *answer = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  Report("Resolving ngrok");
  if (getaddrinfo("connect.us.ngrok-agent.com", "22", &hints, &answer) || !answer)
    return;
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd >= 0)
  {
    {
      std::lock_guard guard(lock);
      activeSocket = fd;
    }
    Report("Connecting to ngrok");
    if (!stopping && !connect(fd, answer->ai_addr, answer->ai_addrlen))
    {
      if (auto* s = libssh2_session_init())
      {
        Serve(fd, s, domain, token);
        shutdown(fd, SHUT_RDWR);
        libssh2_session_set_blocking(s, 1);
        libssh2_session_free(s);
      }
    }
    {
      std::lock_guard guard(lock);
      activeSocket = -1;
    }
    close(fd);
  }
  freeaddrinfo(answer);
}
} // namespace
std::string TunnelStatus()
{
  std::lock_guard guard(phaseLock);
  return phaseText;
}
void StartTunnel(std::string domain, std::string token)
{
  Report("Validating tunnel configuration");
  if (worker.joinable() || token.size() < 32 || domain.empty() || domain.size() > 253 ||
      domain.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") != domain.npos)
    return;
  stopping = false;
  worker = std::thread(
      [domain = std::move(domain), token = std::move(token)]
      {
        Report("Waiting for LAN MCP");
        if (libssh2_init(0))
          return;
        while (!stopping)
        {
          if (!ListeningAuthority().empty())
          {
            Connect(domain, token);
            std::lock_guard guard(phaseLock);
            if (phaseText == "Accepting HTTPS requests")
              phaseText = "Disconnected. Reconnecting";
          }
          for (int i = 0; i < 50 && !stopping; ++i)
            std::this_thread::sleep_for(100ms);
        }
        libssh2_exit();
      });
}
void StopTunnel()
{
  stopping = true;
  {
    std::lock_guard guard(lock);
    pending.reset();
    if (activeSocket >= 0)
      shutdown(activeSocket, SHUT_RDWR);
  }
  if (worker.joinable())
    worker.join();
  std::lock_guard guard(phaseLock);
  phaseText = "Off";
}
void ProcessTunnel()
{
  std::shared_ptr<Request> job;
  {
    std::lock_guard guard(lock);
    job.swap(pending);
  }
  if (job && !stopping)
  {
    std::string result;
    try
    {
      result = DispatchMcp(job->body);
    }
    catch (const std::exception&)
    {
      result = R"({"jsonrpc":"2.0","id":null,"error":{"code":-32600,"message":"Invalid request"}})";
    }
    std::lock_guard guard(lock);
    job->result = std::move(result);
    job->done = true;
  }
}
} // namespace kodi::web
