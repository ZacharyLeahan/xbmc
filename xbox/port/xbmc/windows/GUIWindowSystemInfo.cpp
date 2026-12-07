/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUIWindowSystemInfo.h"

#include "GUIInfoManager.h"
#include "LangInfo.h"
#include "XBDateTime.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include <algorithm>
#include <windows.h>
#ifdef XODK
#include <xodk/console/system.hpp>
#include <xodk/console/settings.hpp>
#include <xodk/graphics/video.h>
#endif
#include "ServiceBroker.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIMessage.h"
#include "guilib/LocalizeStrings.h"
#include "guilib/WindowIDs.h"
#include "guilib/guiinfo/GUIInfoLabels.h"
#include "storage/MediaManager.h"
#include "platform/xbox/storage/XboxStorageProvider.h"
#include "utils/CPUInfo.h"
#include "utils/XBMCTinyXML.h"
#include "utils/StringUtils.h"
#include "utils/SystemInfo.h"

constexpr int CONTROL_TEXT_START = 2;
constexpr int CONTROL_TEXT_END = 13; // 12 lines

#define CONTROL_TB_POLICY   30
#define CONTROL_BT_STORAGE  94
#define CONTROL_BT_DEFAULT  95
#define CONTROL_BT_NETWORK  96
#define CONTROL_BT_VIDEO    97
#define CONTROL_BT_HARDWARE 98
#define CONTROL_BT_PVR      99
#define CONTROL_BT_POLICY   100

constexpr int CONTROL_BT_DONATE = 101;
constexpr int CONTROL_GROUP_DONATE = 102;
constexpr int CONTROL_MULTI_IMAGE_DONATE = 103;

constexpr int CONTROL_GROUP_SYSTEM_BAR = 104;

constexpr int CONTROL_START = CONTROL_BT_STORAGE;
constexpr int CONTROL_END = CONTROL_BT_DONATE;

namespace
{
std::string DetectEncoder()
{
  // Read-only detection used by XBMC4Xbox Redux (XKUtils.h).
  ULONG value{};
  for (const auto& chip : {std::pair<unsigned char, const char*>{0x8a, "Conexant"},
                           {0xd4, "Focus"}, {0xe0, "Xcalibur"}})
    if (NT_SUCCESS(HalReadSMBusValue(chip.first, 0, FALSE, &value)))
      return chip.second;
  return g_localizeStrings.Get(39401);
}

void ReadConsoleIdentity(std::string& serial, std::string& production, std::string& factory)
{
  char digits[13]{};
  ULONG type{}, length{};
  if (!NT_SUCCESS(ExQueryNonVolatileSetting(XC_FACTORY_SERIAL_NUMBER, &type, digits,
                                            sizeof(digits), &length)) ||
      length != 12 || !std::all_of(digits, digits + 12, [](char c) { return c >= '0' && c <= '9'; }))
    return;
  serial.assign(digits, 12);
  const int week = (digits[8] - '0') * 10 + digits[9] - '0';
  if (week < 1 || week > 53 || digits[7] < '1' || digits[7] > '5')
    return;
  production = StringUtils::Format(g_localizeStrings.Get(39427), 2000 + digits[7] - '0', week);
  const auto code = serial.substr(10);
  const char* country = code == "02" ? "Mexico" : code == "03" ? "Hungary" :
                        code == "05" ? "China" : code == "06" ? "Taiwan" : nullptr;
  const auto location = country ? StringUtils::Format("{} ({})", country, code) : code;
  factory = StringUtils::Format(g_localizeStrings.Get(39428), location, digits[0]);
}

std::string ReadHdmiFirmware()
{
  // MakeMHz XboxHDMI/HD+ board protocol. Each version component must answer.
  ULONG version[3]{};
  for (unsigned i = 0; i < 3; ++i)
    if (!NT_SUCCESS(HalReadSMBusValue(0x88, 0x57 + i, FALSE, &version[i])) || version[i] > 255)
      return {};
  if (version[0] == 255 || (version[0] == 0 && (version[1] || version[2])))
    return {};
  // The legacy utility maps all zeros to 1.0.0. This protocol is shared
  // across boards, so an all-zero reply cannot establish the installed version.
  if (version[0] == 0)
    return g_localizeStrings.Get(39430);
  return StringUtils::Format("{}.{}.{}", version[0], version[1], version[2]);
}

#ifdef XODK
std::string OutputMode()
{
  const auto mode = xodk_video_get_mode();
  const auto id = xodk_video_get_av_mode();
  if (!id || !mode.width || !mode.height || !mode.refresh_hz)
    return g_localizeStrings.Get(39401);
  // Scan type comes from the selected AV mode, not the enabled EEPROM flags.
  const bool progressive = mode.height == 720 || xodk_video_get_av_pack() == XODK_VIDEO_AV_PACK_VGA ||
                           id == 0x88070701 || id == 0x88080801;
  return StringUtils::Format("{}x{}{} @ {} Hz", mode.width, mode.height,
                             progressive ? "p" : "i", mode.refresh_hz);
}
#endif
}

