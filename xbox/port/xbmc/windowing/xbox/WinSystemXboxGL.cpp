/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "WinSystemXboxGL.h"

#include "ServiceBroker.h"
#include "peripherals/Peripherals.h"
#include "settings/DisplaySettings.h"
#include "windowing/GraphicContext.h"
#include "windowing/WindowSystemFactory.h"
#include "utils/log.h"
#include "platform/xbox/StartupDiagnostics.h"

#ifdef XODK
#include <xodk/graphics/video.h>
constexpr int REFRESH_60HZ = 60;
constexpr int REFRESH_50HZ = 50;
#else
#include <hal/video.h>
#include <pbgl.h>
#include <pbkit/pbkit.h>

#include <SDL.h>
#endif

void CWinSystemXboxGL::Register()
{
  KODI::WINDOWING::CWindowSystemFactory::RegisterWindowSystem(CreateWinSystem);
}

std::unique_ptr<CWinSystemBase> CWinSystemXboxGL::CreateWinSystem()
{
  return std::make_unique<CWinSystemXboxGL>();
}

bool CWinSystemXboxGL::DestroyWindowSystem()
{
  // CApplication destroys GUI resources after DestroyRenderSystem(). Their
  // texture destructors still call GL, so release the context only here.
#ifdef XODK
  if (m_glContext)
    SDL_GL_DestroyContext(m_glContext);
  if (m_window)
    SDL_DestroyWindow(m_window);
  m_glContext = nullptr;
  m_window = nullptr;
#else
  KODI::XBOX_STARTUP::Checkpoint("pbgl: shutdown");
  pbgl_shutdown();
  KODI::XBOX_STARTUP::Checkpoint("pbgl: shutdown complete");
#endif
  return true;
}

void CWinSystemXboxGL::PresentRenderImpl(bool rendered)
{
  KODI::XBOX_STARTUP::RecordPresent(rendered);
#if defined(KODI_XBOX_STARTUP_DIAGNOSTICS) && !defined(XODK)
  static bool reported = false;
  if (!reported)
  {
    GLint scissor[4] = {};
    glGetIntegerv(GL_SCISSOR_BOX, scissor);
    CLog::Log(LOGINFO, "Xbox probe: rendered={} viewport={},{},{},{} scissor={},{},{},{} buffers={}x{} glerror={}",
              rendered, m_viewPort[0], m_viewPort[1], m_viewPort[2], m_viewPort[3],
              scissor[0], scissor[1], scissor[2], scissor[3],
              pb_back_buffer_width(), pb_back_buffer_height(), glGetError());
    reported = true;
  }
#endif
  if (rendered)
#ifdef XODK
    SDL_GL_SwapWindow(m_window);
#else
    pbgl_swap_buffers();
#endif
}

bool CWinSystemXboxGL::CreateNewWindow(const std::string& name, bool fullScreen, RESOLUTION_INFO& res)
{
  if (!SetFullScreen(fullScreen, res, false))
    return false;

  return true;
}

bool CWinSystemXboxGL::SetFullScreen(bool fullScreen, RESOLUTION_INFO& res, bool blankOtherDisplays)
{
  // Xbox is always fullscreen
  m_nWidth      = res.iWidth;
  m_nHeight     = res.iHeight;

  // Kodi requests the same mode again after pbkit has taken ownership of scanout.
  // Reinitializing HAL video here replaces its framebuffer and display state.
#ifdef XODK
  if (!m_window)
  {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
      return false;
    // XODK otherwise allocates three color buffers. At 720p the third buffer
    // costs 3.5 MiB of the memory shared by the GPU, library and movie decoder.
    if (m_nHeight == 720)
      SDL_SetHint(SDL_HINT_VIDEO_DOUBLE_BUFFER, "1");
    m_window = SDL_CreateWindow("Kodi", m_nWidth, m_nHeight, SDL_WINDOW_OPENGL);
    if (!m_window)
      return false;
    m_glContext = SDL_GL_CreateContext(m_window);
    if (!m_glContext)
    {
      SDL_DestroyWindow(m_window);
      m_window = nullptr;
      return false;
    }
    SDL_GL_SetSwapInterval(1);
  }
  else if (!SDL_SetWindowSize(m_window, m_nWidth, m_nHeight))
    return false;
#else
  const VIDEO_MODE current = XVideoGetMode();
  if (current.width != m_nWidth || current.height != m_nHeight || current.bpp != 32)
  {
    if (!XVideoSetMode(m_nWidth, m_nHeight, 32, REFRESH_DEFAULT))
    {
      CLog::Log(LOGERROR, "Unable to set Xbox video mode {}x{}", m_nWidth, m_nHeight);
      return false;
    }
  }
#endif
  CRenderSystemGL::ResetRenderSystem(m_nWidth, m_nHeight);

  return true;
}

