// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxMpeg2.h"
#include "NXDKPlayer.h"

#include "cores/DataCacheCore.h"
#include "media/video/program_stream.h"
#include "media/video/video_decoder.h"
#include "XboxYuy2.h"
#include "utils/log.h"
#include "XboxAudio.h"
#ifndef XODK
#include <pbgl.h>
#else
#include "XboxPlanarVideo.h"
#include "utils/MemUtils.h"
#endif
#include <GL/gl.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <cstring>
#include <new>
#include <mutex>

namespace video = xodk::media::video;
using Clock = std::chrono::steady_clock;

struct CXboxMpeg2::State
{
  video::ProgramStream stream;
  std::unique_ptr<video::VideoDecoder> decoder;
  plm_audio_t* audio{};
  struct Picture
  {
    unsigned char* data{};
    double pts{};
    bool bt709{};
  };
  std::array<Picture, 4> pictures{};
  unsigned pictureCount{4};
  std::deque<int> ready;
  int shown{-1}, previousInterval{-1};
  unsigned width{}, height{}, pitch{};
#ifdef XODK
  CXboxPlanarVideo planar;
  // With a single slot, Decode can wait until GL has uploaded the decoder's
  // planes. Their lifetime extends until Decode or Resynchronize is called.
  bool useDecoderPlanes{};
  XboxPlanarPicture decoderPicture{};
  XboxPlanarPicture Describe(const Picture& picture) const
  {
    const unsigned lumaBytes = width * height;
    const unsigned chromaWidth = (width + 1) / 2;
    const unsigned chromaBytes = chromaWidth * ((height + 1) / 2);
    return {{picture.data, picture.data + lumaBytes, picture.data + lumaBytes + chromaBytes},
            {int(width), int(chromaWidth), int(chromaWidth)}, int(width), int(height), false, picture.bt709};
  }
#endif
  std::mutex lock;
  Clock::time_point origin{};
  double base{};
  bool running{};
  bool seekPictureNeeded{};
  double Now() const { return base + std::chrono::duration<double>(Clock::now()-origin).count(); }
  static void Load(plm_buffer_t* buffer, void* context)
  {
    auto& stream = static_cast<State*>(context)->stream;
    size_t available = 0;
    const auto* bytes = stream.PeekAudio(4096, &available);
    if (available) {
      plm_buffer_write(buffer, const_cast<uint8_t*>(bytes), available);
      stream.ConsumeAudio(available);
    } else if (stream.HasAudioEnded()) plm_buffer_signal_end(buffer);
  }
  bool StartAudio()
  {
    if (audio) plm_audio_destroy(audio);
    audio = nullptr;
    stream.SetAudioKept(true);
    auto* buffer = plm_buffer_create_with_capacity(16384);
    if (!buffer) return false;
    plm_buffer_set_load_callback(buffer, Load, this);
    audio = plm_audio_create_with_buffer(buffer, TRUE);
    if (!audio) plm_buffer_destroy(buffer);
    return audio != nullptr;
  }
  ~State()
  {
#ifndef XODK
    if (previousInterval >= 0) pbgl_set_swap_interval(previousInterval);
#endif
    if (audio) plm_audio_destroy(audio);
    for (auto& picture : pictures)
#ifdef XODK
      delete[] picture.data;
#else
      if (picture.data) MmFreeContiguousMemory(picture.data);
#endif
  }
};

CXboxMpeg2::CXboxMpeg2() : m(std::make_unique<State>()) {}
CXboxMpeg2::~CXboxMpeg2() = default;

