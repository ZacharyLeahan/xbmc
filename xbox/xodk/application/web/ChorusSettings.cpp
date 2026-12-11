// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChorusSettings.h"
#include "Enrollment.h"
#include "settings/windows/GUIControlSettings.h"

#include "filesystem/File.h"
#include "guilib/WindowIDs.h"
#include "QRCode.h"
#include "server.h"
#include "settings/lib/SettingSection.h"
#include "utils/Variant.h"

#include <algorithm>
#include <memory>


void CChorusSettings::FrameMove()
{
  CGUIWindowSettingsCategory::FrameMove();
  const bool valid = m_iCategory >= 0 && static_cast<size_t>(m_iCategory) < m_categories.size();
  const bool remote = valid && m_categories[m_iCategory]->GetId() == "remoteaccess";
  if (GetID() != WINDOW_SETTINGS_SERVICE || m_iCategory < 0 ||
      static_cast<size_t>(m_iCategory) >= m_categories.size() ||
      (!remote && m_categories[m_iCategory]->GetId() != "control"))
  {
    if (!m_authority.empty())
    {
      SetProperty("ChorusQR", "");
      m_authority.clear();
    }
    SetProperty("TailscaleStatus", "");
    if (!m_pairImage.empty())
    {
      XFILE::CFile::Delete(m_pairImage);
      m_pairImage.clear();
    }
    m_nextCheck = {};
    return;
  }
  auto now = std::chrono::steady_clock::now();
  if (now < m_nextCheck)
    return;
  m_nextCheck = now + std::chrono::milliseconds(350);
  auto authority = kodi::web::ListeningAuthority();
  auto button = remote ? GetSettingControl("services.tailscalepair") : nullptr;
  const bool tailscale = button && button->GetID() == GetFocusedControlID();
  auto toggle = remote ? GetSettingControl("services.tailscale") : nullptr;
  const bool mesh = toggle && toggle->GetID() == GetFocusedControlID();
  auto setup = (tailscale || mesh) ? kodi::tailscale::MeshStatus() : kodi::tailscale::Pairing{};
  SetProperty("TailscaleStatus", setup.status);
  auto url = (tailscale || mesh) ? setup.url : authority.empty() ? std::string{} :
      "http://" + authority + (remote ? "/ngrok" : "/#movies");
  if (url == m_authority)
    return;
  auto name = authority;
  std::replace(name.begin(), name.end(), ':', '-');
  if (mesh || tailscale)
    name = "tailscale-" + std::to_string(++m_pairSerial);
  auto image = url.empty() ? std::string{} : KODI::Xbox::WriteQRCode(url, "special://temp/chorus-" + name + (remote ? "-remote.png" : ".png"));
  if (!m_pairImage.empty())
    XFILE::CFile::Delete(m_pairImage);
  m_pairImage = mesh || tailscale ? image : "";
  SetProperty("ChorusQR", image);
  SetProperty("RemoteSetupQR", remote);
  m_authority = image.empty() ? std::string{} : url;
}
