/*
 *  Copyright (C) 2004-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2004 Chris Barnett (Forza)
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
  struct Star
  {
    float x, y, z, speed;
    int sx{}, sy{};
    bool visible{};
  };
  std::array<Star, 350> stars;
  float angle{}, velocity{};
  static Star NewStar()
  {
    return {float(rand() % 640 - 320), float(rand() % 640 - 320), 640.f,
            1.f / std::sqrt(0.1f + (rand() % 990) * 0.01f)};
  }

public:
  Animation()
  {
    for (auto& s : stars)
    {
      s = NewStar();
      s.z = float(1 + rand() % 640);
    }
  }
  void Step() override
  {
    velocity += (6.f - velocity) * 0.01f;
    angle += 0.004f;
    const float c = std::cos(angle), sn = std::sin(angle);
    for (auto& s : stars)
    {
      s.z -= velocity * s.speed;
      if (s.z <= 1)
        s = NewStar();
      const int x = int(Width / 2 + (s.x * c + s.y * sn) * Width / 2 / s.z);
      const int y = int(Height / 2 + (s.y * c - s.x * sn) * Width / 2 / s.z);
      const bool visible = x >= 0 && x < Width && y >= 0 && y < Height;
      if (visible && s.visible)
      {
        const float light = 1.f - s.z / 700.f;
        Line(s.sx, s.sy, x, y, RGB(light, light, light));
      }
      s.sx = x;
      s.sy = y;
      s.visible = visible;
    }
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::Stars()
{
  return std::make_unique<Animation>();
}
