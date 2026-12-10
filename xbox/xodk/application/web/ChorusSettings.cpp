// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChorusSettings.h"
#include "Enrollment.h"
#include "settings/windows/GUIControlSettings.h"

#include "filesystem/File.h"
#include "guilib/WindowIDs.h"
#include "qrcodegen/qrcodegen.h"
#include "server.h"
#include "settings/lib/SettingSection.h"
#include "utils/Variant.h"

#include <algorithm>
#include <memory>
#include <vector>

#include <spng.h>

namespace
{
std::string WriteCode(const std::string& url, const std::string& name)
{
  uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(10)], work[sizeof(qr)];
  if (!qrcodegen_encodeText(url.c_str(), work, qr, qrcodegen_Ecc_MEDIUM, 1, 10, qrcodegen_Mask_AUTO,
                            true))
    return {};

  constexpr int quietZone = 4, scale = 4;
  const int side = (qrcodegen_getSize(qr) + 2 * quietZone) * scale;
  std::vector<uint8_t> pixels(side * side);
  for (int y = 0; y < side; ++y)
    for (int x = 0; x < side; ++x)
      pixels[y * side + x] =
          qrcodegen_getModule(qr, x / scale - quietZone, y / scale - quietZone) ? 0 : 255;

  const std::string path = "special://temp/chorus-" + name + ".png";
  XFILE::CFile file;
  std::unique_ptr<spng_ctx, decltype(&spng_ctx_free)> png(spng_ctx_new(SPNG_CTX_ENCODER),
                                                          spng_ctx_free);
  spng_ihdr header{};
  header.width = header.height = side;
  header.bit_depth = 8;
  header.color_type = SPNG_COLOR_TYPE_GRAYSCALE;
  if (!png || !file.OpenForWrite(path, true))
    return {};
  auto write = [](spng_ctx*, void* output, void* data, size_t len)
  {
    return static_cast<XFILE::CFile*>(output)->Write(data, len) == static_cast<ssize_t>(len)
               ? 0
               : SPNG_IO_ERROR;
  };
  if (spng_set_png_stream(png.get(), write, &file) || spng_set_ihdr(png.get(), &header) ||
      spng_encode_image(png.get(), pixels.data(), pixels.size(), SPNG_FMT_PNG,
                        SPNG_ENCODE_FINALIZE))
    return {};
  return path;
}
} // namespace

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
  auto pairing = tailscale ? kodi::tailscale::PairingStatus() : kodi::tailscale::Pairing{};
  auto toggle=remote?GetSettingControl("services.tailscale"):nullptr;
  bool mesh=toggle && toggle->GetID()==GetFocusedControlID();
  auto status=mesh?kodi::tailscale::MeshStatus():pairing.status;
  SetProperty("TailscaleStatus", status);
  auto url = mesh ? (status.rfind("http://",0)==0 ? status : std::string{}) : tailscale ? pairing.url : authority.empty() ? std::string{} :
      "http://" + authority + (remote ? "/ngrok" : "/#movies");
  if (url == m_authority)
    return;
  auto name = authority;
  std::replace(name.begin(), name.end(), ':', '-');
  if (mesh || tailscale)
    name = "tailscale-" + std::to_string(++m_pairSerial);
  auto image = url.empty() ? std::string{} : WriteCode(url, name + (remote ? "-remote" : ""));
  if (!m_pairImage.empty())
    XFILE::CFile::Delete(m_pairImage);
  m_pairImage = mesh || tailscale ? image : "";
  SetProperty("ChorusQR", image);
  SetProperty("RemoteSetupQR", remote);
  m_authority = image.empty() ? std::string{} : url;
}
