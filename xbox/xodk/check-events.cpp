// SPDX-License-Identifier: GPL-2.0-or-later
#include "threads/Event.h"

#include <SDL3/SDL_log.h>
#include <chrono>
#include <thread>

int main()
{
  using namespace std::chrono_literals;
  CEvent event;
  if (event.Wait(20ms))
  {
    SDL_Log("Kodi event timeout failed");
    return 1;
  }
  std::thread worker([&event] { event.Set(); });
  const bool woke = event.Wait(2s);
  worker.join();
  const bool reset = !event.Wait(0ms);
  SDL_Log("Kodi event wake=%d auto-reset=%d", woke, reset);
  return woke && reset ? 0 : 1;
}
