// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 xbmc-nxdk contributors
#include <xodk/runtime/memory.hpp>
#include <cstdio>

int main()
{
  const auto total = xodk::runtime::memory::GetTotalMemoryBytes();
  const auto available = xodk::runtime::memory::GetAvailableMemoryBytes();
  auto* f = std::fopen("D:\\ram-result.txt", "w");
  if (!f) return 1;
  std::fprintf(f, "total_bytes=%u available_bytes=%u\n", unsigned(total), unsigned(available));
  return std::fclose(f);
}
