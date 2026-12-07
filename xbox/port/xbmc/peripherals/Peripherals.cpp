/*
 *  Copyright (C) 2005-2024 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "Peripherals.h"
#include "utils/TimeUtils.h"

#include "input/keyboard/Key.h"
#include "input/keyboard/KeyIDs.h"

using namespace PERIPHERALS;

CPeripherals::CPeripherals()
{
  m_joystick.SetEnabled(true);
}

CPeripherals::~CPeripherals()
{
  Clear();
}

void CPeripherals::Initialise()
{
  Clear();
}

void CPeripherals::Clear()
{
}

bool CPeripherals::GetNextKeypress(float frameTime, CKey& key)
{
  m_joystick.Update();

  int joyId;
  std::string joyName;

  uint32_t buttonCode = 0;
  if (m_joystick.GetButton(joyName, joyId))
  {
    buttonCode = m_joystick.TranslateButton();
  }
  std::list<std::pair<std::string, int> > usedAxes;
  if (m_joystick.GetAxes(usedAxes))
  {
    buttonCode = m_joystick.TranslateButton();
  }
  int position = 0;
  if (m_joystick.GetHat(joyName, joyId, position))
  {
    buttonCode = m_joystick.TranslateButton();
  }

  const auto trigger = (buttonCode == KEY_BUTTON_LEFT_ANALOG_TRIGGER ||
                        buttonCode == KEY_BUTTON_RIGHT_ANALOG_TRIGGER) ? buttonCode : 0;
  if (trigger != m_triggerCode)
  {
    m_triggerStart = CTimeUtils::GetFrameTime();
    m_triggerCode = trigger;
  }

  if (buttonCode)
  {
    if (buttonCode == KEY_BUTTON_LEFT_ANALOG_TRIGGER || buttonCode == KEY_BUTTON_RIGHT_ANALOG_TRIGGER)
    {
      const auto pressure = m_joystick.GetTriggerPressure();
      key = CKey(buttonCode, buttonCode == KEY_BUTTON_LEFT_ANALOG_TRIGGER ? pressure : 0,
                 buttonCode == KEY_BUTTON_RIGHT_ANALOG_TRIGGER ? pressure : 0);
    }
    else
      key = CKey(buttonCode, static_cast<unsigned int>(0));
    return true;
  }
  return false;
}
