/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "XboxMpeg2.h"
#include "XboxMusic.h"
#include "XboxYuy2.h"
#define PL_MPEG_IMPLEMENTATION
#include "NXDKPlayer.h"
#ifdef KODI_XBOX_FFMPEG
#include "XboxMP4.h"
#endif

#include "FileItem.h"
#include "URL.h"
#include "application/ApplicationComponents.h"
#include "application/ApplicationVolumeHandling.h"
#include "ServiceBroker.h"
#include "cores/DataCacheCore.h"
#include "filesystem/SpecialProtocol.h"
#include "utils/GLUtils.h"
#ifdef XODK
#include "utils/MemUtils.h"
#endif
#include "utils/StringUtils.h"
#include "utils/log.h"
#include "video/Bookmark.h"
#include "windowing/WinSystem.h"
#include "windowing/GraphicContext.h"
#include "XboxAudio.h"
#include <algorithm>
#include <cmath>

CNXDKPlayer::CNXDKPlayer(IPlayerCallback& callback) : IPlayer(callback), CThread("NXDKPlayer") {}
CNXDKPlayer::~CNXDKPlayer() { CloseFile(); }

bool CNXDKPlayer::OpenFile(const CFileItem& file, const CPlayerOptions& options)
{
  CloseFile(true);
#ifdef XODK
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  CLog::Log(LOGDEBUG, "Xbox movie open: {} KiB available", memory.availPhys / 1024);
#endif
  auto path = CSpecialProtocol::TranslatePath(file.GetDynPath());
  std::string mediaName = path;
#ifdef XODK
  const CURL url(path);
  if (url.IsProtocol("http"))
  {
    mediaName = url.GetFileName();
    if (!StringUtils::EndsWithNoCase(mediaName, ".avi") &&
        !StringUtils::EndsWithNoCase(mediaName, ".mp4") &&
        !StringUtils::EndsWithNoCase(mediaName, ".mpg") &&
        !StringUtils::EndsWithNoCase(mediaName, ".mpeg") &&
        !StringUtils::EndsWithNoCase(mediaName, ".mp3"))
    {
      CLog::Log(LOGERROR, "Xbox HTTP playback requires AVI, MP4, MPEG program stream or MP3");
      return false;
    }
  }
  else
#endif
  {
    StringUtils::Replace(path, '/', '\\');
    if (path.size() < 3 || path[1] != ':' || path[2] != '\\')
    {
      CLog::Log(LOGERROR, "NXDKPlayer: unsupported movie source");
      return false;
    }
  }
  double fps = 0;
  m_failed = false;
  bool opened;
  if (StringUtils::EndsWithNoCase(mediaName, ".mp3"))
  {
    m_music = std::make_shared<CXboxMusic>();
    opened = !options.videoOnly && m_music->Open(path, *this);
  }
  else
#ifdef KODI_XBOX_FFMPEG
  if (StringUtils::EndsWithNoCase(mediaName, ".mp4") || StringUtils::EndsWithNoCase(mediaName, ".avi"))
  {
    m_mp4 = std::make_shared<CXboxMP4>();
    opened = m_mp4->Open(path, *this, fps, options.videoOnly);
  }
  else
#endif
  {
    m_mpeg2 = std::make_shared<CXboxMpeg2>();
    opened = m_mpeg2->Open(path.c_str(), *this, fps, options.videoOnly);
    if (!opened)
    {
      m_mpeg2.reset();
      opened = OpenMpeg(path, fps);
    }
  }
  if (!opened)
  {
    CloseFile(true);
    return false;
  }
  m_imageWidth = m_width;
  m_imageHeight = m_height;
  m_pixelAspect = m_decoder ? static_cast<float>(plm_get_pixel_aspect_ratio(m_decoder)) : 1.0f;
#ifdef KODI_XBOX_FFMPEG
  if (m_mp4) m_pixelAspect = m_mp4->PixelAspectRatio();
#endif
#ifndef XODK
  if (m_mp4)
  {
    const auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
    if (gfx.GetWidth() > 0 && gfx.GetHeight() > 0)
    {
      const double scale = std::min({1.0, double(gfx.GetWidth()) / m_width,
                                      double(gfx.GetHeight()) / m_height});
      m_imageWidth = std::max(1, int(m_width * scale));
      m_imageHeight = std::max(1, int(m_height * scale));
    }
  }
#endif
  m_textureWidth = m_textureHeight = 1;
#ifdef XODK
  // Exact-size GL textures use XODK's linear layout for NPOT movie frames.
  m_textureWidth = m_imageWidth;
  m_textureHeight = m_imageHeight;
#else
  while (m_textureWidth < m_imageWidth) m_textureWidth *= 2;
  while (m_textureHeight < m_imageHeight) m_textureHeight *= 2;
#endif
  if (m_mpeg2
#ifdef KODI_XBOX_FFMPEG
#ifdef XODK
      || m_mp4
#else
      || (m_mp4 && m_mp4->UsesYuy2())
#endif
#endif
  ) m_textureWidth = m_textureHeight = 1;
  else
    m_pixels.assign(m_imageWidth * m_imageHeight * 4, 255);
  m_audioSamples = m_decodedFrames = 0;
  m_presentedFrames = 0;
  m_paused = false;
  const auto volume = CServiceBroker::GetAppComponents().GetComponent<CApplicationVolumeHandling>();
  m_volume = volume->GetVolumeRatio();
  m_muted = volume->IsMuted();
  m_seek = -1;
  m_start = std::clamp(options.starttime, 0.0, std::max(0.0, m_duration - 0.1));
  if (options.startpercent > 0 && m_duration > 0.1)
    m_start = std::clamp(options.startpercent / 100.0 * m_duration, 0.0, m_duration - 0.1);

  if (m_rate > 0 && !options.videoOnly)
  {
#ifdef XODK
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
#else
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
#endif
    {
      CLog::Log(LOGERROR, "NXDKPlayer: audio initialization failed: {}", SDL_GetError());
      CloseFile(true);
      return false;
    }
    m_audioInitialized = true;
    SDL_AudioSpec desired{};
    desired.freq = m_rate;
#ifdef XODK
    desired.format = SDL_AUDIO_F32;
    desired.channels = 2;
    m_audioDevice = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &desired, nullptr, nullptr);
#else
    desired.format = AUDIO_F32SYS;
    desired.channels = 2;
    desired.samples = 1024;
    // SDL converts to the Xbox AC97 driver's 48 kHz signed-16 stereo format.
    m_audioDevice = SDL_OpenAudioDevice(nullptr, 0, &desired, nullptr, 0);
#endif
    if (!m_audioDevice)
    {
      CLog::Log(LOGERROR, "NXDKPlayer: audio device failed: {}", SDL_GetError());
      CloseFile(true);
      return false;
    }
  }
  if (m_decoder)
  {
    if (m_audioDevice)
    {
      plm_set_audio_decode_callback(m_decoder, AudioFrame, this);
      plm_set_audio_lead_time(m_decoder, 0.20);
    }
    else
      plm_set_audio_enabled(m_decoder, FALSE);
    plm_set_video_decode_callback(m_decoder, VideoFrame, this);
    plm_set_loop(m_decoder, FALSE);
  }
  {
    std::lock_guard<std::mutex> lock(m_streamLock);
    m_videoInfo.valid = HasVideo();
    m_videoInfo.width = m_width;
    m_videoInfo.height = m_height;
    m_videoInfo.videoAspectRatio = GetRenderAspectRatio();
    m_audioInfo.valid = HasAudio();
    m_audioInfo.channels = HasAudio() ? 2 : 0;
    m_audioInfo.samplerate = m_rate;
    // All three decoders feed interleaved 32-bit float samples to SDL.
    m_audioInfo.bitspersample = HasAudio() ? 32 : 0;
#ifdef KODI_XBOX_FFMPEG
    if (m_mp4)
      m_mp4->GetStreamInfo(m_videoInfo, m_audioInfo);
    else
#endif
    {
      if (HasVideo()) m_videoInfo.codecName = m_mpeg2 ? "mpeg2video" : "mpeg1video";
      if (HasAudio())
        m_audioInfo.codecName = m_music ? "mp3" : "mp2";
    }
  }
  auto& cache = CDataCacheCore::GetInstance();
  cache.SetVideoDecoderName(m_mpeg2 ? "XODK (MPEG-2)" : m_decoder ? "pl_mpeg (MPEG-1)" : "FFmpeg", false);
  cache.SetVideoDimensions(m_width, m_height);
  cache.SetVideoFps(fps);
  cache.SetVideoDAR(GetRenderAspectRatio());
  cache.SetVideoPixelFormat("yuv420p");
  cache.SetAudioDecoderName(HasAudio() ? m_audioInfo.codecName + " / SDL AC97" : "");
  cache.SetAudioBitsPerSample(m_audioInfo.bitspersample);
  cache.SetAudioSampleRate(m_rate);
  cache.SetAudioChannels(!HasAudio() ? "" : m_audioInfo.channels == 1 ? "mono" : "stereo");
  cache.SetSpeed(1, 1);
  cache.SetGuiRender(true);
  cache.SetVideoRender(false);
  cache.SetPlayTimes(0, m_start * 1000, 0, m_duration * 1000);
  CLog::Log(LOGINFO, "NXDKPlayer: open {} ({}x{}, {} fps, {} Hz, {} seconds)",
            path, m_width, m_height, fps, m_rate, m_duration);
  CLog::Log(LOGDEBUG, "NXDKPlayer: starting decoder worker");
  if (HasVideo()) OpenSubtitles(path);
  if (GetSubtitleCount() > 0)
    m_callback.RequestVideoSettings(file);
  m_playing = true;
  m_callback.OnPlayBackStarted(file);
  m_callback.OnAVStarted(file);
  try
  {
    Create();
    m_playedItem = std::make_unique<CFileItem>(file);
  }
  catch (const std::exception& error)
  {
    CLog::Log(LOGERROR, "NXDKPlayer: cannot start decoder: {}", error.what());
    CloseFile(true);
    return false;
  }
  return true;
}

