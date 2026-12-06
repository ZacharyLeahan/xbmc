/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "NetworkServices.h"

#include "ServiceBroker.h"
#include "network/Network.h"
#include "settings/AdvancedSettings.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "settings/lib/Setting.h"
#include "settings/lib/SettingsManager.h"

#include <utility>

#ifdef KODI_XODK_APPLICATION
#include "ftp_server.hpp"
#endif

CNetworkServices::CNetworkServices()
{
  std::set<std::string> settingSet{};
#ifdef KODI_XODK_APPLICATION
  settingSet = {"services.ftp", "services.ftpusername", "services.ftppassword"};
#endif
  m_settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  m_settings->GetSettingsManager()->RegisterCallback(this, settingSet);
}

CNetworkServices::~CNetworkServices()
{
  m_settings->GetSettingsManager()->UnregisterCallback(this);
  Stop(true);
}

bool CNetworkServices::OnSettingChanging(const std::shared_ptr<const CSetting>& setting)
{
#ifdef KODI_XODK_APPLICATION
  if (!setting)
    return true;
  const auto& id = setting->GetId();
  if ((id == "services.ftpusername" || id == "services.ftppassword") &&
      m_settings->GetBool("services.ftp"))
    return !std::static_pointer_cast<const CSettingString>(setting)->GetValue().empty();

  if (id == "services.ftp" &&
      std::static_pointer_cast<const CSettingBool>(setting)->GetValue())
    return !m_settings->GetString("services.ftpusername").empty() &&
           !m_settings->GetString("services.ftppassword").empty();
#endif
  return true;
}

void CNetworkServices::OnSettingChanged(const std::shared_ptr<const CSetting>& setting)
{
#ifdef KODI_XODK_APPLICATION
  Stop(true);
  Start();
#endif
}

bool CNetworkServices::OnSettingUpdate(const std::shared_ptr<CSetting>& setting,
                                       const char* oldSettingId,
                                       const TiXmlNode* oldSettingNode)
{
  return true;
}

void CNetworkServices::Start()
{
#ifdef KODI_XODK_APPLICATION
  if (m_settings->GetBool("services.ftp"))
    kodi::ftp::Start(m_settings->GetString("services.ftpusername"),
                     m_settings->GetString("services.ftppassword"));
#endif
}

void CNetworkServices::Stop(bool bWait)
{
#ifdef KODI_XODK_APPLICATION
  kodi::ftp::Stop(bWait);
#endif
}

bool CNetworkServices::StartServer(enum ESERVERS server, bool start)
{
  return false;
}

bool CNetworkServices::ValidatePort(int port)
{
  if (port <= 0 || port > 65535)
    return false;

#ifdef TARGET_LINUX
  if (!CUtil::CanBindPrivileged() && (port < 1024))
    return false;
#endif

  return true;
}