bool CXboxMpeg2::Open(const char* path, CNXDKPlayer& p, double& fps, bool videoOnly)
{
  if (m->stream.Open(path) != video::OpenResult::SUCCESS ||
      m->stream.GetVideoCodec() != video::VideoCodec::MPEG2) return false;
  m->stream.SetAudioKept(!videoOnly && m->stream.HasAudio());
  m->decoder = video::CreateMPEGVideoDecoder(m->stream);
  if (!m->decoder) return false;
  m->width = m->decoder->GetWidth();
  m->height = m->decoder->GetHeight();
  fps = m->decoder->GetFramesPerSecond();
  if (!m->width || m->width > 1280 || (m->width & 1) || !m->height ||
      m->height > 720 || fps <= 0 || fps > 60) return false;
  m->pitch = (m->width * 2 + 63) & ~63u;
#ifdef XODK
  const auto bytes = m->width * m->height + 2 * ((m->width + 1) / 2) * ((m->height + 1) / 2);
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  // The decoder already owns its two reference frames. Leave room for a B
  // picture, the three GL textures, and the audio device and fullscreen GUI.
  const uint64_t reserve = 2 * bytes + 1024 * 1024;
  const auto available = memory.availPhys > reserve ? memory.availPhys - reserve : 0;
  m->pictureCount = static_cast<unsigned>(std::min<uint64_t>(m->pictures.size(), available / bytes));
  m->useDecoderPlanes = m->pictureCount == 0 && memory.availPhys >= reserve;
  if (m->useDecoderPlanes)
    m->pictureCount = 1;
  CLog::Log(LOGDEBUG, "MPEG2 picture pool: {} slots, {} KiB free after opening decoder{}",
            m->pictureCount, memory.availPhys / 1024, m->useDecoderPlanes ? ", using decoder planes" : "");
  if (!m->pictureCount) return false;
#endif
  for (unsigned i = 0; i < m->pictureCount; ++i) {
    auto& picture = m->pictures[i];
#ifdef XODK
    if (m->useDecoderPlanes) break;
    picture.data = new (std::nothrow) unsigned char[bytes];
#else
    picture.data = static_cast<unsigned char*>(MmAllocateContiguousMemoryEx(
        m->pitch*m->height, 0, 0x03ffffff, 4096, PAGE_READWRITE | PAGE_WRITECOMBINE));
#endif
    if (!picture.data) return false;
  }
  p.m_width = m->width;
  p.m_height = m->height;
  p.m_duration = m->stream.GetDurationSeconds() + 1.0/fps;
  if (!videoOnly && m->stream.HasAudio()) {
    const auto& format = m->stream.GetAudioFormat();
    if (format.codec != video::AudioCodec::MP2 || !format.mpeg1 || !m->StartAudio()) return false;
    p.m_rate = format.sampleRate;
  }
#ifndef XODK
  m->previousInterval = pbgl_get_swap_interval();
  pbgl_set_swap_interval(1);
#endif
  return true;
}

// Called on Kodi's GUI thread. Recycle the previous scanout texture only once
// the GPU has finished sampling it. Future pictures stay in display order.
float CXboxMpeg2::AspectRatio() const
{
  return static_cast<float>(m->width * m->decoder->GetPixelAspectRatio() / m->height);
}

bool CXboxMpeg2::SelectPicture()
{
  std::lock_guard<std::mutex> lock(m->lock);
  if (m->ready.empty() || (!m->running && !m->seekPictureNeeded)) return false;
  if (m->seekPictureNeeded)
  {
#ifndef XODK
    if (m->shown >= 0) glFinish();
#endif
    m->shown = m->ready.front();
    m->ready.pop_front();
    m->seekPictureNeeded = false;
    return true;
  }
  const auto now = m->Now();
  if (m->pictures[m->ready.front()].pts > now) return false;
#ifndef XODK
  if (m->shown >= 0) glFinish();
#endif
  do {
    m->shown = m->ready.front();
    m->ready.pop_front();
  } while (!m->ready.empty() && m->pictures[m->ready.front()].pts <= now);
  return true;
}

void CXboxMpeg2::Bind() const
{
  XboxVideo::BindYuy2(m->pictures[m->shown].data, m->pitch, m->width, m->height);
}

#ifdef XODK
bool CXboxMpeg2::HasTextures() const { return m->planar.Allocated(); }
void CXboxMpeg2::ReleaseTextures() { m->planar.Release(); }

bool CXboxMpeg2::Draw(bool upload, float x, float y, float width, float height, unsigned alpha)
{
  if (!upload)
    return m->planar.Draw(nullptr, x, y, width, height, alpha);
  // GL copies the submitted pixels into its own textures. Release the CPU
  // slot after upload so a 64 MiB console can run with just one staging frame.
  const auto picture = m->useDecoderPlanes ? m->decoderPicture : m->Describe(m->pictures[m->shown]);
  const bool result = m->planar.Draw(&picture, x, y, width, height, alpha);
  std::lock_guard<std::mutex> lock(m->lock);
  m->shown = -1;
  return result;
}
#endif

