// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "iimage.h"
#include <cstdint>

// The first texture in an original Xbox title or save image (XPR0).
class CXboxPackedImage final : public IImage
{
public:
  bool LoadImageFromMemory(unsigned char* data, unsigned int length, unsigned int, unsigned int) override;
  bool Decode(unsigned char* pixels, unsigned int width, unsigned int height,
              unsigned int pitch, unsigned int) override;
  bool CreateThumbnailFromSurface(unsigned char*, unsigned int, unsigned int, unsigned int,
                                  unsigned int, const std::string&, unsigned char*& output,
                                  unsigned int& size) override
  {
    output = nullptr;
    size = 0;
    return false;
  }
private:
  const uint8_t* m_data{};
  uint8_t m_format{};
};