bool CNXDKPlayer::OpenMpeg(const std::string& path, double& fps)
{
  // Reject other containers before passing them to a decoder that deliberately
  // offers little error reporting. This backend accepts MPEG-1 program streams.
  if (!m_file.Open(path)) return false;
  const auto size = m_file.GetLength();
  unsigned char header[5]{};
  const bool mpeg1 = m_file.Read(header, sizeof(header)) == sizeof(header) &&
      header[0] == 0 && header[1] == 0 && header[2] == 1 && header[3] == 0xba &&
      (header[4] & 0xf0) == 0x20;
  if (!mpeg1 || size <= 0 || size > INT32_MAX || m_file.Seek(0) != 0)
  {
    m_file.Close();
    CLog::Log(LOGERROR, "NXDKPlayer: unsupported container or file size: {}", path);
    return false;
  }
  m_bytesRead = m_fileSeeks = 0;
  m_failed = false;
  auto* input = plm_buffer_create_with_callbacks(ReadInput, SeekInput, TellInput, size, this);
  m_decoder = plm_create_with_buffer(input, TRUE);
  if (!m_decoder || !plm_has_headers(m_decoder) || plm_get_num_video_streams(m_decoder) != 1)
  {
    CLog::Log(LOGERROR, "NXDKPlayer: expected an MPEG-1 program stream: {}", path);
    CloseFile(true);
    return false;
  }
  m_width = plm_get_width(m_decoder);
  m_height = plm_get_height(m_decoder);
  fps = plm_get_framerate(m_decoder);
  if (m_width <= 0 || m_width > 720 || m_height <= 0 || m_height > 576 || fps <= 0 || fps > 60)
  {
    CLog::Log(LOGERROR, "NXDKPlayer: unsupported dimensions/rate {}x{} {} fps", m_width, m_height, fps);
    CloseFile(true);
    return false;
  }
  m_duration = plm_get_duration(m_decoder);
  // Duration probing seeks to EOF. Start decoding from a clean demux/codec state.
  plm_rewind(m_decoder);
  CLog::Log(LOGINFO, "NXDKPlayer: file {} bytes, duration probe read {} bytes / {} seeks",
            size, m_bytesRead, m_fileSeeks);
  if (!std::isfinite(m_duration) || m_duration <= 0)
  {
    CLog::Log(LOGERROR, "NXDKPlayer: missing/invalid duration");
    CloseFile(true);
    return false;
  }
  m_rate = plm_get_num_audio_streams(m_decoder) ? plm_get_samplerate(m_decoder) : 0;
  return true;
}

