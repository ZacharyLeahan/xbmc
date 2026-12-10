// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "../Effect.h"
#include "types.h"
struct LineColor
{
  float r, g, b, a;
  LineColor(float r, float g, float b, float a) : r(r), g(g), b(b), a(a) {}
};
class CMyAddon : public XboxSavers::Effect
{
public:
  int Width() const { return Effect::Width; }
  int Height() const { return Effect::Height; }
  void DrawLine(const CVector2& p, const CVector2& q, const LineColor& c, const LineColor&)
  {
    Line(p.x, p.y, q.x, q.y, RGB(c.r, c.g, c.b));
  }
};
