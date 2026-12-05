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
  void Bind() const;
  float AspectRatio() const;
private:
  struct State;
  std::unique_ptr<State> m;
};
