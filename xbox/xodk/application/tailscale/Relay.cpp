// DERP v2 framing follows tailscale/derp and Cameron Malone's MicroLink ml_derp.c.
#include "Relay.h"
extern "C"
{
#include "nacl_box.h"
}
#include <algorithm>
#include <cerrno>
#include <cstring>

#include <fcntl.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <xodk/runtime/files/json.hpp>

namespace tls = xodk::network::tls;
namespace json = xodk::runtime::files::json;
namespace kodi::tailscale
{
bool Relay::ReadBytes(std::span<uint8_t> dest)
{
  while (!dest.empty())
  {
    if (m_begin == m_end)
    {
      m_begin = m_end = 0;
      if (tls::Receive(m_connection, std::as_writable_bytes(std::span(m_buffer)), &m_end) !=
              tls::Result::SUCCESS ||
          !m_end)
        return false;
    }
    const size_t count = std::min(dest.size(), m_end - m_begin);
    memcpy(dest.data(), m_buffer.data() + m_begin, count);
    m_begin += count;
    dest = dest.subspan(count);
  }
  return true;
}

int Relay::Ready(int milliseconds)
{
  if (m_begin < m_end)
    return 1;
  pollfd fd{m_fd, POLLIN, 0};
  return poll(&fd, 1, milliseconds);
}

bool Relay::Read(uint8_t& type, std::vector<uint8_t>& payload)
{
  std::array<uint8_t, 5> header{};
  if (!ReadBytes(header))
    return false;
  type = header[0];
  const uint32_t size = (uint32_t(header[1]) << 24) | (uint32_t(header[2]) << 16) |
                        (uint32_t(header[3]) << 8) | header[4];
  if (size > 65536 + 32)
    return false;
  payload.resize(size);
  return ReadBytes(payload);
}

bool Relay::Write(uint8_t type, std::span<const uint8_t> payload)
{
  const size_t n = payload.size();
  if (n > 65536 + 32)
    return false;
  std::vector<uint8_t> frame{type, 0, uint8_t(n >> 16), uint8_t(n >> 8), uint8_t(n)};
  frame.insert(frame.end(), payload.begin(), payload.end());
  return tls::Send(m_connection, std::as_bytes(std::span(frame))) == tls::Result::SUCCESS;
}

bool Relay::Connect(const std::string& host,
                    uint16_t port,
                    const tls::ClientSettings& settings,
                    const uint8_t* nodeKey,
                    const uint8_t* publicKey)
{
  if (host.empty() || host.size() > 253 ||
      host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") !=
          std::string::npos)
    return false;
  addrinfo hints{}, *answer = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  m_stage = "Relay DNS failed";
  if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &answer) || !answer)
    return false;
  m_stage = "Relay TCP failed";
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  bool connected = false;
  if (fd >= 0 && fcntl(fd, F_SETFL, O_NONBLOCK) == 0)
  {
    connected = connect(fd, answer->ai_addr, answer->ai_addrlen) == 0;
    if (!connected && (errno == EINPROGRESS || errno == EWOULDBLOCK))
    {
      pollfd waiting{fd, POLLOUT, 0};
      int error = -1;
      socklen_t n = sizeof(error);
      connected = poll(&waiting, 1, 5000) > 0 &&
                  getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &n) == 0 && !error;
    }
  }
  freeaddrinfo(answer);
  if (!connected || fcntl(fd, F_SETFL, 0) != 0)
  {
    if (fd >= 0)
      close(fd);
    return false;
  }
  m_stage = "Relay TLS failed";
  auto options = settings;
  options.maximumVersion = tls::Version::TLS_1_2;
  auto result = tls::Secure(m_connection, fd, host.c_str(), options);
  if (result != tls::Result::SUCCESS)
  {
    m_stage = tls::DescribeResult(result);
    return false;
  }
  m_stage = "Relay upgrade failed";
  m_fd = fd;
  if (tls::Send(m_connection, "GET /derp HTTP/1.1\r\nHost: " + host +
                                  "\r\nConnection: Upgrade\r\nUpgrade: DERP\r\n\r\n") !=
      tls::Result::SUCCESS)
    return false;
  std::string headers;
  while (!headers.ends_with("\r\n\r\n"))
  {
    uint8_t byte{};
    if (headers.size() >= 8192 || !ReadBytes({&byte, 1}))
      return false;
    headers.push_back(char(byte));
  }
  if (!headers.starts_with("HTTP/1.1 101 "))
    return false;
  m_stage = "Relay identity failed";
  uint8_t type{};
  std::vector<uint8_t> hello;
  constexpr uint8_t magic[] = {'D', 'E', 'R', 'P', 0xf0, 0x9f, 0x94, 0x91};
  if (!Read(type, hello) || type != 1 || hello.size() < 40 || memcmp(hello.data(), magic, 8))
    return false;
  m_stage = "Relay login failed";
  constexpr std::string_view info = R"({"version":2,"CanAckPings":true})";
  std::vector<uint8_t> client(32 + 24 + 16 + info.size());
  std::copy_n(publicKey, 32, client.begin());
  if (tls::GenerateRandom(std::as_writable_bytes(std::span(client).subspan(32, 24))) !=
          tls::Result::SUCCESS ||
      nacl_box(client.data() + 56, reinterpret_cast<const uint8_t*>(info.data()), info.size(),
               client.data() + 32, hello.data() + 8, nodeKey) != 0 ||
      !Write(2, client))
    return false;
  m_stage = "Relay response failed";
  std::vector<uint8_t> server;
  if (!Read(type, server) || type != 3 || server.size() <= 40)
    return false;
  m_stage = "Relay verification failed";
  std::vector<uint8_t> plain(server.size() - 40);
  if (nacl_box_open(plain.data(), server.data() + 24, server.size() - 24, server.data(),
                    hello.data() + 8, nodeKey) != 0)
    return false;
  m_stage = "Relay version failed";
  json::Document doc;
  return json::Document::ParseText({reinterpret_cast<const char*>(plain.data()), plain.size()}, {},
                                   &doc, nullptr) == json::Result::SUCCESS &&
         doc.GetRoot().GetMember("version").GetIntegerValue(0) == 2;
}
bool Relay::Ping()
{
  std::array<uint8_t, 8> nonce;
  if (tls::GenerateRandom(std::as_writable_bytes(std::span(nonce))) != tls::Result::SUCCESS ||
      !Write(0x12, nonce))
    return false;
  for (unsigned i = 0; i < 16; ++i)
  {
    uint8_t type;
    std::vector<uint8_t> payload;
    if (!Read(type, payload))
      return false;
    if (type == 0x13 && std::equal(payload.begin(), payload.end(), nonce.begin(), nonce.end()))
      return true;
    if (type == 0x12 && payload.size() == 8 && !Write(0x13, payload))
      return false;
  }
  return false;
}
} // namespace kodi::tailscale
