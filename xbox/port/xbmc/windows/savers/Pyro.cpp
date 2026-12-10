/*
 *  Copyright (C) 2005-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2004 Chris Barnett (Forza)
 *  Adapted from the Pyro screen saver by
 *  Jamie Zawinski <jwz@jwz.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */
#include "Effect.h"
namespace
{
struct projectile
{
  int x, y; /* position */
  int dx, dy; /* velocity */
  int decay;
  int size;
  int fuse;
  bool primary;
  bool dead;
  //XColor color;
  //D3DCOLORVALUE colour;
  float colour[4];
  struct projectile* next_free;
};

static unsigned myrand()
{
  return unsigned(rand()) & 0x7fffffffu;
}
class Animation final : public XboxSavers::Effect
{
  struct projectile* get_projectile(void);
  void free_projectile(struct projectile* p);
  void launch(int xlim, int ylim, int g);
  struct projectile* shrapnel(struct projectile* parent);
  void hsv_to_rgb(
      double hue, double saturation, double value, double* red, double* green, double* blue);

  int m_iWidth;
  int m_iHeight;

  std::vector<projectile> m_projectiles;
  struct projectile* m_free_projectiles;

  int m_how_many;
  int m_frequency;
  int m_scatter;

  int m_xlim;
  int m_ylim;
  int m_real_xlim;
  int m_real_ylim;

public:
  Animation()
    : m_iWidth(Width),
      m_iHeight(Height),
      m_free_projectiles(nullptr),
      m_how_many(1000),
      m_frequency(5),
      m_scatter(20),
      m_xlim(Width * 1000),
      m_ylim(Height * 1000),
      m_real_xlim(Width),
      m_real_ylim(Height)
  {
    m_projectiles.resize(m_how_many);
    for (auto& p : m_projectiles)
      free_projectile(&p);
  }
  void Step() override
  {
    int g = 100;

    if ((myrand() % m_frequency) == 0)
    {
      m_real_xlim = m_iWidth;
      m_real_ylim = m_iHeight;
      m_xlim = m_real_xlim * 1000;
      m_ylim = m_real_ylim * 1000;
      launch(m_xlim, m_ylim, g);
    }

    for (int i = 0; i < m_how_many; i++)
    {
      struct projectile* p = &m_projectiles[i];
      int old_x, old_y, old_size;
      int size, x, y;
      if (p->dead)
        continue;
      old_x = p->x >> 10;
      old_y = p->y >> 10;
      old_size = p->size >> 10;
      size = (p->size += p->decay) >> 10;
      x = (p->x += p->dx) >> 10;
      y = (p->y += p->dy) >> 10;
      p->dy += (p->size >> 6);
      if (p->primary)
        p->fuse--;

      if ((p->primary ? (p->fuse > 0) : (p->size > 0)) && x < m_real_xlim && y < m_real_ylim &&
          x > 0 && y > 0)
      {
        Rect(x, y, size, size, RGB(p->colour[0], p->colour[1], p->colour[2]));
      }
      else
      {
        free_projectile(p);
      }

      if (p->primary && p->fuse <= 0)
      {
        int j = (myrand() % m_scatter) + (m_scatter / 2);
        while (j-- > 0)
          shrapnel(p);
      }
    }
  }
};
struct projectile* Animation::get_projectile(void)
{
  if (m_free_projectiles)
  {
    struct projectile* p = m_free_projectiles;
    m_free_projectiles = p->next_free;
    p->next_free = 0;
    p->dead = false;
    return p;
  }

  return nullptr;
}

void Animation::free_projectile(struct projectile* p)
{
  p->next_free = m_free_projectiles;
  m_free_projectiles = p;
  p->dead = true;
}

void Animation::launch(int xlim, int ylim, int g)
{
  struct projectile* p = get_projectile();
  int x, dx, xxx;
  double red, green, blue;
  if (!p)
    return;

  do
  {
    x = (myrand() % xlim);
    dx = 30000 - (myrand() % 60000);
    xxx = x + (dx * 200);
  } while (xxx <= 0 || xxx >= xlim);

  p->x = x;
  p->y = ylim;
  p->dx = dx;
  p->size = 20000;
  p->decay = 0;
  p->dy = (myrand() % 10000) - 20000;
  p->fuse = ((((myrand() % 500) + 500) * abs(p->dy / g)) / 1000);
  p->primary = true;

  hsv_to_rgb((double)(myrand() % 360) / 360.0, 1.0, 255.0, &red, &green, &blue);
  p->colour[0] = (float)red / 255.0f;
  p->colour[1] = (float)green / 255.0f;
  p->colour[2] = (float)blue / 255.0f;
  p->colour[3] = 1.0;
}

struct projectile* Animation::shrapnel(struct projectile* parent)
{
  struct projectile* p = get_projectile();
  if (!p)
    return nullptr;

  p->x = parent->x;
  p->y = parent->y;
  p->dx = (myrand() % 5000) - 2500 + parent->dx;
  p->dy = (myrand() % 5000) - 2500 + parent->dy;
  p->decay = (myrand() % 50) - 60;
  p->size = (parent->size * 2) / 3;
  p->fuse = 0;
  p->primary = false;
  p->colour[0] = parent->colour[0];
  p->colour[1] = parent->colour[1];
  p->colour[2] = parent->colour[2];
  p->colour[3] = parent->colour[3];

  return p;
}

void Animation::hsv_to_rgb(
    double hue, double saturation, double value, double* red, double* green, double* blue)
{
  double f, p, q, t;

  if (saturation == 0.0)
  {
    *red = value;
    *green = value;
    *blue = value;
  }
  else
  {
    hue *= 6.0; // 0 -> 360 * 6

    if (hue == 6.0)
      hue = 0.0;

    f = hue - (int)hue;
    p = value * (1.0 - saturation);
    q = value * (1.0 - saturation * f);
    t = value * (1.0 - saturation * (1.0 - f));

    switch ((int)hue)
    {
      case 0:
        *red = value;
        *green = t;
        *blue = p;
        break;

      case 1:
        *red = q;
        *green = value;
        *blue = p;
        break;

      case 2:
        *red = p;
        *green = value;
        *blue = t;
        break;

      case 3:
        *red = p;
        *green = q;
        *blue = value;
        break;
      case 4:
        *red = t;
        *green = p;
        *blue = value;
        break;

      case 5:
        *red = value;
        *green = p;
        *blue = q;
        break;
    }
  }
}

} // namespace

std::unique_ptr<XboxSavers::Effect> XboxSavers::Pyro()
{
  return std::make_unique<Animation>();
}
