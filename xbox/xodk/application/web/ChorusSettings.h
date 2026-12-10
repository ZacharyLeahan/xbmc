// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "settings/windows/GUIWindowSettingsCategory.h"

#include <chrono>

class CChorusSettings : public CGUIWindowSettingsCategory
{
public:
  void FrameMove() override;

private:
  std::chrono::steady_clock::time_point m_nextCheck{};
  std::string m_authority;
  std::string m_pairImage;
  unsigned m_pairSerial{};
};
