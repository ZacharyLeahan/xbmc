/*
 *  Copyright (C) 2004-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2005 Dylan Thurston (Dinomight)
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
  struct Box
  {
    int x{}, y{}, w{}, h{};
    uint32_t color{};
  };
  std::array<Box, 80> boxes{};
  size_t next{};
  void Step() override
  {
    boxes[next] = {rand() % Width, rand() % Height, 1 + rand() % 80, 1 + rand() % 80,
                   RGB((rand() % 256) / 255.f, (rand() % 256) / 255.f, (rand() % 256) / 255.f)};
    next = (next + 1) % boxes.size();
    for (size_t i = 0; i < boxes.size(); ++i)
    {
      const auto& box = boxes[(next + i) % boxes.size()];
      Rect(box.x, box.y, box.w, box.h, box.color);
    }
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::GreyNetic()
{
  return std::make_unique<Animation>();
}
