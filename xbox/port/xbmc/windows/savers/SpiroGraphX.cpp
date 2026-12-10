/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2003 Holmes Futrell <holmes@neatosoftware.com>
 *  Ported to Kodi by Alwin Esch <alwinus@kodi.tv>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */
#include "Effect.h"

#include <array>
namespace
{
class Animation final : public XboxSavers::Effect
{
  float base = 3.01f;
  unsigned frame{};
  void Step() override
  {
    if (++frame % 900 == 0)
      base = 2.1f + (rand() % 200) / 100.f;
    base += 0.00023f;
    int prevX = 0, prevY = 0;
    for (int i = 0; i < 1500; ++i)
    {
      float x = 0, y = 0, power = 1;
      for (int n = 0; n < 3; ++n)
      {
        const float angle = i * power / 18.f;
        x += std::cos(angle) / power;
        y += std::sin(angle) / power;
        power *= base;
      }
      const int px = Width / 2 + int(85 * x), py = Height / 2 + int(85 * y);
      if (i)
        Line(prevX, prevY, px, py, RGB(0.3f + 0.7f * i / 1500, 0.9f, 1.f - 0.6f * i / 1500));
      prevX = px;
      prevY = py;
    }
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::SpiroGraphX()
{
  return std::make_unique<Animation>();
}