RESOLUTION_INFO CWinSystemXboxGL::GetResolutionInfo(RESOLUTION res)
{
  RESOLUTION_INFO info;
  switch (res)
  {
  case RES_HDTV_1080i:
    UpdateDesktopResolution(info, "", 1920, 1080, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    break;
  case RES_HDTV_720p:
    UpdateDesktopResolution(info, "", 1280, 720, REFRESH_60HZ, D3DPRESENTFLAG_PROGRESSIVE | D3DPRESENTFLAG_WIDESCREEN);
    break;
  case RES_HDTV_480p_4x3:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_PROGRESSIVE);
    info.iSubtitles = (int)(0.9 * 480);
    info.fPixelRatio = 4320.0f / 4739.0f;
    break;
  case RES_HDTV_480p_16x9:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_PROGRESSIVE | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 4320.0f / 4739.0f*4.0f / 3.0f;
    break;
  case RES_NTSC_4x3:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED);
    info.iSubtitles = (int)(0.9 * 480);
    info.fPixelRatio = 4320.0f / 4739.0f;
    break;
  case RES_NTSC_16x9:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 4320.0f / 4739.0f*4.0f / 3.0f;
    break;
  case RES_PAL_4x3:
    UpdateDesktopResolution(info, "", 720, 576, REFRESH_50HZ, D3DPRESENTFLAG_INTERLACED);
    info.iSubtitles = (int)(0.9 * 576);
    info.fPixelRatio = 128.0f / 117.0f;
    break;
  case RES_PAL_16x9:
    UpdateDesktopResolution(info, "", 720, 576, REFRESH_50HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 128.0f / 117.0f*4.0f / 3.0f;
    break;
  case RES_PAL60_4x3:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED);
    info.iSubtitles = (int)(0.9 * 480);
    info.fPixelRatio = 4320.0f / 4739.0f;
    break;
  case RES_PAL60_16x9:
    UpdateDesktopResolution(info, "", 720, 480, REFRESH_60HZ, D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_WIDESCREEN);
    info.fPixelRatio = 4320.0f / 4739.0f*4.0f / 3.0f;
    break;
  default:
    break;
  }
  info.iScreenWidth  = info.iWidth;
  info.iScreenHeight = info.iHeight;
  info.Overscan.right = info.iWidth;
  info.Overscan.bottom = info.iHeight;

  return info;
}

void CWinSystemXboxGL::UpdateResolutions()
{
  // erase previous stored modes
  CDisplaySettings::GetInstance().ClearCustomResolutions();

#ifdef XODK
  const bool widescreen = (xodk_video_get_encoder_settings() & XODK_VIDEO_ENCODER_WIDESCREEN) != 0;
  xodk_video_mode xmode{}, desktop{};
  xodk_video_mode_list_position cursor{};
  while (xodk_video_next_mode(&cursor, 32, XODK_VIDEO_DEFAULT_REFRESH_HZ, &xmode))
#else
  const bool widescreen = (XVideoGetEncoderSettings() & VIDEO_WIDESCREEN) != 0;
  VIDEO_MODE xmode = {};
  VIDEO_MODE desktop = {};
  void *p = NULL;
  while(XVideoListModes(&xmode, 0, 0, &p))
#endif
  {
    // ignore 640 wide modes
    if (xmode.width < 720)
      continue;

    RESOLUTION_INFO info;
    if (xmode.width == 1920 && xmode.height == 1080)
      info = GetResolutionInfo(RES_HDTV_1080i);
    else if (xmode.width == 1280 && xmode.height == 720)
      info = GetResolutionInfo(RES_HDTV_720p);
    else if (xmode.width == 720 && xmode.height == 480)
      info = GetResolutionInfo(widescreen ? RES_HDTV_480p_16x9 : RES_HDTV_480p_4x3);
    else if (xmode.width == 720 && xmode.height == 576)
      info = GetResolutionInfo(widescreen ? RES_PAL_16x9 : RES_PAL_4x3);
    else
      continue;

    CDisplaySettings::GetInstance().AddResolutionInfo(info);
#ifdef KODI_XBOX_PREFER_720P
    if (xmode.width == 1280 && xmode.height == 720)
      desktop = xmode;
    if (desktop.height == 720)
      continue;
#endif
    // With no preferred HD mode, retain the SD desktop.
    // Prefer 480-line output, then PAL SD, rather than the last enumerated mode.
    if (desktop.width == 0 ||
        (xmode.height <= 576 && desktop.height > 576) ||
        (xmode.height == 480 && desktop.height == 576))
      desktop = xmode;
  }

  if (desktop.width == 0)
  {
    CLog::Log(LOGERROR, "No supported Xbox video modes available");
    return;
  }

  // Keep the default independent of the enumeration's final output parameter.
  RESOLUTION_INFO& info = CDisplaySettings::GetInstance().GetResolutionInfo(RES_DESKTOP);
#ifdef XODK
  const auto refresh = desktop.refresh_hz;
#else
  const auto refresh = desktop.refresh;
#endif
  const bool wideOutput = desktop.height >= 720 || widescreen;
  UpdateDesktopResolution(info, "RES_DESKTOP", desktop.width, desktop.height, refresh,
                          wideOutput ? D3DPRESENTFLAG_WIDESCREEN : 0);
  // A 720x480 framebuffer is displayed across a 4:3 or 16:9 television.
  // Give Kodi the output pixel shape before applying any user calibration.
  const float displayAspect = wideOutput ? 16.0f / 9.0f : 4.0f / 3.0f;
  info.fPixelRatio = displayAspect * desktop.height / desktop.width;
  CLog::Log(LOGDEBUG, "Xbox desktop {}x{} at {} Hz, {} output, pixel aspect {}", desktop.width,
            desktop.height, refresh, wideOutput ? "16:9" : "4:3", info.fPixelRatio);

  CDisplaySettings::GetInstance().ApplyCalibrations();
}

bool CWinSystemXboxGL::MessagePump()
{
  SDL_Event event;
  while (SDL_PollEvent(&event))
  {
    CServiceBroker::GetPeripherals().UpdateJoystick(event);
  }
  return true;
}