bool CNXDKPlayer::CloseFile(bool reopen)
{
  const bool wasPlaying = m_playing.exchange(false);
  StopThread();
  CloseSubtitles(m_playedItem.get());
  {
    std::lock_guard<std::mutex> lock(m_streamLock);
    m_videoInfo = {};
    m_audioInfo = {};
  }
  if (m_playedItem)
  {
    CBookmark bookmark;
    bookmark.timeInSeconds = CDataCacheCore::GetInstance().GetPlayTime() / 1000.0;
    bookmark.totalTimeInSeconds = m_duration;
    bookmark.player = m_name;
    auto item = std::move(m_playedItem);
    if (!m_music && bookmark.timeInSeconds > 0 && m_duration > 0)
      m_callback.OnPlayerCloseFile(*item, bookmark);
  }
  if (m_audioDevice)
  {
#ifdef XODK
    SDL_DestroyAudioStream(m_audioDevice);
#else
    SDL_CloseAudioDevice(m_audioDevice);
#endif
    m_audioDevice = 0;
  }
  if (m_audioInitialized)
  {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    m_audioInitialized = false;
  }
  if (m_decoder)
  {
    plm_destroy(m_decoder);
    m_decoder = nullptr;
    CLog::Log(LOGINFO, "NXDKPlayer: closed, decoded {} video frames, {} audio samples/channel",
              m_decodedFrames, m_audioSamples);
  }
  FlushRenderer();
  m_music.reset();
  m_mpeg2.reset();
#ifdef KODI_XBOX_FFMPEG
  m_mp4.reset();
#endif
  m_file.Close();
  m_width = m_height = m_rate = 0;
  m_duration = 0;
  // A reused player can switch from RGBA video to audio-only or planar playback.
  // Release the previous frame's backing storage when the file closes.
  std::vector<uint8_t>().swap(m_pixels);
  m_frameReady = m_frameDirty = false;
#ifdef XODK
  if (wasPlaying)
  {
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    CLog::Log(LOGDEBUG, "Xbox movie close: {} KiB available", memory.availPhys / 1024);
  }
#endif
  if (wasPlaying && !reopen) m_callback.OnPlayBackStopped();
  return true;
}

