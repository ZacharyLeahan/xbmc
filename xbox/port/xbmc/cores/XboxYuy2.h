// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "XboxYuy2Pack.h"
#ifdef XODK
#include <xodk/graphics/gpu.h>
#include "runtime/kernel/kernel.h"
#else
#include <pbkit/pbkit.h>
#endif
namespace XboxVideo {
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
#ifdef XODK
  auto* cmd = xodk_gpu_begin_push();
  cmd = xodk_gpu_method(cmd, NV097_SET_TEXTURE_OFFSET, MmGetPhysicalAddress(const_cast<void*>(surface)));
  cmd = xodk_gpu_method(cmd, NV097_SET_TEXTURE_FORMAT, format);
  cmd = xodk_gpu_method(cmd, NV097_SET_TEXTURE_CONTROL1, pitch << 16);
  cmd = xodk_gpu_method(cmd, NV097_SET_TEXTURE_IMAGE_RECT, (width << 16) | height);
  cmd = xodk_gpu_method(cmd, NV097_SET_CONTROL0, pbglControl | NV097_SET_CONTROL0_COLOR_SPACE_CONVERT_CRYCB_TO_RGB);
  xodk_gpu_end_push(cmd);
#else
  auto* cmd = pb_begin();
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_OFFSET, MmGetPhysicalAddress(const_cast<void*>(surface)));
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_FORMAT, format);
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_CONTROL1, pitch << 16);
  cmd = pb_push1(cmd, NV097_SET_TEXTURE_IMAGE_RECT, (width << 16) | height);
  cmd = pb_push1(cmd, NV097_SET_CONTROL0, pbglControl | NV097_SET_CONTROL0_COLOR_SPACE_CONVERT_CRYCB_TO_RGB);
  pb_end(cmd);
#endif
}
inline void EndYuy2()
{
#ifdef XODK
  auto* cmd = xodk_gpu_begin_push();
  cmd = xodk_gpu_method(cmd, NV097_SET_CONTROL0, pbglControl);
  xodk_gpu_end_push(cmd);
#else
  auto* cmd = pb_begin();
  cmd = pb_push1(cmd, NV097_SET_CONTROL0, pbglControl);
  pb_end(cmd);
#endif
}

}
