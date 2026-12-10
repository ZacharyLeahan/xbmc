/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 1999-2010 Terence M. Welsh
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
  static constexpr int N = 96, M = 54;
  std::array<std::array<float, 3>, N * M> previous{};
  std::array<float, 18> phase{}, velocity{};

public:
  Animation()
  {
    for (int i = 0; i < 18; ++i)
    {
      phase[i] = float(rand() % 6283) / 1000;
      velocity[i] = 0.0001f + float(rand() % 1000) / 10000;
    }
  }
  void Step() override
  {
    std::array<float, 18> c;
    for (int i = 0; i < 18; ++i)
    {
      phase[i] = std::fmod(phase[i] + velocity[i], 6.2831853f);
      c[i] = 0.9f * std::sin(phase[i]);
    }
    for (int j = 0; j < M; ++j)
      for (int i = 0; i < N; ++i)
      {
        const float x = (float(i) / (N - 1) - 0.5f) * 3,
                    y = (float(j) / (M - 1) - 0.5f) * 3 * M / N;
        auto& rgb = previous[j * N + i];
        const float r = 0.7f * (c[0] * x + c[1] * y + c[2] * (x * x + 1) + c[3] * x * y +
                                c[4] * rgb[1] + c[5] * rgb[2]);
        const float g = 0.7f * (c[6] * x + c[7] * y + c[8] * x * x + c[9] * (y * y - 1) +
                                c[10] * rgb[0] + c[11] * rgb[2]);
        const float b = 0.7f * (c[12] * x + c[13] * y + c[14] * (1 - x * y) + c[15] * y * y +
                                c[16] * rgb[0] + c[17] * rgb[1]);
        rgb[0] += std::clamp(r - rgb[0], -0.08f, 0.08f);
        rgb[1] += std::clamp(g - rgb[1], -0.08f, 0.08f);
        rgb[2] += std::clamp(b - rgb[2], -0.08f, 0.08f);
        Rect(i * 5, j * 5, 5, 5, RGB(std::abs(rgb[0]), std::abs(rgb[1]), std::abs(rgb[2])));
      }
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::Plasma()
{
  return std::make_unique<Animation>();
}
