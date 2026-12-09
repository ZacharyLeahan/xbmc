// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "filesystem/IFile.h"

#include <string_view>

namespace XFILE
{
class CXboxHttpFile final : public IFile
{
public:
  ~CXboxHttpFile() override;
  bool Open(const CURL& url) override;
  static bool ProbeContentType(const CURL& url, std::string& type);
  bool Exists(const CURL& url) override;
  int Stat(const CURL& url, struct __stat64* out) override;
  int64_t GetPosition() override;
  int64_t GetLength() override;
  void Close() override;
  int64_t Seek(int64_t offset, int origin) override;
  ssize_t Read(void* dst, size_t size) override;

private:
  void Disconnect();
  static bool Number(std::string_view text, int64_t& value);
  bool Request(int64_t start);
  bool ConnectAndReadHeaders(int64_t start);
  int m_fd{-1}, m_port{80};
  int64_t m_position{0}, m_length{-1};
  std::string m_host, m_target, m_pending, m_contentType;
};
} // namespace XFILE
