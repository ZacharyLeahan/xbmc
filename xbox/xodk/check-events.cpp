// SPDX-License-Identifier: GPL-2.0-or-later
#include "threads/Event.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

int main()
{
  using namespace std::chrono_literals;
  using Clock = std::chrono::steady_clock;
  CEvent event;
  const auto start = Clock::now();
  const bool timedOut = !event.Wait(20ms);
  const auto timeoutMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
  event.Set();
  const bool preSignaled = event.Wait(0ms) && !event.Wait(0ms);

  unsigned int passed = 0;
  long long maxWakeMs = 0;
  for (unsigned int trial = 0; trial < 32; ++trial)
  {
    bool woke = false;
    Clock::time_point returned;
    std::thread waiter([&] {
      woke = event.Wait(2s);
      returned = Clock::now();
    });
    // getNumWaits takes the event mutex. Observing one waiter means Wait has
    // released that mutex inside the condition-variable wait.
    const auto deadline = Clock::now() + 1s;
    while (!event.getNumWaits() && Clock::now() < deadline)
      std::this_thread::sleep_for(1ms);
    const bool waiting = event.getNumWaits() == 1;
    const auto signal = Clock::now();
    event.Set();
    waiter.join();
    const auto wakeMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(returned - signal).count();
    maxWakeMs = std::max<long long>(maxWakeMs, wakeMs);
    if (waiting && woke && wakeMs >= 0 && wakeMs < 500 && !event.Wait(0ms))
      ++passed;
    else
      break;
  }
  char result[200];
  std::snprintf(result, sizeof(result),
                "timeout=%d timeoutMs=%lld preSignaled=%d blockedWakeReset=%u/32 maxWakeMs=%lld\n",
                timedOut, static_cast<long long>(timeoutMs.count()), preSignaled, passed, maxWakeMs);
  ::printf("%s", result);
  if (auto* file = std::fopen("D:\\kodi-event-check.txt", "w"))
  {
    std::fputs(result, file);
    std::fclose(file);
  }
  return !(timedOut && timeoutMs >= 15ms && preSignaled && passed == 32);
}
