// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxPackedImage.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>

namespace
{
template<typename T>
T ReadLE(const uint8_t* p)
{
  T value;
  std::memcpy(&value, p, sizeof(value));
  return value; // The original Xbox is little-endian.
}

using Pixel = std::array<uint8_t, 4>; // BGRA for Kodi's texture uploader.
Pixel Color565(uint16_t color)
{
  const uint8_t b = color & 31, g = (color >> 5) & 63, r = (color >> 11) & 31;
  return {static_cast<uint8_t>((b << 3) | (b >> 2)), static_cast<uint8_t>((g << 2) | (g >> 4)),
          static_cast<uint8_t>((r << 3) | (r >> 2)), 255};
}

void DecodeBlock(const uint8_t* block, unsigned int format, uint8_t* dst, unsigned int pitch,
                 unsigned int width, unsigned int height)
{
  const auto* color = block + (format == 0x0c ? 0 : 8);
  const uint16_t c0 = ReadLE<uint16_t>(color), c1 = ReadLE<uint16_t>(color + 2);
  const uint32_t indices = ReadLE<uint32_t>(color + 4);
  Pixel colors[]{Color565(c0), Color565(c1), {0, 0, 0, 255}, {0, 0, 0, 255}};
  if (format != 0x0c || c0 > c1)
    for (unsigned int k = 0; k < 3; ++k)
    {
      colors[2][k] = (2 * colors[0][k] + colors[1][k]) / 3;
      colors[3][k] = (colors[0][k] + 2 * colors[1][k]) / 3;
    }
  else
  {
    for (unsigned int k = 0; k < 3; ++k)
      colors[2][k] = (colors[0][k] + colors[1][k]) / 2;
    colors[3][3] = 0;
  }

  uint8_t alpha[8]{};
  uint64_t alphaIndices{};
  if (format == 0x0e)
    alphaIndices = ReadLE<uint64_t>(block);
  else if (format == 0x0f)
  {
    alpha[0] = block[0];
    alpha[1] = block[1];
    const int divisor = alpha[0] > alpha[1] ? 7 : 5;
    for (int k = 1; k < divisor; ++k)
      alpha[k + 1] = ((divisor - k) * alpha[0] + k * alpha[1]) / divisor;
    if (divisor == 5) alpha[7] = 255;
    alphaIndices = ReadLE<uint64_t>(block) >> 16;
  }
  for (unsigned int y = 0; y < height; ++y)
    for (unsigned int x = 0; x < width; ++x)
    {
      const unsigned int i = y * 4 + x;
      auto pixel = colors[(indices >> (2 * i)) & 3];
      if (format == 0x0e) pixel[3] = ((alphaIndices >> (4 * i)) & 15) * 17;
      if (format == 0x0f) pixel[3] = alpha[(alphaIndices >> (3 * i)) & 7];
      std::memcpy(dst + static_cast<size_t>(y) * pitch + x * 4, pixel.data(), 4);
    }
}

unsigned int SwizzledOffset(unsigned int x, unsigned int y, unsigned int w, unsigned int h)
{
  unsigned int index = 0, outputBit = 1;
  for (unsigned int bit = 1; bit < w || bit < h; bit <<= 1)
  {
    if (bit < w)
    {
      if (x & bit)
        index |= outputBit;
      outputBit <<= 1;
    }
    if (bit < h)
    {
      if (y & bit)
        index |= outputBit;
      outputBit <<= 1;
    }
  }
  return index;
}
}

bool CXboxPackedImage::LoadImageFromMemory(unsigned char* bytes, unsigned int length,
                                          unsigned int, unsigned int)
{
  m_data = nullptr;
  if (!bytes || length < 32 || std::memcmp(bytes, "XPR0", 4) != 0)
    return false;
  const auto total = ReadLE<uint32_t>(bytes + 4), header = ReadLE<uint32_t>(bytes + 8);
  const auto common = ReadLE<uint32_t>(bytes + 12), offset = ReadLE<uint32_t>(bytes + 16);
  const auto gpu = ReadLE<uint32_t>(bytes + 24);
  if (total > length || header < 32 || header > total || offset > total - header ||
      ((common >> 16) & 7) != 4 || ((gpu >> 4) & 15) != 2)
    return false;
  m_format = (gpu >> 8) & 255;
  m_width = 1u << ((gpu >> 20) & 15);
  m_height = 1u << ((gpu >> 24) & 15);
  if (m_width > 512 || m_height > 512)
    return false;
  unsigned int required;
  if (m_format == 0x06 || m_format == 0x07)
    required = m_width * m_height * 4;
  else if (m_format == 0x0c || m_format == 0x0e || m_format == 0x0f)
    required = ((m_width + 3) / 4) * ((m_height + 3) / 4) * (m_format == 0x0c ? 8 : 16);
  else
    return false;
  if (required > total - header - offset)
    return false;
  m_data = bytes + header + offset;
  m_originalWidth = m_width;
  m_originalHeight = m_height;
  m_hasAlpha = m_format != 0x07;
  return true;
}

bool CXboxPackedImage::Decode(unsigned char* pixels, unsigned int width, unsigned int height,
                             unsigned int pitch, unsigned int)
{
  if (!m_data || !pixels || width < m_width || height < m_height || pitch / 4 < m_width ||
      pitch > std::numeric_limits<size_t>::max() / m_height)
    return false;
  if (m_format == 0x06 || m_format == 0x07)
  {
    for (unsigned int y = 0; y < m_height; ++y)
      for (unsigned int x = 0; x < m_width; ++x)
      {
        auto* dst = pixels + static_cast<size_t>(y) * pitch + x * 4;
        std::memcpy(dst, m_data + SwizzledOffset(x, y, m_width, m_height) * 4, 4);
        if (m_format == 0x07) dst[3] = 255;
      }
    return true;
  }
  const auto* block = m_data;
  for (unsigned int y = 0; y < m_height; y += 4)
    for (unsigned int x = 0; x < m_width; x += 4, block += m_format == 0x0c ? 8 : 16)
      DecodeBlock(block, m_format, pixels + static_cast<size_t>(y) * pitch + x * 4, pitch,
                  std::min(4u, m_width - x), std::min(4u, m_height - y));
  return true;
}
