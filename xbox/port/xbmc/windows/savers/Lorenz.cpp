/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2002, 2009 Sören Sonnenburg <sonne@debian.org>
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
  struct Point
  {
    float x, y, z;
  };
  std::array<Point, 2000> path{};
  unsigned head{};
  float angle{};

public:
  Animation()
  {
    path[0] = {20, 5, -5};
    for (size_t i = 1; i < path.size(); ++i)
    {
      const auto& p = path[i - 1];
      path[i] = {p.x + 11 * (p.y - p.x) * 0.02f, p.y + (15 * p.x - p.y - p.x * p.z) * 0.02f,
                 p.z + (p.x * p.y - 3 * p.z) * 0.02f};
    }
  }
  void Step() override
  {
    head = (head + 5) % path.size();
    angle = std::fmod(angle + 0.006f, 6.2831853f);
    const float c = std::cos(angle), s = std::sin(angle);
    int lastX = 0, lastY = 0;
    for (size_t i = 0; i < path.size(); ++i)
    {
      const auto& p = path[i];
      const int x = Width / 2 + int((p.x * c + p.y * s) * 6), y = Height / 2 - int((p.z - 14) * 6);
      const float light = 1.f - float((head + path.size() - i) % path.size()) / path.size();
      if (i)
        Line(lastX, lastY, x, y, RGB(light, 0.2f + 0.7f * light, 1.f));
      lastX = x;
      lastY = y;
    }
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::Lorenz()
{
  return std::make_unique<Animation>();
}
