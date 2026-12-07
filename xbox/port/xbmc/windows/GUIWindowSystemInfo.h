/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "guilib/GUIWindow.h"

#include <chrono>
#include <string>
#include <vector>

class CGUIWindowSystemInfo : public CGUIWindow
{
public:
  CGUIWindowSystemInfo(void);
  ~CGUIWindowSystemInfo(void) override;
  bool OnMessage(CGUIMessage& message) override;
  void FrameMove() override;
private:
  int  m_section;
  void ResetLabels();
  void SetControlLabel(int id, const char *format, int label, int info);
  void LoadPrivacyPolicy();
  std::vector<std::string> m_diskUsage;
  std::string m_gamesSpace;
  std::string m_region, m_language, m_standard, m_audio, m_link;
  std::chrono::steady_clock::time_point m_nextLinkRead{};
  std::string m_serial, m_production, m_factory, m_modchip, m_hdmiBoard, m_hdmiFirmware;
  std::string m_encoder, m_cpu, m_board, m_fan, m_sampleTime;
  std::chrono::steady_clock::time_point m_nextCoolingRead{};
  bool m_privacyPolicyLoaded{false};
};

