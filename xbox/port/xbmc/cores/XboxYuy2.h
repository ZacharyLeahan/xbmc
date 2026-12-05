// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <pbkit/pbkit.h>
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

namespace
{
constexpr unsigned pbglControl = NV097_SET_CONTROL0_TEXTURE_PERSPECTIVE_ENABLE |
                                 NV097_SET_CONTROL0_STENCIL_WRITE_ENABLE;
}
inline void BindYuy2(const void* surface, unsigned pitch, unsigned width, unsigned height)
{
  // Same texture DMA context and 2D sampler as pbGL's texture on unit zero.
  constexpr unsigned format = 2 | NV097_SET_TEXTURE_FORMAT_BORDER_SOURCE | (2u << 4) |
      (NV097_SET_TEXTURE_FORMAT_COLOR_LC_IMAGE_CR8YB8CB8YA8 << 8) | (1u << 16);
  auto* cmd = pb_begin();
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_OFFSET, MmGetPhysicalAddress(const_cast<void*>(surface)));
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_FORMAT, format);
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_CONTROL1, pitch << 16);
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_IMAGE_RECT, (width << 16) | height);
  cmd = pb_push1(cmd, NV097_SET_CONTROL0, pbglControl | NV097_SET_CONTROL0_COLOR_SPACE_CONVERT_CRYCB_TO_RGB);
  pb_end(cmd);
}
inline void EndYuy2()
{
  auto* cmd = pb_begin();
  cmd = pb_push1(cmd, NV097_SET_CONTROL0, pbglControl);
  pb_end(cmd);
}

}
