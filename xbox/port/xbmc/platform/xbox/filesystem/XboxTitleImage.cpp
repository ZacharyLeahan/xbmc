// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxTitleImage.h"
#include "filesystem/File.h"
#include <array>
#include <cstring>

bool FindXboxTitleImage(XFILE::CFile& file, uint32_t& offset, uint32_t& length)
{
  constexpr char iconName[] = "$$XTIMAGE";
  std::array<uint32_t, 0x124 / 4> header{};
  if (file.Seek(0) != 0 || file.Read(header.data(), sizeof(header)) != sizeof(header) ||
      std::memcmp(header.data(), "XBEH", 4) != 0)
    return false;
  const uint32_t base = header[0x104 / 4], headerSize = header[0x108 / 4];
  const uint32_t count = header[0x11c / 4], table = header[0x120 / 4];
  const auto fileLength = file.GetLength();
  constexpr unsigned int sectionSize = 56;
  if (table < base || headerSize > fileLength || count > 1024 ||
      static_cast<uint64_t>(table - base) + count * sectionSize > headerSize)
    return false;
  for (uint32_t i = 0; i < count; ++i)
  {
    const int64_t location = static_cast<int64_t>(table - base) + i * sectionSize;
    std::array<uint32_t, 6> section{};
    if (file.Seek(location) != location || file.Read(section.data(), sizeof(section)) != sizeof(section))
      return false;
    const auto name = section[5], raw = section[3], size = section[4];
    if (!(section[0] & 8) || name < base ||
        static_cast<uint64_t>(name - base) + sizeof(iconName) > headerSize ||
        size < 8 || size > 2 * 1024 * 1024 || static_cast<int64_t>(raw) + size > fileLength)
      continue;
    char text[sizeof(iconName)]{};
    if (file.Seek(name - base) == name - base && file.Read(text, sizeof(text)) == sizeof(text) &&
        std::memcmp(text, iconName, sizeof(text)) == 0)
    {
      offset = raw;
      length = size;
      return true;
    }
  }
  return false;
}