CGUIWindowSystemInfo::CGUIWindowSystemInfo(void) :
    CGUIWindow(WINDOW_SYSTEM_INFORMATION, "SettingsSystemInfo.xml")
{
  m_section = CONTROL_BT_DEFAULT;
  m_loadType = KEEP_IN_MEMORY;
}

CGUIWindowSystemInfo::~CGUIWindowSystemInfo(void) = default;

bool CGUIWindowSystemInfo::OnMessage(CGUIMessage& message)
{
  switch (message.GetMessage())
  {
    case GUI_MSG_WINDOW_INIT:
    {
      CGUIWindow::OnMessage(message);
      m_encoder = DetectEncoder();
      m_serial = m_production = m_factory = g_localizeStrings.Get(39401);
      ReadConsoleIdentity(m_serial, m_production, m_factory);
      m_hdmiFirmware = ReadHdmiFirmware();
      m_modchip.clear();
      m_hdmiBoard.clear();
      CXBMCTinyXML profile;
      if (profile.LoadFile("special://profile/console-hardware.xml"))
      {
        const auto* root = profile.RootElement();
        if (root && root->ValueStr() == "hardware")
        {
          if (const auto* name = root->Attribute("modchip"))
            m_modchip = name;
          if (const auto* name = root->Attribute("hdmi"))
            m_hdmiBoard = name;
        }
      }
#ifdef XODK
      using namespace xodk::console::settings;
      m_region = DescribeGameRegion(GetGameRegion());
      m_language = DescribeLanguage(GetLanguage());
      m_standard = DescribeTvStandard(GetTvStandard());
#endif
      m_audio = g_localizeStrings.Get(39401);
      DWORD audio{}, type{}, length{};
      if (NT_SUCCESS(ExQueryNonVolatileSetting(XC_AUDIO, &type, &audio, sizeof(audio), &length)) &&
          length == sizeof(audio))
      {
        const char* modes[] = {"Stereo", "Mono", "Surround"};
        if ((audio & 3) < 3)
          m_audio = modes[audio & 3];
        if (audio & 0x10000)
          m_audio += " + Dolby Digital";
        if (audio & 0x20000)
          m_audio += " + DTS";
      }
      m_nextLinkRead = {};
      m_nextCoolingRead = {};
      m_gamesSpace = CXboxStorageProvider::GamesSpace();
      SET_CONTROL_LABEL(52, CSysInfo::GetAppName() + " " + CSysInfo::GetVersion());
      SET_CONTROL_LABEL(53, CSysInfo::GetBuildDate());
      CONTROL_ENABLE_ON_CONDITION(CONTROL_BT_PVR, false);
      return true;
    }
    break;

    case GUI_MSG_WINDOW_DEINIT:
    {
      CGUIWindow::OnMessage(message);
      m_diskUsage.clear();
      m_privacyPolicyLoaded = false;
      return true;
    }
    break;

    case GUI_MSG_FOCUSED:
    {
      CGUIWindow::OnMessage(message);
      int focusedControl = GetFocusedControlID();
      if (m_section != focusedControl && focusedControl >= CONTROL_START && focusedControl <= CONTROL_END)
      {
        ResetLabels();
        m_section = focusedControl;
      }
      if (m_section >= CONTROL_BT_STORAGE && m_section <= CONTROL_BT_PVR)
      {
        SET_CONTROL_HIDDEN(CONTROL_TB_POLICY);
        SET_CONTROL_HIDDEN(CONTROL_GROUP_DONATE);
        SET_CONTROL_VISIBLE(CONTROL_GROUP_SYSTEM_BAR);
      }
      else if (m_section == CONTROL_BT_POLICY)
      {
        LoadPrivacyPolicy();
        SET_CONTROL_VISIBLE(CONTROL_TB_POLICY);
        SET_CONTROL_HIDDEN(CONTROL_GROUP_DONATE);
        SET_CONTROL_VISIBLE(CONTROL_GROUP_SYSTEM_BAR);
      }
      else if (m_section == CONTROL_BT_DONATE)
      {
        SET_CONTROL_HIDDEN(CONTROL_TB_POLICY);
        SET_CONTROL_VISIBLE(CONTROL_GROUP_DONATE);
        SET_CONTROL_HIDDEN(CONTROL_GROUP_SYSTEM_BAR);
      }
      return true;
    }
    break;
  }
  return CGUIWindow::OnMessage(message);
}