int CNXDKPlayer::GetAudioStreamCount() const
{
  std::lock_guard<std::mutex> lock(m_streamLock);
  return m_audioInfo.valid ? 1 : 0;
}

int CNXDKPlayer::GetVideoStreamCount() const
{
  std::lock_guard<std::mutex> lock(m_streamLock);
  return m_videoInfo.valid ? 1 : 0;
}

void CNXDKPlayer::GetAudioStreamInfo(int index, AudioStreamInfo& info) const
{
  std::lock_guard<std::mutex> lock(m_streamLock);
  if (index == 0)
    info = m_audioInfo;
}

void CNXDKPlayer::GetVideoStreamInfo(int index, VideoStreamInfo& info) const
{
  std::lock_guard<std::mutex> lock(m_streamLock);
  if (index == 0)
    info = m_videoInfo;
}

void CNXDKPlayer::ReadInput(plm_buffer_t* buffer, void* context)
{
  auto& self = *static_cast<CNXDKPlayer*>(context);
  const auto count = self.m_file.Read(self.m_readBuffer.data(), self.m_readBuffer.size());
  if (count > 0)
  {
    plm_buffer_write(buffer, self.m_readBuffer.data(), count);
    self.m_bytesRead += count;
  }
  else
  {
    // File-mode buffers need a real EOF marker; do not invent bytes on errors.
    buffer->has_ended = TRUE;
    if (count < 0)
    {
      CLog::Log(LOGERROR, "NXDKPlayer: read failed at {}", self.m_file.GetPosition());
      self.m_failed = true;
    }
  }
}

