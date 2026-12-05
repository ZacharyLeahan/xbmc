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
#endif
#include <GL/gl.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <mutex>

namespace video = xodk::media::video;
using Clock = std::chrono::steady_clock;

struct CXboxMpeg2::State
{
  video::ProgramStream stream;
  std::unique_ptr<video::VideoDecoder> decoder;
  plm_audio_t* audio{};
  struct Picture { unsigned char* data{}; double pts{}; };
  std::array<Picture, 4> pictures{};
  std::deque<int> ready;
  int shown{-1}, previousInterval{-1};
  unsigned width{}, height{}, pitch{};
  std::mutex lock;
  Clock::time_point origin{};
  double base{};
  bool running{};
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
      if (picture.data) MmFreeContiguousMemory(picture.data);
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
  for (auto& picture : m->pictures) {
    picture.data = static_cast<unsigned char*>(MmAllocateContiguousMemoryEx(
        m->pitch*m->height, 0, 0x03ffffff, 4096, PAGE_READWRITE | PAGE_WRITECOMBINE));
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
  if (!m->running || m->ready.empty()) return false;
  const auto now = m->Now();
  if (m->pictures[m->ready.front()].pts > now) return false;
  if (m->shown >= 0) glFinish();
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

bool CXboxMpeg2::Run(CNXDKPlayer& p)
{
  bool videoEnd = false, audioEnd = !m->audio, started = false, paused = false;
  unsigned gaps = 0;
  bool emptyPreviously = false;
  double videoStart = m->stream.GetVideoStartTime();
  double audioLead = m->audio ? m->stream.GetAudioStartTime() - videoStart : 0.0;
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
      double landed = 0;
      if (!m->stream.SeekToTime(seek/1000.0, &landed)) return false;
      m->decoder->Resynchronize(landed);
      if (m->audio && !m->StartAudio()) return false;
      clockBase = landed;
      if (m->audio) (void)m->stream.FindSoundResumeTime(&clockBase);
      p.m_audioSamples = lastPlayed = 0;
      lastAudioAdvance = Clock::now();
      skippedPrevious = false;
      { std::lock_guard<std::mutex> lock(m->lock); m->running = false; m->ready.clear(); }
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
      SDL_Delay(5); continue;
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
      if (!started && (m->ready.size() >= 3 || videoEnd)) {
        m->base = clockBase; m->origin = Clock::now(); m->running = started = true;
        if (p.m_audioDevice) XboxPauseAudio(p.m_audioDevice, 0);
        began = lastAudioAdvance = Clock::now();
      }
      for (int i = 0; i < static_cast<int>(m->pictures.size()); ++i)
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
    XboxVideo::PackYuy2(picture.data,m->pitch,m->width,m->height,planes,strides);
    { std::lock_guard<std::mutex> lock(m->lock); picture.pts=frame.time; m->ready.push_back(freeSlot); }
  }
  CLog::Log(LOGINFO, "MPEG2 end wall={}ms decoded={} presented={} samples={} gaps={} skippedUploads={}",
      std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-began).count(),
      p.m_decodedFrames,p.m_presentedFrames.load(),p.m_audioSamples,gaps,skippedUploads);
  return !p.m_failed;
}