void CGUIWindowSystemInfo::FrameMove()
{
  int i = CONTROL_TEXT_START;
  if (m_section == CONTROL_BT_DEFAULT)
  {
    SET_CONTROL_LABEL(40, g_localizeStrings.Get(20154));
    SetControlLabel(i++, "{}: {}", 158, SYSTEM_FREE_MEMORY);
    SetControlLabel(i++, "{}: {}", 150, NETWORK_IP_ADDRESS);
    SetControlLabel(i++, "{} {}", 13287, SYSTEM_SCREEN_RESOLUTION);
    SetControlLabel(i++, "{} {}", 13283, SYSTEM_OS_VERSION_INFO);
    SetControlLabel(i++, "{}: {}", 12390, SYSTEM_UPTIME);
    SetControlLabel(i++, "{}: {}", 12394, SYSTEM_TOTALUPTIME);
    SET_CONTROL_LABEL(i++, m_gamesSpace);
#ifdef XODK
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39431), m_region));
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39432), m_language));
#endif
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39433), m_audio));
  }

  else if (m_section == CONTROL_BT_STORAGE)
  {
    SET_CONTROL_LABEL(40, g_localizeStrings.Get(20155));
    if (m_diskUsage.empty())
      m_diskUsage = CServiceBroker::GetMediaManager().GetDiskUsage();

    for (size_t d = 0; d < m_diskUsage.size() && d <= CONTROL_TEXT_END - CONTROL_TEXT_START; ++d)
    {
      SET_CONTROL_LABEL(i++, m_diskUsage[d]);
    }
  }

  else if (m_section == CONTROL_BT_NETWORK)
  {
    SET_CONTROL_LABEL(40,g_localizeStrings.Get(20158));
    SET_CONTROL_LABEL(i++, CServiceBroker::GetGUI()->GetInfoManager().GetLabel(
                               NETWORK_LINK_STATE, INFO::DEFAULT_CONTEXT));
    const auto now = std::chrono::steady_clock::now();
    if (now >= m_nextLinkRead)
    {
      m_nextLinkRead = now + std::chrono::seconds(2);
      const DWORD state = PhyGetLinkState(TRUE);
      m_link = g_localizeStrings.Get(39401);
      if (state & XNET_ETHERNET_LINK_ACTIVE)
      {
        if (state & XNET_ETHERNET_LINK_100MBPS)
          m_link = "100 Mb/s";
        else if (state & XNET_ETHERNET_LINK_10MBPS)
          m_link = "10 Mb/s";
        if (state & XNET_ETHERNET_LINK_FULL_DUPLEX)
          m_link += " · " + g_localizeStrings.Get(39435);
        else if (state & XNET_ETHERNET_LINK_HALF_DUPLEX)
          m_link += " · " + g_localizeStrings.Get(39436);
      }
    }
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39434), m_link));
    SetControlLabel(i++, "{}: {}", 149, NETWORK_MAC_ADDRESS);
    SetControlLabel(i++, "{}: {}", 150, NETWORK_IP_ADDRESS);
    SetControlLabel(i++, "{}: {}", 13159, NETWORK_SUBNET_MASK);
    SetControlLabel(i++, "{}: {}", 13160, NETWORK_GATEWAY_ADDRESS);
    SetControlLabel(i++, "{}: {}", 13161, NETWORK_DNS1_ADDRESS);
    SetControlLabel(i++, "{}: {}", 20307, NETWORK_DNS2_ADDRESS);
    SetControlLabel(i++, "{} {}", 13295, SYSTEM_INTERNET_STATE);
  }

  else if (m_section == CONTROL_BT_VIDEO)
  {
    SET_CONTROL_LABEL(40,g_localizeStrings.Get(20159));
    const auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}x{}", g_localizeStrings.Get(39413),
                                               gfx.GetWidth(), gfx.GetHeight()));