void CNXDKPlayer::SeekInput(plm_buffer_t*, size_t offset, void* context)
{
  auto& self = *static_cast<CNXDKPlayer*>(context);
  ++self.m_fileSeeks;
  if (self.m_file.Seek(offset) != static_cast<int64_t>(offset))
  {
    CLog::Log(LOGERROR, "NXDKPlayer: file seek to {} failed", offset);
    self.m_failed = true;
  }
}

size_t CNXDKPlayer::TellInput(plm_buffer_t*, void* context)
{
  return static_cast<CNXDKPlayer*>(context)->m_file.GetPosition();
}

void CNXDKPlayer::VideoFrame(plm_t*, plm_frame_t* frame, void* context)
{
  auto& self = *static_cast<CNXDKPlayer*>(context);
  if (frame->width != static_cast<unsigned>(self.m_width) ||
      frame->height != static_cast<unsigned>(self.m_height))
  {
    self.m_failed = true;
    return;
  }
  std::lock_guard<std::mutex> lock(self.m_frameLock);
  plm_frame_to_rgba(frame, self.m_pixels.data(), self.m_imageWidth * 4);
  self.m_frameReady = self.m_frameDirty = true;
  ++self.m_decodedFrames;
}

void CNXDKPlayer::AudioFrame(plm_t*, plm_samples_t* samples, void* context)
{
  auto& self = *static_cast<CNXDKPlayer*>(context);
  const float gain = self.m_muted ? 0.0f : self.m_volume.load();
  for (unsigned i = 0; i < samples->count * 2; ++i)
    samples->interleaved[i] *= gain;
  // Never allow a stalled audio device to grow an unbounded queue.
  if (XboxQueuedBytes(self.m_audioDevice) > static_cast<unsigned>(self.m_rate * 8) ||
#ifdef XODK
      !SDL_PutAudioStreamData(self.m_audioDevice, samples->interleaved, samples->count * 8))
#else
      SDL_QueueAudio(self.m_audioDevice, samples->interleaved, samples->count * 8) != 0)
#endif
    self.m_failed = true;
  else
    self.m_audioSamples += samples->count;
}

