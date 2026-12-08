// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace XboxSavers
{
class Effect
{
public:
  static constexpr int Width = 480;
  static constexpr int Height = 270;
  virtual ~Effect() = default;
  virtual void Step() = 0;
  std::vector<uint32_t> pixels = std::vector<uint32_t>(Width * Height);

protected:
  void Rect(int x, int y, int w, int h, uint32_t color)
  {
    const int left = std::clamp(x, 0, Width);
    const int right = std::clamp(x + w, left, Width);
    for (int row = std::max(0, y); row < std::min(Height, y + h); ++row)
      std::fill(pixels.begin() + row * Width + left, pixels.begin() + row * Width + right, color);
  }
  void Line(int x, int y, int endX, int endY, uint32_t color)
  {
    const int dx = std::abs(endX - x), dy = -std::abs(endY - y);
    const int sx = x < endX ? 1 : -1, sy = y < endY ? 1 : -1;
    int err = dx + dy;
    for (;;)
    {
      if (x >= 0 && x < Width && y >= 0 && y < Height)
        pixels[y * Width + x] = color;
      if (x == endX && y == endY)
        break;
      const int twice = 2 * err;
      if (twice >= dy)
      {
        err += dy;
        x += sx;
      }
      if (twice <= dx)
      {
        err += dx;
        y += sy;
      }
    }
  }
  static uint32_t RGB(float r, float g, float b)
  {
    auto channel = [](float value)
    { return static_cast<uint32_t>(255 * std::clamp(value, 0.f, 1.f)); };
    return 0xff000000 | channel(r) << 16 | channel(g) << 8 | channel(b);
  }
};
std::unique_ptr<Effect> PingPong();
std::unique_ptr<Effect> GreyNetic();
std::unique_ptr<Effect> Pyro();
std::unique_ptr<Effect> Biogenesis();
std::unique_ptr<Effect> Asteroids();
std::unique_ptr<Effect> MatrixTrails();
std::unique_ptr<Effect> Stars();
std::unique_ptr<Effect> Lorenz();
std::unique_ptr<Effect> SpiroGraphX();
std::unique_ptr<Effect> Plasma();
std::unique_ptr<Effect> AsterWave();
std::unique_ptr<Effect> CpBlobs();
} // namespace XboxSavers
