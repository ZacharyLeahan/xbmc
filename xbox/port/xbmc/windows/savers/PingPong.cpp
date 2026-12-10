/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2005 Joakim Eriksson <je@plane9.com>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */
#include "Effect.h"
namespace
{
class Animation final : public XboxSavers::Effect
{
  float x = Width / 2, y = Height / 2;
  float vx = Width * 0.42f, vy = Height * 0.43f;
  float paddles[2] = {Height / 2, Height / 2};
  void Step() override
  {
    for (int side = 0; side < 2; ++side)
    {
      const bool approaching = side == 0 ? vx < 0 : vx > 0;
      const float step = (approaching ? 500.f : 250.f) / 30;
      paddles[side] += std::clamp(y - paddles[side], -step, step);
      Rect(side == 0 ? 18 : Width - 20, int(paddles[side]) - 10, 2, 20, 0xffffffff);
    }
    if ((y >= Height * 7 / 8 && vy > 0) || (y <= Height / 8 && vy < 0))
      vy = -vy;
    if ((x <= 22 && vx < 0) || (x >= Width - 22 && vx > 0))
      vx = -vx;
    x += vx / 30;
    y += vy / 30;
    Rect(int(x) - 2, int(y) - 2, 4, 4, 0xffffffff);
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::PingPong()
{
  return std::make_unique<Animation>();
}