void CNXDKPlayer::Process()
{
  if (m_music || m_mpeg2)
  {
    const bool ok = m_music ? m_music->Run(*this) : m_mpeg2->Run(*this);
    if (!m_bStop)
    {
      m_playing = false;
      if (ok) m_callback.OnPlayBackEnded();
      else m_callback.OnPlayBackError();
    }
    return;
  }
#ifdef KODI_XBOX_FFMPEG
  if (m_mp4)
  {
    const bool ok = m_mp4->Run(*this);
    if (!m_bStop)
    {
      m_playing = false;
      if (ok) m_callback.OnPlayBackEnded();
      else m_callback.OnPlayBackError();
    }
    return;
  }
#endif
  double base = 0;
  if (m_start > 0 && plm_seek(m_decoder, m_start, FALSE))
    base = plm_get_time(m_decoder);
  else
    plm_decode(m_decoder, 0.001); // first frame + bounded audio prefill
  CLog::Log(LOGINFO, "NXDKPlayer: prefilled {} frames and {} audio samples/channel", m_decodedFrames, m_audioSamples);
  if (m_audioDevice) XboxPauseAudio(m_audioDevice, 0);
  auto last = std::chrono::steady_clock::now();
  auto lastProgress = last;
  double previous = -1;
  auto lastReport = last;
  bool audioPaused = false;
  while (!m_bStop && !m_failed)
  {
    const bool paused = m_paused;
    if (m_audioDevice && paused != audioPaused)
    {
      CLog::Log(LOGINFO, "NXDKPlayer: applying audio pause={}", paused);
      XboxPauseAudio(m_audioDevice, paused);
      CLog::Log(LOGINFO, "NXDKPlayer: audio pause applied");
      audioPaused = paused;
    }
    const auto seek = m_seek.exchange(-1);
    if (seek >= 0)
    {
      if (m_audioDevice)
      {
        XboxPauseAudio(m_audioDevice, 1);
        XboxClearAudio(m_audioDevice);
      }
      m_audioSamples = 0;
      const double before = plm_get_time(m_decoder);
      if (!plm_seek(m_decoder, seek / 1000.0, FALSE))
      {
        CLog::Log(LOGERROR, "NXDKPlayer: seek failed");
        m_failed = true;
        break;
      }
      base = plm_get_time(m_decoder);
      CDataCacheCore::GetInstance().SetPlayTimes(0, base * 1000, 0, m_duration * 1000);
      if (m_audioDevice) XboxPauseAudio(m_audioDevice, paused);
      CDataCacheCore::GetInstance().SeekFinished((base - before) * 1000);
      m_callback.OnPlayBackSeek(base * 1000, (base - before) * 1000);
      CLog::Log(LOGINFO, "NXDKPlayer: seek to {} seconds", base);
      lastProgress = std::chrono::steady_clock::now();
    }
    auto now = std::chrono::steady_clock::now();
    if (now - lastReport >= std::chrono::seconds(5))
    {
      CLog::Log(LOGINFO, "NXDKPlayer: progress {} ms, {} frames, {} audio samples, queue={} bytes, paused={}",
                int64_t(plm_get_time(m_decoder) * 1000), m_decodedFrames, m_audioSamples,
                m_audioDevice ? XboxQueuedBytes(m_audioDevice) : 0, paused);
      lastReport = now;
    }
    const double elapsed = std::chrono::duration<double>(now - last).count();
    last = now;
    if (!paused)
    {
      double target = plm_get_time(m_decoder) + std::min(elapsed, 0.10);
      if (m_audioDevice)
      {
        const auto queued = XboxQueuedBytes(m_audioDevice) / 8;
        if (queued) target = base + (m_audioSamples - queued) / static_cast<double>(m_rate);
      }
      const double tick = std::clamp(target - plm_get_time(m_decoder), 0.0, 0.10);
      plm_decode(m_decoder, tick);
      if (plm_has_ended(m_decoder)) break;
      const double current = plm_get_time(m_decoder);
      CDataCacheCore::GetInstance().SetPlayTimes(0, current * 1000, 0, m_duration * 1000);
      if (current > previous) lastProgress = now;
      previous = current;
      if (now - lastProgress > std::chrono::seconds(5) || current > m_duration + 2)
      {
        CLog::Log(LOGERROR, "NXDKPlayer: playback stopped making progress");
        m_failed = true;
      }
    }
    else
      lastProgress = now;
    Sleep(std::chrono::milliseconds(5));
  }
  // Drain the short queued tail at EOF, but stop promptly on user cancellation.
  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
  while (!m_bStop && !m_failed && m_audioDevice && XboxQueuedBytes(m_audioDevice) &&
         std::chrono::steady_clock::now() < deadline)
    Sleep(std::chrono::milliseconds(5));
  if (!m_bStop)
  {
    m_playing = false;
    CLog::Log(LOGINFO, "NXDKPlayer: {} after {} video frames", m_failed ? "error" : "end of file", m_decodedFrames);
    if (m_failed) m_callback.OnPlayBackError();
    else m_callback.OnPlayBackEnded();
  }
}