#ifdef XODK
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39414), OutputMode()));
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39415),
        xodk_video_describe_av_pack(xodk_video_get_av_pack())));
#else
    SetControlLabel(i++, "{} {}", 13287, SYSTEM_SCREEN_RESOLUTION);
#endif
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39416), m_encoder));

#ifdef XODK
    SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39437), m_standard));
#endif
    if (!m_hdmiBoard.empty())
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39421), m_hdmiBoard));
    if (!m_hdmiFirmware.empty() || !m_hdmiBoard.empty())
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39422),
                         m_hdmiFirmware.empty() ? g_localizeStrings.Get(39401) : m_hdmiFirmware));

    auto renderingSystem = CServiceBroker::GetRenderSystem();
    if (renderingSystem)
    {
      static std::string vendor = renderingSystem->GetRenderVendor();
      if (!vendor.empty())
        SET_CONTROL_LABEL(i++, StringUtils::Format("{} {}", g_localizeStrings.Get(22007), vendor));

#if defined(HAS_DX)
      int renderVersionLabel = 22024;
#else
      int renderVersionLabel = 22009;
#endif
      static std::string version = renderingSystem->GetRenderVersionString();
      if (!version.empty())
        SET_CONTROL_LABEL(
            i++, StringUtils::Format("{} {}", g_localizeStrings.Get(renderVersionLabel), version));
    }

    auto windowSystem = CServiceBroker::GetWinSystem();
    if (windowSystem)
    {
      static std::string platform = windowSystem->GetName();
      if (platform != "platform default")
        SET_CONTROL_LABEL(i++,
                          StringUtils::Format("{} {}", g_localizeStrings.Get(39153), platform));
    }


  }

  else if (m_section == CONTROL_BT_HARDWARE)
  {
    SET_CONTROL_LABEL(40,g_localizeStrings.Get(20160));

    auto cpuInfo = CServiceBroker::GetCPUInfo();
    if (cpuInfo)
    {
      static std::string model = cpuInfo->GetCPUModel();
      if (!model.empty())
        SET_CONTROL_LABEL(i++, "CPU: " + model);

      const char* family = m_encoder == "Focus" ? "1.4 family" :
                           m_encoder == "Xcalibur" ? "1.6 family" :
                           m_encoder == "Conexant" ? "1.0-1.3 family" : nullptr;
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39423),
                                                family ? family : g_localizeStrings.Get(39401)));
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39424), m_serial));
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39425), m_production));
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39426), m_factory));
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: 0x{:02X} / 0x{:02X}", g_localizeStrings.Get(39438),
                                                XboxHardwareInfo.GpuRevision, XboxHardwareInfo.McpRevision));
      if (!m_modchip.empty())
        SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39429), m_modchip));

      const auto now = std::chrono::steady_clock::now();
      if (now >= m_nextCoolingRead)
      {
        m_sampleTime = CDateTime::GetCurrentDateTime().GetAsLocalizedTime(TIME_FORMAT_HH_MM_SS);
        m_nextCoolingRead = now + std::chrono::seconds(2);
        m_board = m_fan = g_localizeStrings.Get(39401);
#ifdef XODK
        m_cpu = m_board;
        if (const auto sensors = xodk::console::system::GetTemperatures())
        {
          m_cpu = g_langInfo.GetTemperatureAsString(CTemperature::CreateFromCelsius(sensors->cpu));
          m_board = g_langInfo.GetTemperatureAsString(CTemperature::CreateFromCelsius(sensors->board));
        }
#endif
        ULONG duty{};
        if (NT_SUCCESS(HalReadSMBusValue(0x20, 0x10, FALSE, &duty)) && duty <= 50)
          m_fan = StringUtils::Format("{}%", duty * 2);
      }
