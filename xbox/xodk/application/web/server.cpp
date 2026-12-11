// SPDX-License-Identifier: GPL-2.0-or-later
#include "server.h"
#ifdef KODI_XBOX_NGROK
#include "NgrokTunnel.h"
#include "NgrokSetup.h"
#include "NgrokPage.h"
#endif
#include "Notifications.h"

#include "filesystem/File.h"
#include "utils/Base64.h"
#include "utils/StringUtils.h"
#include "utils/log.h"

#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>

#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <xodk/network/network.h>

namespace kodi::web
{
namespace
{
std::thread listener;
std::atomic<bool> stopping{true};
std::atomic<bool> mcpEnabled{false};
std::atomic<int> listeningPort{0};
struct Job
{
  std::string input, output;
  bool done{false};
  bool mcp{false};
  bool setup{false};
};
std::mutex jobsLock;
std::shared_ptr<Job> pending;

bool Ready(int fd, bool write)
{
  for (int i = 0; i < 40 && !stopping; ++i)
  {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    timeval delay{0, 100000};
    int n = select(fd + 1, write ? nullptr : &set, write ? &set : nullptr, nullptr, &delay);
    if (n != 0)
      return n > 0;
  }
  return false;
}

bool Send(int fd, const char* p, size_t len)
{
  while (len && Ready(fd, true))
  {
    const auto n = send(fd, p, len, 0);
    if (n <= 0)
      return false;
    p += n;
    len -= n;
  }
  return len == 0;
}

// A browser can explicitly disable gzip even when it accepts other codings.
bool AcceptsGzip(const std::string& header)
{
  bool wildcard = false;
  for (auto entry : StringUtils::Split(header, ","))
  {
    StringUtils::Trim(entry);
    StringUtils::ToLower(entry);
    const auto parts = StringUtils::Split(entry, ";");
    if (parts.empty() || parts.size() > 2)
      continue;
    auto coding = parts.front();
    StringUtils::Trim(coding);
    bool allowed = true;
    if (parts.size() == 2)
    {
      auto weight = parts.back();
      StringUtils::Trim(weight);
      if (weight.rfind("q=", 0) != 0)
        continue;
      const auto q = weight.substr(2);
      allowed = q == "1" || q == "1." || q == "1.0" || q == "1.00" || q == "1.000" ||
                (q.rfind("0.", 0) == 0 && q.size() <= 5 &&
                 q.find_first_not_of("0123456789", 2) == q.npos &&
                 q.find_first_of("123456789", 2) != q.npos);
    }
    if (coding == "gzip")
      return allowed;
    if (coding == "*")
      wildcard = allowed;
  }
  return wildcard;
}

void Reply(int fd,
           const std::string& status,
           const std::string& body = {},
           const std::string& extra = {})
{
  const auto header = "HTTP/1.1 " + status + "\r\nConnection: close\r\n" + extra +
                      "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n";
  if (Send(fd, header.data(), header.size()))
    Send(fd, body.data(), body.size());
}

void Handle(int& fd, const std::string& auth, Notifications& notifications, const std::string& cookie)
{
  std::string request;
  char buf[8192];
  size_t end;
  while ((end = request.find("\r\n\r\n")) == std::string::npos)
  {
    if (request.size() > 16384 || !Ready(fd, false))
      return;
    int n = recv(fd, buf, sizeof(buf), 0);
    if (n <= 0)
      return;
    request.append(buf, n);
  }
  std::istringstream in(request.substr(0, end));
  std::string method, path, version, line;
  in >> method >> path >> version;
  std::getline(in, line);
  std::map<std::string, std::string> headers;
  while (std::getline(in, line))
  {
    auto pos = line.find(':');
    if (pos == std::string::npos)
      return;
    auto key = line.substr(0, pos), value = line.substr(pos + 1);
    StringUtils::ToLower(key);
    StringUtils::Trim(value);
    headers[key] = value;
  }
  path = path.substr(0, path.find('?'));
  const bool mcp = path == "/mcp";
  if (mcp)
  {
    if (!mcpEnabled)
      return Reply(fd, "404 Not Found");
    const auto authority = ListeningAuthority();
    if (authority.empty() || headers["host"] != authority ||
        (headers.count("origin") && headers["origin"] != "http://" + authority))
      return Reply(fd, "403 Forbidden");
    if (method != "POST")
      return Reply(fd, "405 Method Not Allowed", {}, "Allow: POST\r\n");
    if (headers.count("mcp-protocol-version") && headers["mcp-protocol-version"] != "2025-11-25")
      return Reply(fd, "400 Bad Request");
  }
  bool setup = false;
#ifdef KODI_XBOX_NGROK
  if (path == "/ngrok" || path == "/ngrok/key" || path == "/ngrok/setup")
  {
    const auto authority = ListeningAuthority();
    if (authority.empty() || headers["host"] != authority) return Reply(fd, "403 Forbidden");
    const std::string safe = "Cache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nX-Frame-Options: DENY\r\nX-Content-Type-Options: nosniff\r\n";
    if (path == "/ngrok" && method == "GET")
      return Reply(fd,"200 OK",NGROK_SETUP_HTML,safe+"Content-Type: text/html; charset=utf-8\r\n");
    if (method != "POST" || path == "/ngrok" || headers["origin"] != "http://"+authority ||
        !AuthorizeNgrokSetup(headers["x-kodi-pair"])) return Reply(fd,"403 Forbidden",{},safe);
    if (path == "/ngrok/key")
      return Reply(fd,"200 OK",NgrokPublicKey(),safe+"Content-Type: application/json\r\n");
    setup = true;
  }
#endif
  bool upgrade = method == "GET" && path == "/jsonrpc" &&
                 StringUtils::EqualsNoCase(headers["upgrade"], "websocket");
  if (!setup && !auth.empty() && headers["authorization"] != auth)
  {
    auto cookies = StringUtils::Split(headers["cookie"], ";");
    if (!upgrade || std::none_of(cookies.begin(), cookies.end(), [&](std::string& c) {
          return StringUtils::Trim(c) == cookie;
        }))
      return Reply(fd, "401 Unauthorized", {}, "WWW-Authenticate: Basic realm=\"Kodi\"\r\n");
  }
  if (upgrade)
  {
    if (headers["origin"] != "http://" + headers["host"])
      return Reply(fd, "403 Forbidden");
    auto tokens = StringUtils::Split(headers["connection"], ",");
    const auto& key = headers["sec-websocket-key"];
    if (version != "HTTP/1.1" || headers["sec-websocket-version"] != "13" ||
        std::none_of(tokens.begin(),tokens.end(),[](std::string& t) {
          return StringUtils::EqualsNoCase(StringUtils::Trim(t),"upgrade");
        }) || key.size() != 24 || Base64::Decode(key).size() != 16)
      return Reply(fd, "400 Bad Request");
    if (!notifications.HasRoom())
      return Reply(fd, "503 Service Unavailable");
    const auto response = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
                          Notifications::AcceptKey(key) + "\r\n\r\n";
    if (Send(fd,response.data(),response.size()))
    {
      notifications.Adopt(fd);
      fd = -1;
    }
    return;
  }
  if (method == "POST" && (path == "/jsonrpc" || mcp || setup))
  {
    if (headers.count("origin") && headers["origin"] != "http://" + headers["host"])
      return Reply(fd, "403 Forbidden");
    if (headers["content-type"].find("application/json") != 0)
      return Reply(fd, "415 Unsupported Media Type");
    auto length = headers["content-length"];
    if (length.empty() || length.size() > 5 ||
        length.find_first_not_of("0123456789") != length.npos)
      return Reply(fd, "400 Bad Request");
    size_t count = std::stoul(length);
    if (count > 32768)
      return Reply(fd, "413 Payload Too Large");
    auto job = std::make_shared<Job>();
    job->mcp = mcp;
    job->setup = setup;
    job->input = request.substr(end + 4);
    while (job->input.size() < count && Ready(fd, false))
    {
      int n = recv(fd, buf, std::min(sizeof(buf), count - job->input.size()), 0);
      if (n <= 0)
        return;
      job->input.append(buf, n);
    }
    if (job->input.size() != count)
      return;
    {
      std::lock_guard lock(jobsLock);
      pending = job;
    }
    while (!stopping)
    {
      bool done;
      {
        std::lock_guard lock(jobsLock);
        done = job->done;
      }
      if (done && mcp && job->output.empty())
        return Reply(fd, "202 Accepted");
      if (done)
        return Reply(fd, "200 OK", job->output, "Content-Type: application/json\r\nCache-Control: no-store\r\n");
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return;
  }
  if (method != "GET" && method != "HEAD")
    return Reply(fd, "405 Method Not Allowed");
  if (path == "/" || path == "/index.html")
    path = "/dashboard.html";
  else if (path == "/chorus.html")
    path = "/index.html";
  std::string file;
  if (path.rfind("/image/", 0) == 0)
    file = Artwork(path.substr(7));
  else if (path.rfind("/skin-icon/", 0) == 0 && path.size() < 64 &&
           path.substr(11).find_first_not_of("abcdefghijklmnopqrstuvwxyz") == std::string::npos)
    file = "special://skin/media/icons/sidemenu/" + path.substr(11) + ".png";
  else if (path.size() < 255 && path.front() == '/' && path.find("..") == path.npos &&
           path.find_first_not_of(
               "/abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.") == path.npos)
    file = "special://xbmc/addons/webinterface.default" + path;
  XFILE::CFile stream;
  const bool startupAsset = path == "/js/kodi-webinterface.js" || path == "/themes/base/css/base.css";
  const bool gzip = startupAsset && AcceptsGzip(headers["accept-encoding"]) && stream.Open(file + ".gz");
  if (!gzip && (file.empty() || !stream.Open(file)))
    return Reply(fd, "404 Not Found");
  static const std::map<std::string, std::string> types = {
      {"html", "text/html"},    {"js", "application/javascript"}, {"wasm", "application/wasm"},
      {"css", "text/css"},      {"json", "application/json"},
      {"png", "image/png"},     {"jpg", "image/jpeg"},
      {"jpeg", "image/jpeg"},   {"gif", "image/gif"},
      {"svg", "image/svg+xml"}, {"woff", "font/woff"},
      {"woff2", "font/woff2"},  {"ttf", "font/ttf"},
      {"po", "text/plain"}};
  auto type = types.find(file.substr(file.find_last_of('.') + 1));
  std::string mime = type == types.end() ? "application/octet-stream" : type->second;
  if (path.rfind("/image/game-", 0) == 0)
  {
    // Library thumbnails may contain PNG data even when named .jpg or .tbn.
    unsigned char magic[12]{};
    if (stream.Read(magic, sizeof(magic)) != sizeof(magic) || stream.Seek(0) != 0)
      return Reply(fd, "404 Not Found");
    if (!memcmp(magic, "\x89PNG\r\n\x1a\n", 8)) mime = "image/png";
    else if (magic[0] == 0xff && magic[1] == 0xd8 && magic[2] == 0xff) mime = "image/jpeg";
    else if (!memcmp(magic, "GIF87a", 6) || !memcmp(magic, "GIF89a", 6)) mime = "image/gif";
    else if (!memcmp(magic, "RIFF", 4) && !memcmp(magic + 8, "WEBP", 4)) mime = "image/webp";
    else return Reply(fd, "404 Not Found");
  }
  const auto header =
      "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: " +
      mime +
      "\r\n" + (startupAsset ? "Vary: Accept-Encoding\r\nCache-Control: private, max-age=300\r\n" : "") +
      (path.rfind("/voice-v1/", 0) == 0 ? "Cache-Control: private, max-age=31536000, immutable\r\n" : "") +
      (gzip ? "Content-Encoding: gzip\r\n" : "") + (!cookie.empty() && path == "/index.html" ? "Set-Cookie: " + cookie + "; Path=/jsonrpc; HttpOnly; SameSite=Strict\r\n" : "") + "Content-Length: " + std::to_string(stream.GetLength()) + "\r\n\r\n";
  if (!Send(fd, header.data(), header.size()) || method == "HEAD")
    return;
  ssize_t n;
  while ((n = stream.Read(buf, sizeof(buf))) > 0 && Send(fd, buf, n))
  {
  }
}
} // namespace

void SetMcpEnabled(bool enabled)
{
  mcpEnabled = enabled;
}

void Process()
{
#ifdef KODI_XBOX_NGROK
  ProcessTunnel();
#endif
  std::shared_ptr<Job> job;
  {
    std::lock_guard lock(jobsLock);
    job.swap(pending);
  }
  if (job && job->mcp && !mcpEnabled)
  {
    std::lock_guard lock(jobsLock);
    job->output = R"({"jsonrpc":"2.0","id":null,"error":{"code":-32600,"message":"MCP disabled"}})";
    job->done = true;
    return;
  }
  if (job)
  {
    auto output =
#ifdef KODI_XBOX_NGROK
        job->setup ? ApplyNgrokSetup(job->input) :
#endif
        job->mcp ? DispatchMcp(job->input) : Dispatch(job->input);
    std::lock_guard lock(jobsLock);
    job->output = std::move(output);
    job->done = true;
  }
}

std::string ListeningAuthority()
{
  int port = listeningPort.load();
  if (!port || stopping)
    return {};
  xodk_network_interface_addresses addresses{};
  xodk_network_get_addresses(&addresses);
  char address[XODK_IPV4_ADDRESS_TEXT_BYTES];
  if (!addresses.link_up || std::string(xodk_network_format_address(addresses.address, address)) == "0.0.0.0")
    return {};
  return std::string(address) + ":" + std::to_string(port);
}

void Start(int port, bool authenticate, const std::string& user, const std::string& password)
{
  if (listener.joinable() || port <= 0 || port > 65535 || (authenticate && password.empty()))
    return;
  const auto auth = authenticate ? "Basic " + Base64::Encode(user + ":" + password) : "";
  stopping = false;
  listener = std::thread(
      [port, auth]
      {
        if (xodk_network_initialize(nullptr) != XODK_NETWORK_INITIALIZE_SUCCESS || stopping)
          return;
        int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (fd < 0)
          return;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        int reuse = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
        if (bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0 &&
            listen(fd, 6) == 0)
        {
          Notifications notifications;
          const auto cookie = auth.empty() ? std::string{} : Notifications::SessionCookie(auth);
          listeningPort = port;
          CLog::Log(LOGINFO, "Chorus2 listening on port {}", port);
          while (!stopping)
          {
            if (!Ready(fd, false))
              continue;
            int client = accept(fd, nullptr, nullptr);
            if (client >= 0)
            {
              fcntl(client, F_SETFL, O_NONBLOCK);
              try
              {
                Handle(client, auth, notifications, cookie);
              }
              catch (const std::exception&)
              {
                Reply(client, "400 Bad Request");
              }
              if (client >= 0)
                close(client);
            }
          }
        }
        else
          CLog::Log(LOGERROR, "Chorus2 could not listen on port {}", port);
        listeningPort = 0;
        close(fd);
      });
}

void Stop(bool wait)
{
  stopping = true;
  if (wait && listener.joinable())
    listener.join();
  std::lock_guard lock(jobsLock);
  pending.reset();
}
} // namespace kodi::web
