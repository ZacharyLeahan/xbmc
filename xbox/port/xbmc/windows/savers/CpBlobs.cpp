/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) Simon Windmill (siw@coolpowers.com)
 *  Ported to Kodi GL4 by Alwin Esch <alwinus@kodi.tv>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */
#include "Effect.h"

#include <array>
namespace
{
// Sample the upstream inverse-square metaball field and shade its front surface.
class Animation final : public XboxSavers::Effect
{
  struct Point
  {
    float x, y, z;
  };
  std::array<Point, 5> points;
  float time{};
  float Field(float x, float y, float z) const
  {
    float sum = 0;
    for (const auto& p : points)
    {
      const float dx = x - p.x, dy = y - p.y, dz = z - p.z;
      sum += 0.013f / (0.00001f + dx * dx + dy * dy + dz * dz);
    }
    return sum;
  }
  void Step() override
  {
    time += 0.028f;
    for (size_t i = 0; i < points.size(); ++i)
      points[i] = {0.5f + 0.26f * std::sin(time * (0.7f + i * 0.21f) + i),
                   0.5f + 0.26f * std::sin(time * (1.3f - i * 0.13f) + i * 2),
                   0.5f + 0.18f * std::sin(time * (0.9f + i * 0.12f) + i * 3)};
    constexpr int block = 4;
    for (int y = 0; y < Height; y += block)
      for (int x = (Width - Height) / 2; x < (Width + Height) / 2; x += block)
      {
        const float u = float(x - (Width - Height) / 2) / Height, v = float(y) / Height;
        for (float z = 0.9f; z > 0.15f; z -= 0.04f)
        {
          if (Field(u, v, z) < 1.f)
            continue;
          const float light = std::clamp(
              0.5f + Field(u + 0.015f, v + 0.015f, z) - Field(u - 0.015f, v - 0.015f, z), 0.f, 1.f);
          Rect(x, y, block, block,
               RGB(0.2f + 0.7f * light, 0.09f + 0.55f * light, 0.33f + 0.6f * light));
          break;
        }
      }
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::CpBlobs()
{
  return std::make_unique<Animation>();
}
