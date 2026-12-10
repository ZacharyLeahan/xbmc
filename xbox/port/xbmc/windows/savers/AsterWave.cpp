/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2007 Asteron (http://asteron.projects.googlepages.com/home)
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */
#include "Effect.h"

#include <array>
namespace
{
// Height, velocity, damping and eight-neighbour tension from WaterField::Step.
class Animation final : public XboxSavers::Effect
{
  static constexpr int Columns = 70, Rows = 40;
  struct Point
  {
    float height{}, velocity{};
  };
  std::array<Point, Columns * Rows> grid{};
  unsigned frame{};
  void Step() override
  {
    if (frame++ % 14 == 0)
      grid[(2 + rand() % (Rows - 4)) * Columns + 2 + rand() % (Columns - 4)].velocity = 16.f;
    for (int y = 1; y < Rows - 1; ++y)
      for (int x = 1; x < Columns - 1; ++x)
      {
        auto& p = grid[y * Columns + x];
        float tension = 0;
        for (int dy = -1; dy <= 1; ++dy)
          for (int dx = -1; dx <= 1; ++dx)
            tension += grid[(y + dy) * Columns + x + dx].height - p.height;
        p.velocity += 0.12f * tension - 0.025f * p.velocity - 0.002f * p.height;
      }
    for (auto& p : grid)
      p.height += p.velocity;
    for (int y = 1; y < Rows - 1; ++y)
      for (int x = 1; x < Columns - 1; ++x)
      {
        const auto i = y * Columns + x;
        const float light =
            std::clamp(0.42f + (grid[i + 1].height - grid[i].height) * 0.22f, 0.f, 1.f);
        const int left = Width / 2 + (x - Columns / 2) * (4 + y / 10);
        const int top = 25 + y * 5 - int(grid[i].height * 3);
        Line(left, top, left + 4 + y / 10, 25 + y * 5 - int(grid[i + 1].height * 3),
             RGB(light * 0.25f, light * 0.9f, light));
      }
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::AsterWave()
{
  return std::make_unique<Animation>();
}
