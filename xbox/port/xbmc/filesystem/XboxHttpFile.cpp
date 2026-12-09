// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxHttpFile.h"

#include "URL.h"

#include <algorithm>
#include <charconv>
#include <cstring>

#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>

namespace XFILE
{
CXboxHttpFile::~CXboxHttpFile()
{
  Close();
}

bool CXboxHttpFile::Open(const CURL& url)
{
  Close();
  m_host = url.GetHostName();
  m_port = url.GetPort() ? url.GetPort() : 80;
  m_target = "/" + url.GetFileName() + url.GetOptions();
  if (m_host.empty() || m_host.find_first_of(" \r\n") != std::string::npos ||
      m_target.find_first_of(" \r\n") != std::string::npos)
    return false;
  return Request(0);
}

bool CXboxHttpFile::ProbeContentType(const CURL& url, std::string& type)
{
  CXboxHttpFile file;
  type.clear();
  if (!file.Open(url))
    return false;
  type = file.m_contentType;
  return !type.empty();
}

bool CXboxHttpFile::Exists(const CURL& url)
{
  CXboxHttpFile probe;
  return probe.Open(url);
}

int CXboxHttpFile::Stat(const CURL& url, struct __stat64* out)
{
  CXboxHttpFile probe;
  if (!probe.Open(url))
    return -1;
  *out = {};
  out->st_mode = S_IFREG;
  out->st_size = probe.GetLength();
  return 0;
}

int64_t CXboxHttpFile::GetPosition()
{
  return m_position;
}

int64_t CXboxHttpFile::GetLength()
{
  return m_length;
}

void CXboxHttpFile::Close()
{
  Disconnect();
  m_length = -1;
  m_position = 0;
}

int64_t CXboxHttpFile::Seek(int64_t offset, int origin)
{
  if (m_length < 0)
    return -1;
  const int64_t base = origin == SEEK_SET   ? 0
                       : origin == SEEK_CUR ? m_position
                       : origin == SEEK_END ? m_length
                                            : -1;
  if (base < 0 || offset < -base || offset > m_length - base)
    return -1;
  if (m_position != base + offset)
    Disconnect();
  return m_position = base + offset;
}

ssize_t CXboxHttpFile::Read(void* dst, size_t size)
{
  if (m_length < 0)
    return -1;
  if (!size || m_position == m_length)
    return 0;
  if (m_fd < 0 && !Request(m_position))
    return -1;
  size = std::min<int64_t>(size, m_length - m_position);
  ssize_t count;
  if (!m_pending.empty())
  {
    count = std::min(size, m_pending.size());
    memcpy(dst, m_pending.data(), count);
    m_pending.erase(0, count);
  }
  else
    count = recv(m_fd, dst, size, 0);
  if (count <= 0)
  {
    Disconnect();
    return -1;
  }
  m_position += count;
  return count;
}

void CXboxHttpFile::Disconnect()
{
  if (m_fd >= 0)
    close(m_fd);
  m_fd = -1;
  m_pending.clear();
}

bool CXboxHttpFile::Number(std::string_view text, int64_t& value)
{
  if (text.empty())
    return false;
  auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  return result.ec == std::errc{} && result.ptr == text.data() + text.size() && value >= 0;
}

bool CXboxHttpFile::Request(int64_t start)
{
  if (ConnectAndReadHeaders(start))
    return true;
  Disconnect();
  return false;
}

bool CXboxHttpFile::ConnectAndReadHeaders(int64_t start)
{
  addrinfo hints{}, *result = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  if (getaddrinfo(m_host.c_str(), std::to_string(m_port).c_str(), &hints, &result))
    return false;
  m_fd = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
  int timeout = 8000;
  if (m_fd >= 0)
  {
    setsockopt(m_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(m_fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
  }
  const bool connected = m_fd >= 0 && connect(m_fd, result->ai_addr, result->ai_addrlen) == 0;
  freeaddrinfo(result);
  if (!connected)
    return false;
  const std::string request =
      "GET " + m_target + " HTTP/1.1\r\nHost: " + m_host + ":" + std::to_string(m_port) +
      "\r\nConnection: close\r\nAccept-Encoding: identity\r\nRange: bytes=" +
      std::to_string(start) + "-\r\n\r\n";
  for (size_t sent = 0; sent < request.size();)
  {
    const auto n = send(m_fd, request.data() + sent, request.size() - sent, 0);
    if (n <= 0)
      return false;
    sent += n;
  }
  std::string headers;
  size_t end;
  while ((end = headers.find("\r\n\r\n")) == std::string::npos)
  {
    char block[1024];
    const auto n = recv(m_fd, block, sizeof(block), 0);
    if (n <= 0 || headers.size() >= 16384)
      return false;
    headers.append(block, n);
  }
  m_pending = headers.substr(end + 4);
  headers.resize(end + 2);
  for (char& c : headers)
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
  const size_t statusEnd = headers.find("\r\n");
  const auto status = headers.substr(0, statusEnd);
  auto begins = [](std::string_view text, std::string_view prefix)
  { return text.substr(0, prefix.size()) == prefix; };
  const bool partial = begins(status, "http/1.1 206 ") || begins(status, "http/1.0 206 ");
  if (!partial && (start || (!begins(status, "http/1.1 200 ") && !begins(status, "http/1.0 200 "))))
    return false;
  auto field = [&](const char* key) -> std::string_view
  {
    auto i = headers.find(key);
    if (i == std::string::npos)
      return {};
    i += strlen(key);
    i = headers.find_first_not_of(" \t", i);
    if (i == std::string::npos)
      return {};
    return std::string_view(headers).substr(i, headers.find("\r\n", i) - i);
  };
  const auto encoding = field("\r\ncontent-encoding:");
  if (!field("\r\ntransfer-encoding:").empty() || (!encoding.empty() && encoding != "identity"))
    return false;
  int64_t length;
  if (!Number(field("\r\ncontent-length:"), length))
    return false;
  int64_t total = length;
  if (partial)
  {
    auto range = field("\r\ncontent-range:");
    if (!begins(range, "bytes "))
      return false;
    range.remove_prefix(6);
    const auto dash = range.find('-'), slash = range.find('/');
    int64_t first, last;
    if (dash == range.npos || slash == range.npos || dash >= slash ||
        !Number(range.substr(0, dash), first) ||
        !Number(range.substr(dash + 1, slash - dash - 1), last) ||
        !Number(range.substr(slash + 1), total) || first != start || last != total - 1 ||
        total <= start || total - start != length)
      return false;
  }
  if (m_length >= 0 && total != m_length)
    return false;
  auto contentType = field("\r\ncontent-type:");
  m_contentType = std::string(contentType.substr(0, contentType.find(';')));
  m_length = total;
  return true;
}
} // namespace XFILE
