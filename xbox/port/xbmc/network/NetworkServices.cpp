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
#include "Enrollment.h"
#include "messaging/helpers/DialogHelper.h"
#include "guilib/GUIKeyboardFactory.h"
#include "ftp_server.hpp"
#include "server.h"
#include "guilib/LocalizeStrings.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "utils/StringUtils.h"
#include "utils/log.h"
#include <xodk/network/network.h>
#endif

#ifdef KODI_XBOX_NGROK
#include "NgrokTunnel.h"
#include "NgrokSetup.h"
static void ConfigureTunnel(const std::shared_ptr<CSettings>& settings)
{
  kodi::web::StopTunnel();
  if (settings->GetBool("services.ngrok") && settings->GetBool("services.mcp") &&
      settings->GetBool("services.webserver"))
    kodi::web::StartTunnel(settings->GetString("services.ngrokdomain"), settings->GetString("services.ngroktoken"));
}
#endif

CNetworkServices::CNetworkServices()
{
  std::set<std::string> settingSet{};
#ifdef KODI_XODK_APPLICATION
  settingSet = {"services.tailscale", "services.tailscalepair", "services.ftp", "services.ftpusername", "services.ftppassword", "services.ftpdetails",
                "services.webserver", "services.webserverport", "services.webserverauthentication",
                "services.webserverusername", "services.webserverpassword", "services.mcp", "services.mcpaddress"};
#endif
#ifdef KODI_XBOX_NGROK
  settingSet.insert({"services.ngrokpair", "services.ngrok", "services.ngrokdomain", "services.ngroktoken"});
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
  if (id == "services.webserver" && std::static_pointer_cast<const CSettingBool>(setting)->GetValue())
    return !m_settings->GetBool("services.webserverauthentication") ||
           !m_settings->GetString("services.webserverpassword").empty();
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
  std::lock_guard lock(m_startStopMutex);
#ifdef KODI_XBOX_NGROK
  if (setting && setting->GetId().find("services.ngrok") == 0)
  {
    ConfigureTunnel(m_settings);
    return;
  }
#endif
  if (setting && setting->GetId() == "services.tailscale")
  {
    kodi::tailscale::StartMesh(m_settings->GetBool("services.tailscale") && m_settings->GetBool("services.webserver") ? m_settings->GetInt("services.webserverport") : 0);
    return;
  }
  if (setting && setting->GetId() == "services.mcp")
  {
#ifdef KODI_XBOX_NGROK
    ConfigureTunnel(m_settings);
#endif
    kodi::web::SetMcpEnabled(m_settings->GetBool("services.mcp"));
    return;
  }
  if (setting && setting->GetId().find("services.webserver") == 0)
  {
    kodi::web::Stop(true);
    if (m_networkStartup.joinable())
      StartWebServer();
    return;
  }
  kodi::ftp::Stop(true);
  if (m_settings->GetBool("services.ftp") && m_networkStartup.joinable())
    kodi::ftp::Start(m_settings->GetString("services.ftpusername"),
                     m_settings->GetString("services.ftppassword"));
#endif
}

bool CNetworkServices::OnSettingUpdate(const std::shared_ptr<CSetting>& setting,
                                       const char* oldSettingId,
                                       const TiXmlNode* oldSettingNode)
{
  return true;
}

