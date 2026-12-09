// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 xbmc-nxdk contributors
#include <cstdint>
#include <cstdio>

#include <sys/mman.h>
#include <windows.h>

namespace
{
constexpr size_t reservation = 64 * 1024;
constexpr size_t page = 4096;

bool HasState(const void* address, DWORD state)
{
  MEMORY_BASIC_INFORMATION info{};
  return VirtualQuery(address, &info, sizeof(info)) && info.State == state;
}

bool AdjacentAndPartial()
{
  // Obtain an available address range, then create independent adjacent reservations there.
  auto* start = static_cast<unsigned char*>(
      VirtualAlloc(nullptr, 2 * reservation, MEM_RESERVE, PAGE_READWRITE));
  if (!start || !VirtualFree(start, 0, MEM_RELEASE))
    return false;
  void* left = VirtualAlloc(start, reservation, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  void* right =
      VirtualAlloc(start + reservation, reservation, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  bool ok = left == start && right == start + reservation;
  if (ok)
  {
    // A shorter request at the start of a reservation must preserve the suffix.
    ok = munmap(start, page) == 0 && HasState(start, MEM_RESERVE) &&
         HasState(start + page, MEM_COMMIT);
    // Release all of the first reservation and only one page of the second.
    ok = ok && munmap(start, reservation + page) == 0 && HasState(start, MEM_FREE) &&
         HasState(start + reservation, MEM_RESERVE) &&
         HasState(start + reservation + page, MEM_COMMIT);
  }
  if (left && !HasState(left, MEM_FREE))
    VirtualFree(left, 0, MEM_RELEASE);
  if (right && !HasState(right, MEM_FREE))
    VirtualFree(right, 0, MEM_RELEASE);
  return ok;
}
} // namespace

int main()
{
  const bool passed = AdjacentAndPartial();
  if (FILE* result = std::fopen("D:\\mapping-check.txt", "w"))
  {
    std::fprintf(result, "Adjacent range and partial release: %s\n", passed ? "PASS" : "FAIL");
    std::fclose(result);
  }
  return passed ? 0 : 1;
}
