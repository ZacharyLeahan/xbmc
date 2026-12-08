/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2005 Joakim Eriksson <je@plane9.com>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */
#include "asteroids/Asteroids.h"

#include "Effect.h"
#include "asteroids/main.h"
namespace
{
class Animation final : public CMyAddon
{
  CAsteroids game{this};

public:
  Animation() { game.RestoreDevice(); }
  void Step() override
  {
    game.Update(1.f / 30);
    game.Draw();
  }
};
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::Asteroids()
{
  return std::make_unique<Animation>();
}