#ifdef KODI_XODK_APPLICATION
void CNetworkServices::OnSettingAction(const std::shared_ptr<const CSetting>& setting)
{
  const auto ensureWebServer = [&] {
    using namespace KODI::MESSAGING::HELPERS;
    if (!m_settings->GetBool("services.webserver"))
    {
      if (ShowYesNoDialogText(CVariant{39646}, CVariant{39653}) != DialogResponse::CHOICE_YES)
        return false;
      if (m_settings->GetBool("services.webserverauthentication") &&
          m_settings->GetString("services.webserverpassword").empty())
      {
        std::string password;
        if (!CGUIKeyboardFactory::ShowAndGetNewPassword(password, CVariant{39654}, false) ||
            !m_settings->SetString("services.webserverpassword", password))
          return false;
      }
      if (!m_settings->SetBool("services.webserver", true) || !m_settings->Save())
      {
        ShowOKDialogText(CVariant{39646}, CVariant{39650});
        return false;
      }
    }
    return true;
  };
  if (setting && setting->GetId() == "services.tailscalepair")
  {
    if (ensureWebServer() && !m_settings->GetBool("services.tailscale") &&
        (!m_settings->SetBool("services.tailscale", true) || !m_settings->Save()))
      KODI::MESSAGING::HELPERS::ShowOKDialogText(CVariant{39656}, CVariant{39650});
    return;
  }
#ifdef KODI_XBOX_NGROK
  if (setting && setting->GetId() == "services.ngrokpair")
  {
    using namespace KODI::MESSAGING::HELPERS;
    if (!ensureWebServer()) return;
    const auto host = kodi::web::ListeningAuthority();
    const auto code = kodi::web::NewNgrokPairingCode();
    const auto message = code.empty() ? g_localizeStrings.Get(39651) :
        host.empty() ? StringUtils::Format(g_localizeStrings.Get(39655), code) :
                       StringUtils::Format(g_localizeStrings.Get(39649), code, host);
    ShowOKDialogText(CVariant{39646}, CVariant{message});
    return;
  }
#endif
  if (setting && setting->GetId() == "services.mcpaddress")
  {
    const auto authority = kodi::web::ListeningAuthority();
    if (!authority.empty())
      KODI::MESSAGING::HELPERS::ShowOKDialogText(CVariant{39642}, CVariant{"http://" + authority + "/mcp"});
    return;
  }
  if (!setting || setting->GetId() != "services.ftpdetails")
    return;
  const auto address = kodi::ftp::GetListeningAddress();
  if (address.empty())
  {
    KODI::MESSAGING::HELPERS::ShowOKDialogText(CVariant{728},
        CVariant{m_settings->GetBool("services.ftp") ? 39329 : 39328});
    return;
  }
  KODI::MESSAGING::HELPERS::ShowOKDialogText(CVariant{728},
      CVariant{StringUtils::Format(g_localizeStrings.Get(39330), address,
                                   m_settings->GetString("services.ftpusername"))});
}
#endif

#ifdef KODI_XODK_APPLICATION
void CNetworkServices::StartWebServer()
{
#ifdef KODI_XBOX_NGROK
  ConfigureTunnel(m_settings);
#endif
  kodi::tailscale::StartMesh(m_settings->GetBool("services.tailscale") && m_settings->GetBool("services.webserver") ? m_settings->GetInt("services.webserverport") : 0);
  kodi::web::SetMcpEnabled(m_settings->GetBool("services.mcp"));
  if (m_settings->GetBool("services.webserver"))
    kodi::web::Start(m_settings->GetInt("services.webserverport"),
                     m_settings->GetBool("services.webserverauthentication"),
                     m_settings->GetString("services.webserverusername"),
                     m_settings->GetString("services.webserverpassword"));
}
#endif

void CNetworkServices::Start()
{
#ifdef KODI_XODK_APPLICATION
  std::lock_guard lock(m_startStopMutex);
  // With DHCP the SDK can wait for a lease. Keep the UI available while
  // bringing up the link even on profiles with all incoming services off.
  if (!m_networkStartup.joinable())
    m_networkStartup = std::thread([] {
      const auto result = xodk_network_initialize(nullptr);
      if (result != XODK_NETWORK_INITIALIZE_SUCCESS)
        CLog::Log(LOGWARNING, "Xbox network startup: {}", xodk_network_describe_initialize_result(result));
    });
  StartWebServer();
  if (m_settings->GetBool("services.ftp"))
    kodi::ftp::Start(m_settings->GetString("services.ftpusername"),
                     m_settings->GetString("services.ftppassword"));
#endif
}

void CNetworkServices::Stop(bool bWait)
{
#ifdef KODI_XODK_APPLICATION
  std::lock_guard lock(m_startStopMutex);
#ifdef KODI_XBOX_NGROK
  kodi::web::StopTunnel();
#endif
  kodi::tailscale::StopMesh();
  kodi::web::Stop(bWait);
  kodi::ftp::Stop(bWait);
  if (bWait && m_networkStartup.joinable())
    m_networkStartup.join();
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
