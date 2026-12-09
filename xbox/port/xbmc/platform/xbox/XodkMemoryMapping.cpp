// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 xbmc-nxdk contributors
// Runtime integration for Koos and the XODK contributors' v0.1.11 memory_mapping.cpp.
// Link the matching runtime translation unit so its other entry points stay in sync.
#define munmap xodk_v0111_munmap
#include "runtime/c/memory_mapping.cpp"
#undef munmap

#include <cstdint>
#include <limits>

namespace
{
bool QueryRegion(uintptr_t address, MEMORY_BASIC_INFORMATION& region)
{
  return NT_SUCCESS(NtQueryVirtualMemory(reinterpret_cast<void*>(address), &region)) &&
         region.RegionSize > 0;
}

uintptr_t RegionEnd(const MEMORY_BASIC_INFORMATION& region)
{
  return reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
}
} // namespace

extern "C" int munmap(void* address, size_t length)
{
  const uintptr_t start = reinterpret_cast<uintptr_t>(address);
  constexpr uintptr_t pageMask = PAGE_SIZE - 1;
  if (!start || !length || (start & pageMask) ||
      length > std::numeric_limits<uintptr_t>::max() - start - pageMask)
  {
    errno = EINVAL;
    return -1;
  }
  const uintptr_t end = (start + length + pageMask) & ~pageMask;
  // dlmalloc coalesces adjacent mappings. MEM_RELEASE covers one kernel
  // reservation, even when the allocator supplies a longer range.
  for (uintptr_t cursor = start; cursor < end;)
  {
    MEMORY_BASIC_INFORMATION region{};
    if (!QueryRegion(cursor, region))
      break;
    uintptr_t next = RegionEnd(region);
    if (next <= cursor)
      break;
    void* base = reinterpret_cast<void*>(cursor);
    bool whole = region.AllocationBase == base;
    if (whole)
    {
      // Protection or commit state can split one reservation into several
      // query regions. Release it only when the request covers all of it.
      MEMORY_BASIC_INFORMATION following{};
      while (next <= end && QueryRegion(next, following) &&
             following.AllocationBase == region.AllocationBase)
      {
        const uintptr_t boundary = RegionEnd(following);
        if (boundary <= next)
        {
          errno = EINVAL;
          return -1;
        }
        next = boundary;
      }
      whole = next <= end;
    }
    if (!whole)
      next = RegionEnd(region) < end ? RegionEnd(region) : end;
    SIZE_T amount = whole ? 0 : next - cursor;
    if ((whole || region.State == MEM_COMMIT) &&
        !NT_SUCCESS(NtFreeVirtualMemory(&base, &amount, whole ? MEM_RELEASE : MEM_DECOMMIT)))
      break;
    cursor = next;
    if (cursor == end)
      return 0;
  }
  errno = EINVAL;
  return -1;
}
