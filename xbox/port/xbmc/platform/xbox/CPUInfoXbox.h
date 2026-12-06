/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include "utils/CPUInfo.h"
#include "utils/Temperature.h"
#include <cstdint>
#include <mutex>
#ifdef XODK
#include <xodk/console/system.hpp>
#endif

class CCPUInfoXbox : public CCPUInfo
{
public:
  CCPUInfoXbox();
  ~CCPUInfoXbox();

  int GetUsedPercentage() override;
  float GetCPUFrequency() override;
  bool GetTemperature(CTemperature& temperature) override;

  bool SupportsCPUUsage() const override;

private:
  std::mutex m_sampleLock;
  uint64_t m_startCycles{};
  uint32_t m_startTick{};
  float m_frequency{};
#ifdef XODK
  xodk::console::system::ProcessorTimes m_previousTimes{};
#endif
};
