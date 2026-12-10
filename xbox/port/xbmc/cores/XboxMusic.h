// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <memory>
#include <string>
class CNXDKPlayer;
class CXboxMusic
{
public:
  CXboxMusic();
  ~CXboxMusic();
  bool Open(const std::string& path, CNXDKPlayer& player);
  bool Run(CNXDKPlayer& player);
  static std::array<float, 2> Levels();

private:
  struct Decoder;
  std::unique_ptr<Decoder> m_decoder;
};
