// SPDX-License-Identifier: GPL-2.0-or-later
#include "GUIWindowXboxSaver.h"

#include "GUIPassword.h"
#include "GUIUserMessages.h"
#include "ServiceBroker.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationPowerHandling.h"
#include "guilib/GUIMessage.h"
#include "guilib/GUITexture.h"
#include "guilib/WindowIDs.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"

CGUIWindowXboxSaver::CGUIWindowXboxSaver() : CGUIWindow(WINDOW_SCREENSAVER, "XboxScreensaver.xml")
{
  m_loadType = LOAD_EVERY_TIME;
}

void CGUIWindowXboxSaver::OnInitWindow()
{
  CGUIWindow::OnInitWindow();
  const auto power = CServiceBroker::GetAppComponents().GetComponent<CApplicationPowerHandling>();
  const auto id = power->ScreensaverIdInUse();
  static const struct
  {
    const char* id;
    std::unique_ptr<XboxSavers::Effect> (*create)();
  } modes[] = {
      {"screensaver.xbmc.builtin.pingpong", XboxSavers::PingPong},
      {"screensaver.xbmc.builtin.greynetic", XboxSavers::GreyNetic},
      {"screensaver.xbmc.builtin.pyro", XboxSavers::Pyro},
      {"screensaver.xbmc.builtin.biogenesis", XboxSavers::Biogenesis},
      {"screensaver.xbmc.builtin.asteroids", XboxSavers::Asteroids},
      {"screensaver.xbmc.builtin.matrixtrails", XboxSavers::MatrixTrails},
      {"screensaver.xbmc.builtin.stars", XboxSavers::Stars},
      {"screensaver.xbmc.builtin.lorenz", XboxSavers::Lorenz},
      {"screensaver.xbmc.builtin.spirographx", XboxSavers::SpiroGraphX},
      {"screensaver.xbmc.builtin.plasma", XboxSavers::Plasma},
      {"screensaver.xbmc.builtin.asterwave", XboxSavers::AsterWave},
      {"screensaver.xbmc.builtin.cpblobs", XboxSavers::CpBlobs},
  };
  for (const auto& mode : modes)
    if (id == mode.id)
    {
      m_effect = mode.create();
      m_texture = CTexture::CreateTexture();
      break;
    }
  m_lastFrame = 0;
}

bool CGUIWindowXboxSaver::OnMessage(CGUIMessage& message)
{
  if (message.GetMessage() == GUI_MSG_CHECK_LOCK)
  {
    const auto power = CServiceBroker::GetAppComponents().GetComponent<CApplicationPowerHandling>();
    if (!g_passwordManager.IsProfileLockUnlocked())
    {
      power->SetScreenSaverLockFailed();
      return false;
    }
    power->SetScreenSaverUnlocked();
    return true;
  }
  return CGUIWindow::OnMessage(message);
}

void CGUIWindowXboxSaver::OnDeinitWindow(int nextWindow)
{
  m_effect.reset();
  m_texture.reset();
  CGUIWindow::OnDeinitWindow(nextWindow);
}

void CGUIWindowXboxSaver::Process(unsigned int now, CDirtyRegionList& dirty)
{
  if (m_effect && m_texture && (!m_lastFrame || now - m_lastFrame >= 33))
  {
    m_lastFrame = now;
    std::fill(m_effect->pixels.begin(), m_effect->pixels.end(), 0xff000000);
    m_effect->Step();
    m_texture->LoadFromMemory(m_effect->Width, m_effect->Height, m_effect->Width * 4,
                              XB_FMT_A8R8G8B8, false,
                              reinterpret_cast<const uint8_t*>(m_effect->pixels.data()));
    MarkDirtyRegion();
  }
  CGUIWindow::Process(now, dirty);
}

void CGUIWindowXboxSaver::Render()
{
  CGUIWindow::Render();
  if (!m_effect || !m_texture || !m_texture->GetTextureWidth() || !m_texture->GetTextureHeight())
    return;
  const auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  CRect uv(0, 0, float(m_effect->Width) / m_texture->GetTextureWidth(),
           float(m_effect->Height) / m_texture->GetTextureHeight());
  CGUITexture::DrawQuad(CRect(0, 0, gfx.GetWidth(), gfx.GetHeight()), 0xffffffff, m_texture.get(),
                        &uv);
}
