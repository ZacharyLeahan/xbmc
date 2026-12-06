// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sys/types.h>

// The demuxer uses only these four read-only Kodi file operations.
namespace XFILE
{
class CFile
{
public:
  bool Open(const char* path)
  {
    m_file.open(path, std::ios::binary);
    return m_file.is_open();
  }

  ssize_t Read(void* target, std::size_t count)
  {
    m_file.read(static_cast<char*>(target), count);
    return m_file.gcount();
  }

  int64_t Seek(int64_t offset, int origin = SEEK_SET)
  {
    m_file.clear();
    m_file.seekg(offset, origin == SEEK_END ? std::ios::end :
                         origin == SEEK_CUR ? std::ios::cur : std::ios::beg);
    return GetPosition();
  }

  int64_t GetPosition() { return m_file.tellg(); }

private:
  std::ifstream m_file;
};
}