void CNXDKPlayer::Pause() { SetSpeed(m_paused ? 1 : 0); }
void CNXDKPlayer::SetSpeed(float speed)
{
  if (speed != 0 && speed != 1) return;
  const bool paused = speed == 0;
  if (m_paused.exchange(paused) == paused) return;
  CLog::Log(LOGINFO, "NXDKPlayer: pause command {} before state update", paused);
  CDataCacheCore::GetInstance().SetSpeed(1, speed);
  CLog::Log(LOGINFO, "NXDKPlayer: {}", paused ? "paused" : "resumed");
  if (paused) m_callback.OnPlayBackPaused(); else m_callback.OnPlayBackResumed();
  CLog::Log(LOGINFO, "NXDKPlayer: pause command complete");
}
void CNXDKPlayer::Seek(bool forward, bool large, bool)
{
  SeekTime(CDataCacheCore::GetInstance().GetPlayTime() + (forward ? 1 : -1) * (large ? 60000 : 10000));
}
void CNXDKPlayer::SeekTime(int64_t milliseconds)
{
  m_seek = std::clamp<int64_t>(milliseconds, 0, std::max<int64_t>(0, m_duration * 1000 - 100));
}
void CNXDKPlayer::SeekPercentage(float percent) { SeekTime(m_duration * percent * 10); }
void CNXDKPlayer::SetVolume(float volume) { m_volume = std::clamp(volume, 0.0f, 1.0f); }
float CNXDKPlayer::GetRenderAspectRatio() const {
  if (m_mpeg2) return m_mpeg2->AspectRatio();
  return m_height ? float(m_width) / m_height * (m_pixelAspect > 0 ? m_pixelAspect : 1.0f) : 1.0f;
}

void CNXDKPlayer::FlushRenderer()
{
#ifdef XODK
  if (m_mpeg2 && m_mpeg2->HasTextures())
  {
    std::unique_lock<CCriticalSection> lock(CServiceBroker::GetWinSystem()->GetGfxContext());
    glFinish();
    m_mpeg2->ReleaseTextures();
  }
#endif
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
  if (m_mp4 && m_mp4->HasPlanarTextures())
  {
    std::unique_lock<CCriticalSection> lock(CServiceBroker::GetWinSystem()->GetGfxContext());
    // XODK retires deleted GL textures after their last GPU fence. Waiting
    // for the entire GPU here also blocks the dashboard thread on Stop.
    m_mp4->ReleasePlanarTextures();
  }
#endif
  if (!m_texture) return;
  auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  std::unique_lock<CCriticalSection> lock(gfx);
  glFinish();
  glDeleteTextures(1, &m_texture);
  m_texture = 0;

}