#ifdef XODK
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39417), m_cpu));
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39418), m_board));
#else
      SetControlLabel(i++, "{} {}", 22011, SYSTEM_CPU_TEMPERATURE);
#endif
      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39419), m_fan));

      SET_CONTROL_LABEL(i++, StringUtils::Format("{}: {}", g_localizeStrings.Get(39420), m_sampleTime));

      // we can check if the cpufrequency is not 0 (default if not implemented)
      // but we have to call through CGUIInfoManager -> CSystemGUIInfo -> CSysInfo
      // to limit the frequency of updates
      static float cpuFreq = cpuInfo->GetCPUFrequency();
      if (cpuFreq > 0)
        SetControlLabel(i++, "{} {}", 13284, SYSTEM_CPUFREQUENCY);
    }
  }

  else if (m_section == CONTROL_BT_PVR)
  {
    SET_CONTROL_LABEL(40, g_localizeStrings.Get(19166));
    int i = CONTROL_TEXT_START;

    SetControlLabel(i++, "{}: {}", 19120, PVR_BACKEND_NUMBER);
    i++;  // empty line
    SetControlLabel(i++, "{}: {}", 19012, PVR_BACKEND_NAME);
    SetControlLabel(i++, "{}: {}", 19114, PVR_BACKEND_VERSION);
    SetControlLabel(i++, "{}: {}", 19115, PVR_BACKEND_HOST);
    SetControlLabel(i++, "{}: {}", 19116, PVR_BACKEND_DISKSPACE);
    SetControlLabel(i++, "{}: {}", 19334, PVR_BACKEND_PROVIDERS);
    SetControlLabel(i++, "{}: {}", 19042, PVR_BACKEND_CHANNEL_GROUPS);
    SetControlLabel(i++, "{}: {}", 19019, PVR_BACKEND_CHANNELS);
    SetControlLabel(i++, "{}: {}", 19163, PVR_BACKEND_RECORDINGS);
    SetControlLabel(i++, "{}: {}", 19168,
                    PVR_BACKEND_DELETED_RECORDINGS); // Deleted and recoverable recordings
    SetControlLabel(i++, "{}: {}", 19025, PVR_BACKEND_TIMERS);
  }

  else if (m_section == CONTROL_BT_POLICY)
  {
    SET_CONTROL_LABEL(40, g_localizeStrings.Get(12389));
  }
  CGUIWindow::FrameMove();
}

void CGUIWindowSystemInfo::ResetLabels()
{
  for (int i = CONTROL_TEXT_START; i <= CONTROL_TEXT_END; ++i)
  {
    SET_CONTROL_LABEL(i, "");
  }

  // Reset the multiimage to the beginning
  CGUIMessage msg{GUI_MSG_RESET_MULTI_IMAGE, GetID(), CONTROL_MULTI_IMAGE_DONATE};
  OnMessage(msg);
}

void CGUIWindowSystemInfo::SetControlLabel(int id, const char *format, int label, int info)
{
  std::string tmpStr = StringUtils::Format(
      format, g_localizeStrings.Get(label),
      CServiceBroker::GetGUI()->GetInfoManager().GetLabel(info, INFO::DEFAULT_CONTEXT));
  SET_CONTROL_LABEL(id, tmpStr);
}

void CGUIWindowSystemInfo::LoadPrivacyPolicy()
{
  if (!m_privacyPolicyLoaded)
  {
    m_privacyPolicyLoaded = true;
    SET_CONTROL_LABEL(CONTROL_TB_POLICY, CServiceBroker::GetGUI()->GetInfoManager().GetLabel(
                                             SYSTEM_PRIVACY_POLICY, INFO::DEFAULT_CONTEXT));
  }
}
