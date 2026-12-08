/*
 *  Copyright (C) 2016-2021 Team Kodi (https://kodi.tv)
 *  Copyright (C) 2004 Team XBMC
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSE.md for more information.
 */
#include "Effect.h"
#include "life/types.h"

#include <cassert>
#include <cstring>
namespace
{
struct Cell
{
  CRGBA color; // The cell color.
  short lifetime;
  char nextstate, state;
};

#define DEAD 0
#define ALIVE 1
#define COLOR_TIME 0
#define COLOR_COLONY 1
#define COLOR_NEIGHBORS 2

struct Grid
{
  int minSize;
  int maxSize;
  int width;
  int height;
  int spacing;
  int resetTime;
  int cellSizeX;
  int cellSizeY;
  int colorType;
  int ruleset;
  int frameCounter;
  int maxColor;
  int presetChance;
  int allowedColoring;
  int cellLineLimit;
  CRGBA palette[800];
  Cell* cells;
  std::vector<Cell> fullGrid;
};

class Animation final : public XboxSavers::Effect
{
  static const int PALETTE_SIZE;
  static const int MAX_COLOR;

  Grid m_grid;
  int m_width;
  int m_height;
  float m_ratio;

  CRGBA randColor();
  void SetDefaults();
  void SeedGrid();
  void presetPalette();
  void CreateGrid();
  void reducePalette();
  void DrawGrid();
  void UpdateStates();
  void StepLifetime();
  void StepNeighbors();
  void StepColony();
  void AdvanceCells();
  CRGBA HSVtoRGB(float h, float s, float v);
  void DrawRectangle(int x, int y, int w, int h, const CRGBA& dwColour);

public:
  Animation() : m_grid{}, m_width(Width), m_height(Height), m_ratio(float(Width) / Height)
  {
    SetDefaults();
    CreateGrid();
    SeedGrid();
  }
  void Step() override
  {
    if (m_grid.frameCounter++ >= m_grid.resetTime)
      CreateGrid();
    AdvanceCells();
    DrawGrid();
  }
};
const int Animation::PALETTE_SIZE = sizeof(Grid::palette) / sizeof(CRGBA);
CRGBA COLOR_TIMES[] = {CRGBA(30, 30, 200, 255),  CRGBA(120, 10, 255, 255), CRGBA(50, 100, 250, 255),
                       CRGBA(0, 250, 200, 255),  CRGBA(60, 250, 40, 255),  CRGBA(244, 200, 40, 255),
                       CRGBA(250, 100, 30, 255), CRGBA(255, 10, 20, 255)};

const int Animation::MAX_COLOR = sizeof(COLOR_TIMES) / sizeof(CRGBA);

float frand()
{
  return ((float)rand() / (float)RAND_MAX);
}

////////////////////////////////////////////////////////////////////////////
// Kodi has loaded us into memory, we should set our core values
// here and load any settings we may have from our config file
//
CRGBA Animation::randColor()
{
  float h = (float)(rand() % 360), s = 0.3f + 0.7f * frand(), v = 0.67f + 0.25f * frand();
  if (m_grid.colorType == COLOR_NEIGHBORS || m_grid.colorType == COLOR_TIME)
  {
    s = 0.9f + 0.1f * frand();
    //v = 0.5f + 0.3f*frand();
  }
  return HSVtoRGB(h, s, v);
}

void Animation::SetDefaults()
{
  m_grid.minSize = 30;
  m_grid.maxSize = 90;
  m_grid.spacing = 1;
  m_grid.resetTime = 2000;
  m_grid.presetChance = 30;
  m_grid.allowedColoring = 7;
  m_grid.cellLineLimit = 3;
}

void Animation::SeedGrid()
{
  memset(m_grid.cells, 0, m_grid.width * m_grid.height * sizeof(Cell));
  for (int i = 0; i < m_grid.width * m_grid.height; i++)
  {
    m_grid.cells[i].lifetime = 0;
    if (rand() % 4 == 0)
    {
      m_grid.cells[i].state = ALIVE;
      m_grid.cells[i].nextstate = m_grid.cells[i].state;
      if (m_grid.colorType == COLOR_TIME)
        m_grid.cells[i].color = m_grid.palette[m_grid.cells[i].lifetime];
      else
      {
        m_grid.cells[i].color = randColor();
      }
    }
  }
}

void Animation::presetPalette()
{
  m_grid.palette[11] = CRGBA(0x22, 0x22, 0x22, 0xFF);

  m_grid.palette[2] = CRGBA(0x66, 0x00, 0xFF, 0xFF);
  m_grid.palette[24] = CRGBA(0xFF, 0x33, 0xFF, 0xFF);

  m_grid.palette[12] = CRGBA(0xFF, 0x00, 0xAA, 0xFF);

  m_grid.palette[36] = CRGBA(0x00, 0x88, 0x00, 0xFF);
  m_grid.palette[5] = CRGBA(0x00, 0xDD, 0xDD, 0xFF);

  m_grid.palette[10] = CRGBA(0x00, 0x00, 0xAA, 0xFF);
  m_grid.palette[13] = CRGBA(0xCC, 0x99, 0x00, 0xFF);
}

void Animation::CreateGrid()
{
  int i, cellmin, cellmax;

  cellmin =
      (int)sqrt((float)(m_width * m_height / (int)(m_grid.maxSize * m_grid.maxSize * m_ratio)));
  cellmax =
      (int)sqrt((float)(m_width * m_height / (int)(m_grid.minSize * m_grid.minSize * m_ratio)));
  m_grid.cellSizeX = rand() % (cellmax - cellmin + 1) + cellmin;
  m_grid.cellSizeY = m_grid.cellSizeX > 5 ? (int)(m_ratio * m_grid.cellSizeX) : m_grid.cellSizeX;
  m_grid.width = m_width / m_grid.cellSizeX;
  m_grid.height = m_height / m_grid.cellSizeY;

  if (m_grid.cellSizeX <= m_grid.cellLineLimit)
    m_grid.spacing = 0;
  else
    m_grid.spacing = 1;

  m_grid.fullGrid.clear();
  m_grid.fullGrid.resize(m_grid.width * (m_grid.height + 2) + 2);
  m_grid.cells = &m_grid.fullGrid[m_grid.width + 1];
  m_grid.frameCounter = 0;
  do
  {
    m_grid.colorType = rand() % 3;
  } while (!(m_grid.allowedColoring & (1 << m_grid.colorType)) && m_grid.allowedColoring != 0);
  m_grid.ruleset = 0;

  for (i = 0; i < PALETTE_SIZE; i++)
    m_grid.palette[i] = randColor();

  m_grid.maxColor = MAX_COLOR;
  if (m_grid.colorType == COLOR_TIME && (rand() % 100 < m_grid.presetChance))
    for (i = 0; i < MAX_COLOR; i++)
      m_grid.palette[i] = COLOR_TIMES[i];
  else
    m_grid.maxColor += (rand() % 2) * (rand() % 60); //make it shimmer sometimes
  if (m_grid.colorType == COLOR_TIME && rand() % 3)
  {
    for (i = m_grid.maxColor - 1; i < PALETTE_SIZE; i++)
      m_grid.palette[i] =
          CRGBA::Lerp(m_grid.palette[m_grid.maxColor - 1], m_grid.palette[PALETTE_SIZE - 1],
                      (float)(i - m_grid.maxColor + 1) / (float)(PALETTE_SIZE - m_grid.maxColor));
    m_grid.maxColor = PALETTE_SIZE;
  }
  if (m_grid.colorType == COLOR_NEIGHBORS)
  {
    if (rand() % 100 < m_grid.presetChance)
      presetPalette();
    reducePalette();
  }
  SeedGrid();
}

int* rotateBits(int* bits)
{
  int temp;
  temp = bits[0];
  bits[0] = bits[2];
  bits[2] = bits[7];
  bits[7] = bits[5];
  bits[5] = temp;
  temp = bits[1];
  bits[1] = bits[4];
  bits[4] = bits[6];
  bits[6] = bits[3];
  bits[3] = temp;
  return bits;
}
int* flipBits(int* bits)
{
  int temp;
  temp = bits[0];
  bits[0] = bits[2];
  bits[2] = temp;
  temp = bits[3];
  bits[3] = bits[4];
  bits[4] = temp;
  temp = bits[5];
  bits[5] = bits[7];
  bits[7] = temp;
  return bits;
}
int packBits(int* bits)
{
  int packed = 0;
  for (int j = 0; j < 8; j++)
    packed |= bits[j] << j;
  return packed;
}
void unpackBits(int num, int* bits)
{
  for (int i = 0; i < 8; i++)
    bits[i] = (num & (1 << i)) >> i;
}
// This simplifies the neighbor palette based off of symmetry
void Animation::reducePalette()
{
  int i = 0, bits[8], inf, temp;
  for (i = 0; i < 256; i++)
  {
    inf = i;
    unpackBits(i, bits);
    for (int k = 0; k < 2; k++)
    {
      for (int j = 0; j < 4; j++)
        if ((temp = packBits(rotateBits(bits))) < inf)
          inf = temp;
      flipBits(bits);
    }
    m_grid.palette[i] = m_grid.palette[inf];
  }
}

void Animation::DrawGrid()
{

  for (int i = 0; i < m_grid.width * m_grid.height; i++)
    if (m_grid.cells[i].state != DEAD)
      DrawRectangle((i % m_grid.width) * m_grid.cellSizeX, (i / m_grid.width) * m_grid.cellSizeY,
                    m_grid.cellSizeX - m_grid.spacing, m_grid.cellSizeY - m_grid.spacing,
                    m_grid.cells[i].color);
}

void Animation::UpdateStates()
{
  for (int i = 0; i < m_grid.width * m_grid.height; i++)
    m_grid.cells[i].state = m_grid.cells[i].nextstate;
}

void Animation::StepLifetime()
{
  int i;
  for (i = 0; i < m_grid.width * m_grid.height; i++)
  {
    int count = 0;
    if (m_grid.cells[i - m_grid.width - 1].state)
      count++;
    if (m_grid.cells[i - m_grid.width].state)
      count++;
    if (m_grid.cells[i - m_grid.width + 1].state)
      count++;
    if (m_grid.cells[i - 1].state)
      count++;
    if (m_grid.cells[i + 1].state)
      count++;
    if (m_grid.cells[i + m_grid.width - 1].state)
      count++;
    if (m_grid.cells[i + m_grid.width].state)
      count++;
    if (m_grid.cells[i + m_grid.width + 1].state)
      count++;

    if (m_grid.cells[i].state == DEAD)
    {
      m_grid.cells[i].lifetime = 0;
      if (count == 3 || (m_grid.ruleset && count == 6))
      {
        m_grid.cells[i].nextstate = ALIVE;
        m_grid.cells[i].color = m_grid.palette[0];
      }
    }
    else
    {
      if (count == 2 || count == 3)
      {
        m_grid.cells[i].lifetime++;
        if (m_grid.cells[i].lifetime >= m_grid.maxColor)
          m_grid.cells[i].lifetime = m_grid.maxColor - 1;
        m_grid.cells[i].color = m_grid.palette[m_grid.cells[i].lifetime];
      }
      else
        m_grid.cells[i].nextstate = DEAD;
    }
  }
  UpdateStates();
}

void Animation::StepNeighbors()
{
  UpdateStates();
  int i;
  for (i = 0; i < m_grid.width * m_grid.height; i++)
  {
    int count = 0;
    int neighbors = 0;
    if (m_grid.cells[i - m_grid.width - 1].state)
    {
      count++;
      neighbors |= 1;
    }
    if (m_grid.cells[i - m_grid.width].state)
    {
      count++;
      neighbors |= 2;
    }
    if (m_grid.cells[i - m_grid.width + 1].state)
    {
      count++;
      neighbors |= 4;
    }
    if (m_grid.cells[i - 1].state)
    {
      count++;
      neighbors |= 8;
    }
    if (m_grid.cells[i + 1].state)
    {
      count++;
      neighbors |= 16;
    }
    if (m_grid.cells[i + m_grid.width - 1].state)
    {
      count++;
      neighbors |= 32;
    }
    if (m_grid.cells[i + m_grid.width].state)
    {
      count++;
      neighbors |= 64;
    }
    if (m_grid.cells[i + m_grid.width + 1].state)
    {
      count++;
      neighbors |= 128;
    }

    if (m_grid.cells[i].state == DEAD)
    {
      if (count == 3 || (m_grid.ruleset && (neighbors == 0x7E || neighbors == 0xDB)))
      {
        m_grid.cells[i].nextstate = ALIVE;
        m_grid.cells[i].color = m_grid.palette[neighbors];
      }
    }
    else
    {
      if (count != 2 && count != 3)
        m_grid.cells[i].nextstate = DEAD;
      m_grid.cells[i].color = m_grid.palette[neighbors];
    }
  }
}

void Animation::StepColony()
{
  CRGBA foundColors[8];
  int i;
  for (i = 0; i < m_grid.width * m_grid.height; i++)
  {
    int count = 0;
    if (m_grid.cells[i - m_grid.width - 1].state)
      foundColors[count++] = m_grid.cells[i - m_grid.width - 1].color;
    if (m_grid.cells[i - m_grid.width].state)
      foundColors[count++] = m_grid.cells[i - m_grid.width].color;
    if (m_grid.cells[i - m_grid.width + 1].state)
      foundColors[count++] = m_grid.cells[i - m_grid.width + 1].color;
    if (m_grid.cells[i - 1].state)
      foundColors[count++] = m_grid.cells[i - 1].color;
    if (m_grid.cells[i + 1].state)
      foundColors[count++] = m_grid.cells[i + 1].color;
    if (m_grid.cells[i + m_grid.width - 1].state)
      foundColors[count++] = m_grid.cells[i + m_grid.width - 1].color;
    if (m_grid.cells[i + m_grid.width].state)
      foundColors[count++] = m_grid.cells[i + m_grid.width].color;
    if (m_grid.cells[i + m_grid.width + 1].state)
      foundColors[count++] = m_grid.cells[i + m_grid.width + 1].color;

    if (m_grid.cells[i].state == DEAD)
    {
      if (count == 3 || (m_grid.ruleset && count == 6))
      {
        if (foundColors[0] == foundColors[2])
          m_grid.cells[i].color = foundColors[0];
        else
          m_grid.cells[i].color = foundColors[1];
        m_grid.cells[i].nextstate = ALIVE;
      }
    }
    else if (count != 2 && count != 3)
      m_grid.cells[i].nextstate = DEAD;
  }
  UpdateStates();
}

void Animation::AdvanceCells()
{
  switch (m_grid.colorType)
  {
    case COLOR_COLONY:
      StepColony();
      break;
    case COLOR_TIME:
      StepLifetime();
      break;
    case COLOR_NEIGHBORS:
      StepNeighbors();
      break;
  }
}

CRGBA Animation::HSVtoRGB(float h, float s, float v)
{
  int i;
  float f;
  int r, g, b, p, q, t, m;

  if (s == 0)
  { // achromatic (grey)
    r = g = b = (int)(255 * v);
    return CRGBA(r, g, b, 255);
  }

  h /= 60; // sector 0 to 5
  i = (int)(h);
  f = h - i; // frational part of h
  m = (int)(255 * v);
  p = (int)(m * (1 - s));
  q = (int)(m * (1 - s * f));
  t = (int)(m * (1 - s * (1 - f)));

  switch (i)
  {
    case 0:
      return CRGBA(m, t, p, 255);
    case 1:
      return CRGBA(q, m, p, 255);
    case 2:
      return CRGBA(p, m, t, 255);
    case 3:
      return CRGBA(p, q, m, 255);
    case 4:
      return CRGBA(t, p, m, 255);
    default:
      break; // case 5:
  }
  return CRGBA(m, p, q, 255);
}

void Animation::DrawRectangle(int x, int y, int w, int h, const CRGBA& c)
{
  Rect(x, y, w, h, RGB(c.r, c.g, c.b));
}
} // namespace
std::unique_ptr<XboxSavers::Effect> XboxSavers::Biogenesis()
{
  return std::make_unique<Animation>();
}