bool CXboxMpeg2::Run(CNXDKPlayer& p)
{
  bool videoEnd = false, audioEnd = !m->audio, started = false, paused = false;
  unsigned gaps = 0;
  bool emptyPreviously = false;
  double videoStart = m->stream.GetVideoStartTime();
  double audioLead = m->audio ? m->stream.GetAudioStartTime() - videoStart : 0.0;
  CLog::Log(LOGDEBUG, "MPEG2 program stream starts: video {:.6f}s, sound offset {:+.6f}s",
            videoStart, audioLead);
  double clockBase = std::min(0.0, audioLead);
  auto began = Clock::now(), report = began, lastAudioAdvance = began;
  uint64_t lastPlayed = 0;
  unsigned skippedUploads = 0;
  bool skippedPrevious = false;
  auto cacheUpdate = began;
  const double framePeriod = 1.0 / m->decoder->GetFramesPerSecond();
  if (p.m_start > 0) p.m_seek = static_cast<int64_t>(p.m_start * 1000);
  while (!p.m_bStop && !p.m_failed) {
    auto seek = p.m_seek.exchange(-1);
    if (seek >= 0) {
      if (p.m_audioDevice) { XboxPauseAudio(p.m_audioDevice, 1); XboxClearAudio(p.m_audioDevice); }
#ifdef XODK
      if (m->useDecoderPlanes) {
        // Finish any in-flight GL upload and remove pending decoder pointers
        // before seeking. The last uploaded textures can still be displayed.
        std::lock_guard<std::mutex> render(p.m_frameLock);
        std::lock_guard<std::mutex> lock(m->lock);
        m->ready.clear();
        m->shown = -1;
      }
#endif
      double landed = 0;
      if (!m->stream.SeekToTime(seek/1000.0, &landed)) return false;
      m->decoder->Resynchronize(landed);
      if (m->audio && !m->StartAudio()) return false;
      clockBase = landed;
      if (m->audio) (void)m->stream.FindSoundResumeTime(&clockBase);
      p.m_audioSamples = lastPlayed = 0;
      lastAudioAdvance = Clock::now();
      skippedPrevious = false;
      {
        std::lock_guard<std::mutex> lock(m->lock);
        m->running = false;
        m->seekPictureNeeded = true;
        m->ready.clear();
      }
      started = videoEnd = false; audioEnd = !m->audio;
      auto& cache = CDataCacheCore::GetInstance();
      const auto position = static_cast<int64_t>(landed * 1000);
      const auto offset = position - cache.GetPlayTime();
      cache.SetPlayTimes(0, position, 0, p.m_duration * 1000);
      cache.SeekFinished(offset);
      p.m_callback.OnPlayBackSeek(position, offset);
    }
    if (p.m_paused) {
      if (!paused && started) {
        if (p.m_audioDevice) XboxPauseAudio(p.m_audioDevice, 1);
        std::lock_guard<std::mutex> lock(m->lock);
        m->base = m->Now();
        m->running = false;
      }
      paused = true;
      bool needsPicture;
      {
        std::lock_guard<std::mutex> lock(m->lock);
        needsPicture = m->seekPictureNeeded && m->ready.empty() && !videoEnd;
      }
      if (!needsPicture)
      {
        SDL_Delay(5);
        continue;
      }
    }
    if (paused && started) {
      lastAudioAdvance = Clock::now();
      if (p.m_audioDevice) XboxPauseAudio(p.m_audioDevice, 0);
      std::lock_guard<std::mutex> lock(m->lock);
      m->origin = Clock::now(); m->running = true;
    }
    paused = false;
    unsigned queued = p.m_audioDevice ? XboxQueuedBytes(p.m_audioDevice)/8 : 0;
    if (started && p.m_audioDevice && queued) {
      const uint64_t played = p.m_audioSamples - std::min<uint64_t>(p.m_audioSamples, queued);
      if (played != lastPlayed) {
        lastPlayed = played;
        lastAudioAdvance = Clock::now();
      } else if (Clock::now() - lastAudioAdvance > std::chrono::seconds(3)) {
        CLog::Log(LOGERROR, "MPEG2 audio device stopped advancing with {} queued samples", queued);
        return false;
      }
    }
    if (started && !audioEnd && queued == 0 && !emptyPreviously) ++gaps;
    emptyPreviously = queued == 0;
    while (!audioEnd && queued < static_cast<unsigned>(p.m_rate/4)) {
      auto* samples = plm_audio_decode(m->audio);
      if (!samples) { audioEnd = true; break; }
      CNXDKPlayer::AudioFrame(nullptr, samples, &p);
      queued += samples->count;
    }
    int freeSlot = -1;
    bool drained;
    {
      std::lock_guard<std::mutex> lock(m->lock);
      drained = m->ready.empty();
      if (!started && (m->ready.size() >= std::min(3u, m->pictureCount) || videoEnd)) {
        m->base = clockBase; m->origin = Clock::now(); m->running = started = true;
        if (p.m_audioDevice) XboxPauseAudio(p.m_audioDevice, 0);
        began = lastAudioAdvance = Clock::now();
      }
      for (int i = 0; i < static_cast<int>(m->pictureCount); ++i)
        if (i != m->shown && std::find(m->ready.begin(), m->ready.end(), i) == m->ready.end()) { freeSlot = i; break; }
      if (started && Clock::now() >= cacheUpdate) {
        CDataCacheCore::GetInstance().SetPlayTimes(0, m->Now()*1000, 0, p.m_duration*1000);
        cacheUpdate = Clock::now() + std::chrono::milliseconds(33);
      }
    }
    if (videoEnd && drained && audioEnd && !queued) break;
    if (Clock::now()-report >= std::chrono::seconds(5)) {
      CLog::Log(LOGINFO, "MPEG2 decoded={} presented={} samples={} gaps={}",p.m_decodedFrames,p.m_presentedFrames.load(),p.m_audioSamples,gaps);
      report=Clock::now();
    }
    if (videoEnd || freeSlot < 0) { SDL_Delay(1); continue; }
    video::Frame frame{};
    if (!m->decoder->Decode(&frame, nullptr)) { videoEnd = true; continue; }
    if (frame.width != m->width || frame.height != m->height) return false;
    ++p.m_decodedFrames;
    // Reference pictures still need decoding. When behind, save the upload for
    // the next picture, while ensuring we continue to show forward progress.
    if (started && !skippedPrevious && frame.time + framePeriod < m->Now()) {
      skippedPrevious = true;
      ++skippedUploads;
      continue;
    }
    skippedPrevious = false;
    const uint8_t* planes[] = {frame.luma.data,frame.blueDifference.data,frame.redDifference.data};
    const int strides[] = {int(frame.luma.pitch),int(frame.blueDifference.pitch),int(frame.redDifference.pitch)};
    auto& picture = m->pictures[freeSlot];
#ifdef XODK
    // H.262 matrix_coefficients 1 selects BT.709. Untagged legacy video keeps the SD matrix.
    picture.bt709 = m->decoder->GetMatrixCoefficients() == 1;
    if (m->useDecoderPlanes)
      m->decoderPicture = {{planes[0], planes[1], planes[2]}, {strides[0], strides[1], strides[2]},
                           int(m->width), int(m->height), false, picture.bt709};
    else
    {
      auto* target = picture.data;
      for (int i = 0; i < 3; ++i)
      {
        const unsigned width = i ? (m->width + 1) / 2 : m->width;
        const unsigned rows = i ? (m->height + 1) / 2 : m->height;
        if (strides[i] == static_cast<int>(width))
          std::memcpy(target, planes[i], width * rows);
        else
          for (unsigned row = 0; row < rows; ++row)
            std::memcpy(target + row * width, planes[i] + row * strides[i], width);
        target += width * rows;
      }
    }
#else
    XboxVideo::PackYuy2(picture.data,m->pitch,m->width,m->height,planes,strides);
#endif
    { std::lock_guard<std::mutex> lock(m->lock); picture.pts=frame.time; m->ready.push_back(freeSlot); }
  }
  CLog::Log(LOGINFO, "MPEG2 end wall={}ms decoded={} presented={} samples={} gaps={} skippedUploads={}",
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-began).count(),
      p.m_decodedFrames,p.m_presentedFrames.load(),p.m_audioSamples,gaps,skippedUploads);
  return !p.m_failed;
}
