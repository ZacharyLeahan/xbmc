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

bool CheckRange(FILE* result, const char* label, bool crossBoundary)
{
  // Obtain an available address range, then create independent adjacent reservations there.
  auto* start = static_cast<unsigned char*>(
      VirtualAlloc(nullptr, 2 * reservation, MEM_RESERVE, PAGE_READWRITE));
  if (!start || !VirtualFree(start, 0, MEM_RELEASE))
  {
    std::fprintf(result, "%s: SETUP FAILED\n", label);
    return false;
  }
  void* left = VirtualAlloc(start, reservation, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  void* right =
      VirtualAlloc(start + reservation, reservation, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  bool ok = left == start && right == start + reservation;
  if (!ok)
    std::fprintf(result, "%s: SETUP FAILED\n", label);
  else
  {
    const size_t offset = crossBoundary ? reservation : 0;
    const int status = munmap(start, offset + page);
    const bool prefix = !crossBoundary || HasState(start, MEM_FREE);
    const bool released = HasState(start + offset, MEM_RESERVE);
    const bool suffix = HasState(start + offset + page, MEM_COMMIT);
    ok = status == 0 && prefix && released && suffix;
    std::fprintf(result, "%s: %s (return=%d page_reserved=%d suffix_committed=%d", label,
                 ok ? "PASS" : "FAIL", status, released, suffix);
    if (crossBoundary)
      std::fprintf(result, " first_reservation_free=%d", prefix);
    std::fprintf(result, ")\n");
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
  FILE* result = std::fopen("D:\\mapping-check.txt", "w");
  if (!result)
    return 1;
  const bool partial = CheckRange(result, "Partial release", false);
  const bool adjacent = CheckRange(result, "Cross-reservation release", true);
  const bool passed = partial && adjacent;
  std::fprintf(result, "Adjacent range and partial release: %s\n", passed ? "PASS" : "FAIL");
  return std::fclose(result) == 0 && passed ? 0 : 1;
}
