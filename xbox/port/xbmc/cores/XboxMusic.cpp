// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxMusic.h"
#include "NXDKPlayer.h"
#include "XboxAudio.h"
#include "cores/DataCacheCore.h"
#include "utils/log.h"
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_SIMD
#define DR_MP3_NO_STDIO
#include "../../lib/dr_mp3.h"

namespace
{
std::atomic<unsigned> levels{0};
size_t Read(void* context, void* out, size_t size)
{
  // dr_mp3 treats a short read as EOF. HTTP can return a partial TCP segment.
  auto& file = *static_cast<XFILE::CFile*>(context);
  size_t total = 0;
  while (total < size)
  {
    const auto count = file.Read(static_cast<uint8_t*>(out) + total, size - total);
    if (count <= 0)
      break;
    total += static_cast<size_t>(count);
  }
  return total;
}
drmp3_bool32 Seek(void* context, int offset, drmp3_seek_origin origin)
{
  return static_cast<XFILE::CFile*>(context)->Seek(offset, origin == DRMP3_SEEK_SET ? SEEK_SET :
                                                       origin == DRMP3_SEEK_CUR ? SEEK_CUR : SEEK_END) >= 0;
}
drmp3_bool32 Tell(void* context, drmp3_int64* position)
{
  *position = static_cast<XFILE::CFile*>(context)->GetPosition();
  return *position >= 0;
}
}
struct CXboxMusic::Decoder
{
  drmp3 mp3{};
  bool initialized{false};
  std::array<float, 2048> pcm;
};
CXboxMusic::CXboxMusic() : m_decoder(std::make_unique<Decoder>()) {}
CXboxMusic::~CXboxMusic()
{
  levels = 0;
  if (m_decoder->initialized) drmp3_uninit(&m_decoder->mp3);
}
std::array<float, 2> CXboxMusic::Levels()
{
  const unsigned sample = levels.load();
  return {float(sample & 65535) / 65535, float(sample >> 16) / 65535};
}
bool CXboxMusic::Open(const std::string& path, CNXDKPlayer& p)
{
  auto& mp3 = m_decoder->mp3;
  if (!p.m_file.Open(path) || !drmp3_init(&mp3, Read, Seek, Tell, nullptr, &p.m_file, nullptr))
    return false;
  m_decoder->initialized = true;
  if (mp3.channels < 1 || mp3.channels > 2 || !mp3.sampleRate) return false;
  p.m_rate = mp3.sampleRate;
  // Xing/Info gives an immediate duration. Avoid scanning an unindexed track on the GUI thread.
  if (mp3.totalPCMFrameCount != DRMP3_UINT64_MAX)
    p.m_duration = double(drmp3_get_pcm_frame_count(&mp3)) / p.m_rate;
  return true;
}
bool CXboxMusic::Run(CNXDKPlayer& p)
{
  auto& mp3 = m_decoder->mp3;
  auto& pcm = m_decoder->pcm;
  int64_t cursor = 0;
  bool ended = false;
  bool paused = false;
  if (p.m_start > 0) p.m_seek = static_cast<int64_t>(p.m_start * 1000);
  XboxPauseAudio(p.m_audioDevice, false);
  while (!p.m_bStop)
  {
    if (paused != p.m_paused.load())
    {
      paused = p.m_paused;
      XboxPauseAudio(p.m_audioDevice, paused);
      if (paused) levels = 0;
    }
    const auto seek = p.m_seek.exchange(-1);
    if (seek >= 0)
    {
      const int64_t target = seek * p.m_rate / 1000;
      if (drmp3_seek_to_pcm_frame(&mp3, target))
      {
        XboxClearAudio(p.m_audioDevice);
        cursor = target;
        ended = false;
      }
    }
    const int queued = XboxQueuedBytes(p.m_audioDevice) / (2 * sizeof(float));
    if (ended && !queued) break;
    if (paused || ended || queued >= p.m_rate / 16)
    {
      SDL_Delay(5);
      continue;
    }
    const auto frames = drmp3_read_pcm_frames_f32(&mp3, pcm.size() / 2, pcm.data());
    if (!frames)
    {
      ended = true;
#ifdef XODK
      SDL_FlushAudioStream(p.m_audioDevice);
#endif
      continue;
    }
    if (mp3.channels == 1)
      for (size_t i = frames; i-- > 0;)
        pcm[i * 2 + 1] = pcm[i * 2] = pcm[i];
    float peaks[2]{};
    const float gain = p.m_muted ? 0 : p.m_volume.load();
    for (size_t i = 0; i < frames * 2; ++i)
    {
      pcm[i] *= gain;
      peaks[i % 2] = std::max(peaks[i % 2], std::abs(pcm[i]));
    }
    const auto quantize = [](float v) { return static_cast<unsigned>(65535 * std::min(1.0f, v)); };
    levels = quantize(peaks[0]) | (quantize(peaks[1]) << 16);
#ifdef XODK
    if (!SDL_PutAudioStreamData(p.m_audioDevice, pcm.data(), frames * 2 * sizeof(float))) return false;
#else
    if (SDL_QueueAudio(p.m_audioDevice, pcm.data(), frames * 2 * sizeof(float))) return false;
#endif
    cursor += frames;
    CDataCacheCore::GetInstance().SetPlayTimes(0, (cursor - queued) * 1000 / p.m_rate, 0,
                                              static_cast<int64_t>(p.m_duration * 1000));
  }
  levels = 0;
  CLog::Log(LOGINFO, "Xbox MP3 playback finished at PCM frame {}", cursor);
  return true;
}
