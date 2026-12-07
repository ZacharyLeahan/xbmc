/*
 *  Copyright (C) 2012-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "PngIO.h"

#include "utils/log.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <memory>
#include <new>

namespace
{
// Decode one scanline at a time. A stock Xbox cannot afford a full-size
// RGBA copy of every cover before uploading its much smaller wall texture.
bool DecodeThumbnail(spng_ctx* ctx, const spng_ihdr& header, unsigned int step,
                     unsigned char* pixels, unsigned int pitch)
{
  if (header.width > std::numeric_limits<size_t>::max() / 4)
    return false;
  const size_t rowBytes = static_cast<size_t>(header.width) * 4;
  std::unique_ptr<unsigned char[]> row(new (std::nothrow) unsigned char[rowBytes]);
  if (!row || spng_decode_image(ctx, nullptr, 0, SPNG_FMT_RGBA8,
                               SPNG_DECODE_TRNS | SPNG_DECODE_PROGRESSIVE) != 0)
    return false;

  // Adam7 scanlines contain only pixels belonging to the current pass.
  constexpr unsigned int starts[]{0, 4, 0, 2, 0, 1, 0};
  constexpr unsigned int strides[]{8, 8, 4, 4, 2, 2, 1};
  int status = 0;
  while (status != SPNG_EOI)
  {
    spng_row_info info{};
    if (spng_get_row_info(ctx, &info) != 0)
      return false;
    status = spng_decode_scanline(ctx, row.get(), rowBytes);
    if (status != 0 && status != SPNG_EOI)
      return false;
    if (info.row_num % step != 0)
      continue;
    const unsigned int start = header.interlace_method ? starts[info.pass] : 0;
    const unsigned int stride = header.interlace_method ? strides[info.pass] : 1;
    auto* dst = pixels + static_cast<size_t>(info.row_num / step) * pitch;
    for (unsigned int x = start; x < header.width; x += stride)
    {
      if (x % step != 0)
        continue;
      const auto* src = row.get() + (x - start) / stride * 4;
      auto* pixel = dst + x / step * 4;
      pixel[0] = src[2];
      pixel[1] = src[1];
      pixel[2] = src[0];
      pixel[3] = src[3];
    }
  }
  return true;
}
}

CPngIO::CPngIO()
  : m_pngBuffer(nullptr)
  , m_pngSize(0)
{
  m_hasAlpha = false;
  memset(&m_ihdr, 0, sizeof(m_ihdr));
}

CPngIO::~CPngIO() = default;

bool CPngIO::LoadImageFromMemory(unsigned char* buffer, unsigned int bufSize,
                                unsigned int width, unsigned int height)
{
  if (!buffer || bufSize == 0)
    return false;

  m_pngBuffer = buffer;
  m_pngSize   = bufSize;

  spng_ctx* ctx = spng_ctx_new(0);
  if (!ctx)
    return false;

  if (spng_set_png_buffer(ctx, buffer, bufSize) != 0)
  {
    spng_ctx_free(ctx);
    return false;
  }

  if (spng_get_ihdr(ctx, &m_ihdr) != 0)
  {
    spng_ctx_free(ctx);
    return false;
  }

  m_width  = m_ihdr.width;
  m_height = m_ihdr.height;
  m_originalWidth  = m_width;
  m_originalHeight = m_height;
  m_sampleStep = 1;
  while (width && height && (m_width > 1 || m_height > 1) &&
         ((m_width + 1) / 2 >= width || (m_height + 1) / 2 >= height))
  {
    m_width = (m_width + 1) / 2;
    m_height = (m_height + 1) / 2;
    m_sampleStep *= 2;
  }
  m_orientation = 0;

  spng_trns transparency{};
  m_hasAlpha = (m_ihdr.color_type == 4 || m_ihdr.color_type == 6 ||
                spng_get_trns(ctx, &transparency) == 0);

  spng_ctx_free(ctx);
  return true;
}

bool CPngIO::Decode(unsigned char * const pixels, unsigned int width, unsigned int height,
                    unsigned int pitch, unsigned int format)
{
  if (!pixels || m_width == 0 || m_height == 0 || m_width > width || m_height > height ||
      m_width > pitch / 4 || pitch > std::numeric_limits<size_t>::max() / m_height)
    return false;
  spng_ctx* ctx = spng_ctx_new(0);
  if (!ctx)
    return false;

  if (spng_set_png_buffer(ctx, m_pngBuffer, m_pngSize) != 0)
  {
    spng_ctx_free(ctx);
    return false;
  }

  if (m_sampleStep > 1)
  {
    const bool ok = DecodeThumbnail(ctx, m_ihdr, m_sampleStep, pixels, pitch);
    spng_ctx_free(ctx);
    return ok;
  }

  size_t decoded_size = 0;
  if (spng_decoded_image_size(ctx, SPNG_FMT_RGBA8, &decoded_size) != 0)
  {
    spng_ctx_free(ctx);
    return false;
  }

  const size_t rowBytes = static_cast<size_t>(m_width) * 4;
  if (decoded_size != rowBytes * m_height)
  {
    spng_ctx_free(ctx);
    return false;
  }
  int ret = spng_decode_image(ctx, pixels, decoded_size, SPNG_FMT_RGBA8, SPNG_DECODE_TRNS);

  spng_ctx_free(ctx);

  if (ret != 0)
  {
    CLog::Log(LOGERROR, "libspng decode failed");
    return false;
  }

  // Decode directly into the GPU upload buffer. Move the last row first
  // so expanding a padded pitch cannot overwrite another packed source row.
  for (unsigned int y = m_height; y-- > 0;)
  {
    auto* dst = pixels + static_cast<size_t>(y) * pitch;
    if (pitch != rowBytes)
      std::memmove(dst, pixels + y * rowBytes, rowBytes);
    for (size_t x = 0; x < rowBytes; x += 4)
      std::swap(dst[x], dst[x + 2]);
  }

  return true;
}

bool CPngIO::CreateThumbnailFromSurface(unsigned char* bufferin, unsigned int width,
                                        unsigned int height, unsigned int format,
                                        unsigned int pitch,
                                        const std::string& destFile,
                                        unsigned char* &bufferout,
                                        unsigned int &bufferoutSize)
{
  bufferout = nullptr;
  bufferoutSize = 0;
  return false;
}

void CPngIO::ReleaseThumbnailBuffer()
{
}
