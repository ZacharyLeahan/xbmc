#include <chrono>
#include <cstdint>
#include <span>

#include <xodk/network/tls.hpp>
extern "C"
{
#include "lwip/sys.h"
}

extern "C" uint32_t wireguard_sys_now()
{
  return sys_now();
}

extern "C" bool wireguard_random_bytes(void* buffer, size_t length)
{
  return xodk::network::tls::GenerateRandom({static_cast<std::byte*>(buffer), length}) ==
         xodk::network::tls::Result::SUCCESS;
}

// The network interface and timer are both serviced under the lwIP core lock.
extern "C" void wireguard_tai64n_now(uint8_t* out)
{
  using namespace std::chrono;
  static int64_t last = 0;
  const auto now = duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count();
  last = now > last ? now : last + 1;
  const uint64_t seconds = 0x400000000000000aULL + last / 1000000000;
  const uint32_t nanos = last % 1000000000;
  for (unsigned i = 0; i < 8; ++i)
    out[i] = seconds >> ((7 - i) * 8);
  for (unsigned i = 0; i < 4; ++i)
    out[8 + i] = nanos >> ((3 - i) * 8);
}
extern "C" bool wireguard_is_under_load()
{
  // Only called on the core thread after checking the packet MAC.
  static uint32_t start = 0, count = 0;
  const auto now = sys_now();
  if (now - start >= 1000)
  {
    start = now;
    count = 0;
  }
  return ++count > 8;
}