void CNXDKPlayer::Render(bool clear, uint32_t alpha, bool gui)
{
  if (!gui || !m_playing) return;
  if (clear && m_checkCaption)
    DrawSubtitle();
  std::lock_guard<std::mutex> lock(m_frameLock);
  if (m_mpeg2 && m_mpeg2->SelectPicture()) m_frameReady = m_frameDirty = true;
  if (!m_frameReady) return;
  auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  if (clear) gfx.Clear();
  CRect rect = gfx.GetViewWindow();
  const float displayPixelAspect = gfx.GetResInfo().fPixelRatio;
  const float ratio = GetRenderAspectRatio() / (displayPixelAspect > 0 ? displayPixelAspect : 1.0f);
  float width = rect.Width(), height = width / ratio;
  if (height > rect.Height()) { height = rect.Height(); width = height * ratio; }
  const float x = rect.x1 + (rect.Width() - width) / 2;
  const float y = rect.y1 + (rect.Height() - height) / 2;
#ifdef XODK
  if (m_mpeg2)
  {
    while (glGetError() != GL_NO_ERROR) {}
    if (!m_mpeg2->Draw(m_frameDirty, x, y, width, height, alpha))
    {
      CLog::Log(LOGERROR, "XODK MPEG-2 video draw failed");
      m_failed = true;
    }
    else if (m_frameDirty) ++m_presentedFrames;
    m_frameDirty = false;
    return;
  }
#endif
#if defined(XODK) && defined(KODI_XBOX_FFMPEG)
  if (m_mp4)
  {
    while (glGetError() != GL_NO_ERROR) {}
    if (!m_mp4->DrawPlanar(x, y, width, height, alpha))
    {
      CLog::Log(LOGERROR, "XODK planar video draw failed");
      m_failed = true;
    }
    else if (m_frameDirty) ++m_presentedFrames;
    m_frameDirty = false;
    return;
  }
#endif
  // pbGL supports RGBA input; BGRA is rejected before allocating a texture.
  // Never submit an incomplete texture to NV2A.
  while (glGetError() != GL_NO_ERROR) {}
  glActiveTexture(GL_TEXTURE0);
  const bool allocate = m_texture == 0;
  if (allocate) glGenTextures(1, &m_texture);
  glBindTexture(GL_TEXTURE_2D, m_texture);
  glEnable(GL_TEXTURE_2D);
  if (allocate)
  {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, m_textureWidth, m_textureHeight, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  }
  if (!m_mpeg2 && (allocate || m_frameDirty))
  {
#ifndef XODK
    // pbGL updates in place. Wait for the previous draw before rewriting its texture.
    if (!allocate) glFinish();
#endif
#ifdef KODI_XBOX_FFMPEG
    if (m_mp4 && m_mp4->UsesYuy2())
      m_mp4->UploadYuy2();
    else
#endif
      glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_imageWidth, m_imageHeight,
                    GL_RGBA, GL_UNSIGNED_BYTE, m_pixels.data());
  }
  const auto error = glGetError();
  if (error != GL_NO_ERROR)
  {
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_TEXTURE_2D);
    CLog::Log(LOGERROR, "NXDKPlayer: texture upload failed (GL error {})", error);
    m_failed = true;
    return;
  }
  if (m_frameDirty) ++m_presentedFrames;
  m_frameDirty = false;
  float u = float(m_imageWidth) / m_textureWidth, v = float(m_imageHeight) / m_textureHeight;
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glColor4ub(255, 255, 255, alpha);
  bool yuy2 = bool(m_mpeg2);
#ifdef KODI_XBOX_FFMPEG
  yuy2 |= m_mp4 && m_mp4->UsesYuy2();
#endif
  if (yuy2)
  {
    glFlush();
    if (m_mpeg2) m_mpeg2->Bind();
#ifdef KODI_XBOX_FFMPEG
    else m_mp4->BindYuy2();
#endif
    u = float(m_width);
    v = float(m_height);
  }
  glBegin(GL_QUADS);
  glTexCoord2f(0, 0); glVertex3f(x, y, 0);
  glTexCoord2f(u, 0); glVertex3f(x + width, y, 0);
  glTexCoord2f(u, v); glVertex3f(x + width, y + height, 0);
  glTexCoord2f(0, v); glVertex3f(x, y + height, 0);
  glEnd();
  if (yuy2) XboxVideo::EndYuy2();
  glBindTexture(GL_TEXTURE_2D, 0);
  glDisable(GL_TEXTURE_2D);
}
