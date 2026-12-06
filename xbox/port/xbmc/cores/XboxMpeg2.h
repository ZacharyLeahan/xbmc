// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <memory>
class CNXDKPlayer;
class CXboxMpeg2
{
public:
  CXboxMpeg2();
  ~CXboxMpeg2();
  bool Open(const char* path, CNXDKPlayer& player, double& fps, bool videoOnly);
  bool Run(CNXDKPlayer& player);
  bool SelectPicture();
#ifdef XODK
  bool Draw(bool upload, float x, float y, float width, float height, unsigned alpha);
  bool HasTextures() const;
  void ReleaseTextures();
#endif
  void Bind() const;
  float AspectRatio() const;
private:
  struct State;
  std::unique_ptr<State> m;
};
