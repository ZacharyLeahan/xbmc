// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <deque>
#include <string>
struct AVCodecContext;
struct AVFormatContext;
struct AVIOContext;
struct AVPacket;
struct AVFrame;
struct SwsContext;
#if defined(XODK) && !defined(KODI_XODK_APPLICATION)
#define KODI_XODK_PLAYER_PROBE
class CXodkPlayer;
using CXboxPlaybackHost = CXodkPlayer;
#else
class CNXDKPlayer;
using CXboxPlaybackHost = CNXDKPlayer;
#endif

#if defined(XODK) && !defined(KODI_XODK_PLAYER_PROBE)
#include "XboxPlanarVideo.h"
#endif
class CXboxMP4
{
public:
#ifndef KODI_XODK_PLAYER_PROBE
  void GetStreamInfo(struct VideoStreamInfo& video, struct AudioStreamInfo& audio) const;
#endif
  ~CXboxMP4();
  bool Open(const std::string& path, CXboxPlaybackHost& player, double& fps, bool videoOnly);
  float PixelAspectRatio() const { return m_pixelAspect; }
#if defined(XODK) && !defined(KODI_XODK_PLAYER_PROBE)
  bool HasPlanarTextures() const { return m_planar.Allocated(); }
  void ReleasePlanarTextures() { m_planar.Release(); }
  bool DrawPlanar(float x, float y, float width, float height, unsigned alpha);
#endif
  bool UsesYuy2() const { return m_surface != nullptr; }
  void UploadYuy2();
  void BindYuy2() const;
  bool Run(CXboxPlaybackHost& player);
private:
#if defined(XODK) && !defined(KODI_XODK_PLAYER_PROBE)
  CXboxPlanarVideo m_planar;
  int64_t m_firstFrameAfterSeek{-1};
#endif
  int Decode(CXboxPlaybackHost& player, bool video, const AVPacket* packet, double minimumPts);
  bool Present(CXboxPlaybackHost& player, double seconds);
  void ClearPictures();
  AVFormatContext* m_format{};
  AVIOContext* m_io{};
  AVCodecContext* m_video{};
  AVCodecContext* m_audio{};
  AVPacket* m_packet{};
  AVFrame* m_frame{};
  SwsContext* m_scale{};
  unsigned char* m_surface{};
  int m_previousSwapInterval{-1};
  unsigned m_pitch{}, m_width{}, m_height{};
  AVFrame* m_pending{};
  unsigned m_busyHandoffs{}, m_latePictures{}, m_overflowPictures{};
  unsigned m_pictureLimit{12};
  double m_frameRate{};
  float m_pixelAspect{1.0f};
  int64_t m_nextVideoTimestamp{};
  int m_videoIndex{-1}, m_audioIndex{-1};
  std::deque<AVFrame*> m_pictures;
};
