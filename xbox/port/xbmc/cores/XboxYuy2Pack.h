// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
namespace XboxVideo {
// Pack eight Y samples and four samples from each chroma plane per iteration.
// The texture unit handles scaling and conversion while drawing Kodi's quad.
inline void PackYuy2(unsigned char* surface, unsigned pitch, unsigned width, unsigned height, const uint8_t* const data[], const int stride[])
{
  for (unsigned y = 0; y < height; ++y)
  {
    const auto* luma = data[0] + y * stride[0];
    const auto* cb = data[1] + (y / 2) * stride[1];
    const auto* cr = data[2] + (y / 2) * stride[2];
    auto* row = surface + y * pitch;
    unsigned x = 0;
    for (; x + 8 <= width; x += 8)
    {
      __asm__ volatile(
          "movd (%[cb]), %%mm0\n\t"
          "movd (%[cr]), %%mm1\n\t"
          "punpcklbw %%mm1, %%mm0\n\t"
          "movq (%[luma]), %%mm1\n\t"
          "movq %%mm1, %%mm2\n\t"
          "punpcklbw %%mm0, %%mm1\n\t"
          "punpckhbw %%mm0, %%mm2\n\t"
          "movntq %%mm1, (%[dst])\n\t"
          "movntq %%mm2, 8(%[dst])"
          : : [luma]"r"(luma+x), [cb]"r"(cb+x/2), [cr]"r"(cr+x/2), [dst]"r"(row+2*x)
          : "mm0", "mm1", "mm2", "memory");
    }
    for (; x < width; x += 2)
    {
      row[2*x] = luma[x];
      row[2*x+1] = cb[x/2];
      row[2*x+2] = luma[x+1];
      row[2*x+3] = cr[x/2];
    }
  }
  __asm__ volatile("emms\n\tsfence" ::: "memory");
}

}
