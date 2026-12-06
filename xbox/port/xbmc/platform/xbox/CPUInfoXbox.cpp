/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "CPUInfoXbox.h"

#include <windows.h>
#ifdef XODK
#include <x86intrin.h>
#include "runtime/kernel/kernel.h"
#else
#include <xboxkrnl/xboxkrnl.h>
#endif

std::shared_ptr<CCPUInfo> CCPUInfo::GetCPUInfo()
{
  return std::make_shared<CCPUInfoXbox>();
}

CCPUInfoXbox::CCPUInfoXbox()
{

  m_cpuModel = "Intel Pentium III";
  m_cpuCount = 1;
  m_lastUsedPercentage = 0;
  m_startTick = KeTickCount;
  m_startCycles = __rdtsc();
#ifdef XODK
  m_previousTimes = xodk::console::system::GetProcessorTimes();
#endif
}

CCPUInfoXbox::~CCPUInfoXbox()
{
}

bool CCPUInfoXbox::SupportsCPUUsage() const
{
#ifdef XODK
  return true;
#else
  return false;
#endif
}

int CCPUInfoXbox::GetUsedPercentage()
{
#ifdef XODK
  std::lock_guard<std::mutex> lock(m_sampleLock);
  const auto current = xodk::console::system::GetProcessorTimes();
  if (current.elapsedMilliseconds - m_previousTimes.elapsedMilliseconds >= MINIMUM_TIME_BETWEEN_READS.count())
  {
    m_lastUsedPercentage = static_cast<int>(xodk::console::system::GetProcessorUse(m_previousTimes, current) + 0.5f);
    m_previousTimes = current;
  }
#endif
  return m_lastUsedPercentage;
}

float CCPUInfoXbox::GetCPUFrequency()
{
  std::lock_guard<std::mutex> lock(m_sampleLock);
  if (m_frequency == 0)
  {
    const uint32_t elapsed = static_cast<uint32_t>(KeTickCount) - m_startTick;
    if (elapsed >= 300)
      m_frequency = static_cast<float>((__rdtsc() - m_startCycles) / (1000.0 * elapsed));
  }
  return m_frequency;
}

bool CCPUInfoXbox::GetTemperature(CTemperature& temperature)
{
#ifdef XODK
  const auto sensors = xodk::console::system::GetTemperatures();
  if (!sensors)
    return false;
  temperature = CTemperature::CreateFromCelsius(sensors->cpu);
#else
  unsigned long temp = 0;
  NTSTATUS scpu = HalReadSMBusValue(0x98, 0x01, FALSE, &temp);
  if (scpu != STATUS_SUCCESS)
  {
    // If it fails, its probably a 1.6. Read SMC instead
    if (HalReadSMBusValue(0x20, 0x09, FALSE, &temp) != STATUS_SUCCESS)
      return false;
  }
  temperature = CTemperature::CreateFromCelsius(static_cast<double>(temp));
#endif
  return true;
}
