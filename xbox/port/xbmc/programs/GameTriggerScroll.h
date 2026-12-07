// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>

namespace KODI::GAME
{
// A tap always moves one row. Recalculate on every input poll so easing off
// during a long hold immediately restores fine control.
inline int GameTriggerRows(float pressure, unsigned int heldMs, unsigned int sinceStepMs, bool first)
{
  if (first)
    return 1;

  pressure = std::clamp(pressure, 0.0f, 1.0f);
  const auto repeatDelay = static_cast<unsigned int>(350 - 130 * pressure);
  const auto repeatInterval = static_cast<unsigned int>(180 - 90 * pressure);
  if (heldMs < repeatDelay || sinceStepMs < repeatInterval)
    return 0;

  const float ramp = std::min(1.0f, (heldMs - repeatDelay) / 900.0f);
  return 1 + static_cast<int>(pressure * pressure * (3 + 17 * ramp));
}
} // namespace KODI::GAME
