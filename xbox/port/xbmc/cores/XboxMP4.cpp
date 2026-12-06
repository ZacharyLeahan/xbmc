// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxMP4.h"
#ifdef KODI_XODK_PLAYER_PROBE
#include "XodkPlayer.h"
#define XboxPauseAudio SDL_PauseAudioDevice
#define XboxClearAudio SDL_ClearQueuedAudio
#define XboxQueuedBytes SDL_GetQueuedAudioSize
#else
#include "XboxYuy2.h"
#include "NXDKPlayer.h"
#include "cores/DataCacheCore.h"
#include "utils/log.h"
#endif
#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#ifndef KODI_XODK_PLAYER_PROBE
#include "XboxAudio.h"
#ifdef XODK
#include "utils/MemUtils.h"
#endif
#ifndef XODK
#include <pbkit/pbkit.h>
#include <pbgl.h>
#endif
#endif
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#ifndef KODI_XODK_PLAYER_PROBE
#include <libswscale/swscale.h>
#endif
}

namespace
{
int Read(void* file, uint8_t* data, int size)
{
  const auto n = static_cast<XFILE::CFile*>(file)->Read(data, size);
  return n > 0 ? static_cast<int>(n) : (n == 0 ? AVERROR_EOF : AVERROR(EIO));
}
int64_t Seek(void* file, int64_t offset, int origin)
{
  auto& input = *static_cast<XFILE::CFile*>(file);
  if (origin == AVSEEK_SIZE) return input.GetLength();
  const auto pos = input.Seek(offset, origin & ~AVSEEK_FORCE);
  return pos < 0 ? AVERROR(EIO) : pos;
}
bool OpenDecoder(AVStream* stream, AVCodecID id, AVCodecContext*& context)
{
  if (stream->codecpar->codec_id != id) return false;
  const AVCodec* codec = id == AV_CODEC_ID_MP3 ? avcodec_find_decoder_by_name("mp3float") : avcodec_find_decoder(id);
  if (!codec) return false;
  context = avcodec_alloc_context3(codec);
  return context && avcodec_parameters_to_context(context, stream->codecpar) == 0 &&
         avcodec_open2(context, codec, nullptr) == 0;
}
}

void CXboxMP4::ClearPictures()
{
  for (auto* frame : m_pictures) av_frame_free(&frame);
  m_pictures.clear();
}
CXboxMP4::~CXboxMP4()
{
#ifndef XODK
  if (m_previousSwapInterval >= 0) pbgl_set_swap_interval(m_previousSwapInterval);
#endif
  ClearPictures();
  av_frame_free(&m_pending);
#ifndef KODI_XODK_PLAYER_PROBE
  if (m_surface) MmFreeContiguousMemory(m_surface);
  sws_freeContext(m_scale);
#endif
  av_packet_free(&m_packet);
  av_frame_free(&m_frame);
  avcodec_free_context(&m_video);
  avcodec_free_context(&m_audio);
  avformat_close_input(&m_format);
  if (m_io) av_freep(&m_io->buffer);
  avio_context_free(&m_io);
}

bool CXboxMP4::Open(const std::string& path, CXboxPlaybackHost& p, double& fps, bool videoOnly)
{
#ifdef KODI_XODK_PLAYER_PROBE
  const bool opened = p.m_file.Open(path);
#else
  // FFmpeg's AVIO buffer handles read-ahead. Send its 64-bit AVI index offsets
  // directly to the file backend, including offsets beyond 2 GiB.
  const bool opened = p.m_file.Open(path, XFILE::READ_NO_BUFFER);
#endif
  if (!opened) { CLog::Log(LOGERROR, "MP4 could not open {}", path); return false; }
  m_format = avformat_alloc_context();
  m_packet = av_packet_alloc();
  m_frame = av_frame_alloc();
  if (!m_format || !m_packet || !m_frame) return false;
  auto* buffer = static_cast<uint8_t*>(av_malloc(65536));
  if (!buffer) return false;
  m_io = avio_alloc_context(buffer, 65536, 0, &p.m_file, Read, nullptr, Seek);
  if (!m_io) { av_free(buffer); return false; }
  m_format->pb = m_io;
  m_format->flags |= AVFMT_FLAG_CUSTOM_IO;
  CLog::Log(LOGDEBUG, "FFmpeg probing {} ({} bytes)", path, p.m_file.GetLength());
  AVDictionary* options = nullptr;
#if defined(XODK) && !defined(KODI_XODK_PLAYER_PROBE)
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  if (memory.totalPhys < 96 * 1024 * 1024)
    av_dict_set(&options, "compact_mp3_index", "1", 0);
#endif
  const int openStatus = avformat_open_input(&m_format, nullptr, nullptr, &options);
  av_dict_free(&options);
  if (openStatus < 0) { CLog::Log(LOGERROR, "MP4 demux open failed {}", openStatus); return false; }
  CLog::Log(LOGDEBUG, "FFmpeg opened {} streams", m_format->nb_streams);
  m_videoIndex = av_find_best_stream(m_format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
  if (m_videoIndex < 0) { CLog::Log(LOGERROR, "MP4 missing video {}", m_videoIndex); return false; }
  AVStream* video = m_format->streams[m_videoIndex];
  // The MOV demuxer leaves MPEG-4 Part 2 dimensions to the decoder.
  // Probe the first packets before allocating the display surface.
  if ((!video->codecpar->width || !video->codecpar->height) &&
      avformat_find_stream_info(m_format, nullptr) < 0)
  {
    CLog::Log(LOGERROR, "FFmpeg could not probe the movie dimensions");
    return false;
  }
  const auto videoCodec = video->codecpar->codec_id;
  if ((videoCodec != AV_CODEC_ID_H264 && videoCodec != AV_CODEC_ID_MPEG4) ||
      !OpenDecoder(video, videoCodec, m_video)) {
    CLog::Log(LOGERROR, "FFmpeg video decoder unavailable for {}", avcodec_get_name(videoCodec));
    return false;
  }
  fps = av_q2d(video->avg_frame_rate);
  if (!(fps > 0) && video->duration > 0)
    fps = video->nb_frames / (video->duration * av_q2d(video->time_base));
  m_frameRate = fps;
  const auto sampleAspect = av_guess_sample_aspect_ratio(m_format, video, nullptr);
  if (sampleAspect.num > 0 && sampleAspect.den > 0)
    m_pixelAspect = static_cast<float>(av_q2d(sampleAspect));
  p.m_width = m_video->width;
  p.m_height = m_video->height;
  p.m_duration = m_format->duration > 0 ? static_cast<double>(m_format->duration) / AV_TIME_BASE :
                  video->duration * av_q2d(video->time_base);
  CLog::Log(LOGINFO, "MP4 header {}x{} fps={} duration={}", p.m_width, p.m_height, fps, p.m_duration);
  if (p.m_width <= 0 || p.m_width > 1280 || p.m_height <= 0 || p.m_height > 720 ||
      !std::isfinite(fps) || fps <= 0 || fps > 60 || p.m_duration <= 0) return false;
#ifndef XODK
  // NV2A's packed YUV sampler uses limited-range BT.601. Other encodings
  // use the RGB conversion path.
  const auto matrix = m_video->colorspace;
  if (!(p.m_width & 1) && m_video->color_range != AVCOL_RANGE_JPEG &&
      (matrix == AVCOL_SPC_UNSPECIFIED || matrix == AVCOL_SPC_BT470BG || matrix == AVCOL_SPC_SMPTE170M))
  {
    m_width = p.m_width;
    m_height = p.m_height;
    m_pitch = (2 * m_width + 63) & ~63u;
    m_surface = static_cast<unsigned char*>(MmAllocateContiguousMemoryEx(
        m_pitch * m_height, 0, 0x03ffffff, 4096, PAGE_READWRITE | PAGE_WRITECOMBINE));
  }
  CLog::Log(LOGINFO, "MP4 texture path: {}", UsesYuy2() ? "NV2A YUY2" : "RGB");
#endif
  m_audioIndex = videoOnly ? -1 : av_find_best_stream(m_format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
  if (m_audioIndex >= 0) {
    auto* stream = m_format->streams[m_audioIndex];
    const auto audioCodec = stream->codecpar->codec_id;
    if ((audioCodec != AV_CODEC_ID_AAC && audioCodec != AV_CODEC_ID_MP3) ||
        !OpenDecoder(stream, audioCodec, m_audio) ||
        m_audio->ch_layout.nb_channels < 1 || m_audio->ch_layout.nb_channels > 2 ||
        m_audio->sample_rate <= 0) {
      CLog::Log(LOGERROR, "Unsupported FFmpeg audio format for {}", avcodec_get_name(audioCodec));
      return false;
    }
    p.m_rate = m_audio->sample_rate;
  }
  // Block the GUI on vblank instead of spinning on a full flip queue.
  // The decoder needs that CPU time on the single-core Xbox.
#ifndef XODK
  m_previousSwapInterval = pbgl_get_swap_interval();
  if (m_previousSwapInterval == 0) pbgl_set_swap_interval(1);
#endif
  return true;
}

#ifndef KODI_XODK_PLAYER_PROBE
void CXboxMP4::GetStreamInfo(VideoStreamInfo& video, AudioStreamInfo& audio) const
{
  const auto describe = [](const AVStream* stream, StreamInfo& info) {
    info.codecName = avcodec_get_name(stream->codecpar->codec_id);
    info.bitrate = static_cast<int>(std::clamp<int64_t>(stream->codecpar->bit_rate, 0, INT_MAX));
    if (const auto* entry = av_dict_get(stream->metadata, "language", nullptr, 0))
      info.language = entry->value;
    if (const auto* entry = av_dict_get(stream->metadata, "title", nullptr, 0))
      info.name = entry->value;
  };
  if (m_videoIndex >= 0)
    describe(m_format->streams[m_videoIndex], video);
  if (m_audioIndex >= 0)
  {
    describe(m_format->streams[m_audioIndex], audio);
    audio.channels = m_audio->ch_layout.nb_channels;
  }
}
#endif

int CXboxMP4::Decode(CXboxPlaybackHost& p, bool video, const AVPacket* packet, double minimumPts)
{
  auto* codec = video ? m_video : m_audio;
  int rc = avcodec_send_packet(codec, packet);
  if (rc < 0) return rc;
  auto* stream = m_format->streams[video ? m_videoIndex : m_audioIndex];
  while ((rc = avcodec_receive_frame(codec, m_frame)) >= 0) {
    // AVI may omit presentation timestamps for reordered MPEG-4 pictures.
    if (video) {
      if (m_frame->best_effort_timestamp == AV_NOPTS_VALUE)
        m_frame->best_effort_timestamp = m_nextVideoTimestamp;
      m_nextVideoTimestamp = m_frame->best_effort_timestamp +
          std::max<int64_t>(1, std::llrint(1.0 / (m_frameRate * av_q2d(stream->time_base))));
    }
    const double pts = m_frame->best_effort_timestamp == AV_NOPTS_VALUE ? minimumPts :
        m_frame->best_effort_timestamp * av_q2d(stream->time_base);
    if (pts >= minimumPts) {
      if (video) {
        if (m_frame->width != p.m_width || m_frame->height != p.m_height ||
            m_frame->format != AV_PIX_FMT_YUV420P) return AVERROR(EINVAL);
        auto* copy = av_frame_clone(m_frame);
        if (!copy) return AVERROR(ENOMEM);
        m_pictures.push_back(copy);
        ++p.m_decodedFrames;
        if (m_pictures.size() > m_pictureLimit) {
          av_frame_free(&m_pictures.front());
          m_pictures.pop_front();
          ++m_overflowPictures;
        }
      } else {
        const int channels = m_frame->ch_layout.nb_channels;
        if (m_frame->format != AV_SAMPLE_FMT_FLTP || channels < 1 || channels > 2 ||
            m_frame->nb_samples > PLM_AUDIO_SAMPLES_PER_FRAME) return AVERROR(EINVAL);
        plm_samples_t samples{};
        samples.count = m_frame->nb_samples;
        const auto* left = reinterpret_cast<const float*>(m_frame->extended_data[0]);
        const auto* right = channels == 2 ? reinterpret_cast<const float*>(m_frame->extended_data[1]) : left;
        for (unsigned i = 0; i < samples.count; ++i)
        {
          samples.interleaved[2*i] = left[i];
          samples.interleaved[2*i+1] = right[i];
        }
        #ifdef KODI_XODK_PLAYER_PROBE
        if (!p.Queue(samples.interleaved, samples.count)) return AVERROR(EIO);
#else
        CNXDKPlayer::AudioFrame(nullptr, &samples, &p);
#endif
      }
    }
    av_frame_unref(m_frame);
  }
  return rc == AVERROR(EAGAIN) || rc == AVERROR_EOF ? 0 : rc;
}

bool CXboxMP4::Present(CXboxPlaybackHost& p, double seconds)
{
  const double unit = av_q2d(m_format->streams[m_videoIndex]->time_base);
  if (m_pictures.empty() || m_pictures.front()->best_effort_timestamp * unit > seconds)
    return true;
#ifdef KODI_XODK_PLAYER_PROBE
  AVFrame* frame = m_pictures.front();
  m_pictures.pop_front();
  bool shown = p.Show(frame);
  av_frame_free(&frame);
  return shown;
#else
#ifndef XODK
  if (UsesYuy2())
#endif
  {
    std::lock_guard<std::mutex> lock(p.m_frameLock);
    // The audio device advances in blocks. Two pictures can become due in a
    // single worker iteration even though the display can still show both.
    const double oldest = seconds - std::max(0.125, 2.0 / m_frameRate);
    if (m_pending && m_pending->best_effort_timestamp * unit >= oldest)
    {
      ++m_busyHandoffs;
      return true;
    }
    if (m_pending)
    {
      ++m_latePictures;
      av_frame_free(&m_pending);
    }
    while (m_pictures.size() > 1 && m_pictures[1]->best_effort_timestamp * unit < oldest)
    {
      av_frame_free(&m_pictures.front());
      m_pictures.pop_front();
      ++m_latePictures;
    }
    m_pending = m_pictures.front();
    m_pictures.pop_front();
    p.m_frameReady = p.m_frameDirty = true;
    return true;
  }
#ifndef XODK
  AVFrame* latest = nullptr;
  while (!m_pictures.empty() && m_pictures.front()->best_effort_timestamp * unit <= seconds) {
    av_frame_free(&latest);
    latest = m_pictures.front();
    m_pictures.pop_front();
  }
  if (!latest) return true;
  if (!m_scale)
  {
    m_scale = sws_getContext(p.m_width, p.m_height, AV_PIX_FMT_YUV420P,
                             p.m_imageWidth, p.m_imageHeight, AV_PIX_FMT_RGBA, SWS_POINT,
                             nullptr, nullptr, nullptr);
    if (m_scale)
    {
      const auto matrix = latest->colorspace == AVCOL_SPC_BT709 ? SWS_CS_ITU709 : SWS_CS_DEFAULT;
      const auto* coefficients = sws_getCoefficients(matrix);
      sws_setColorspaceDetails(m_scale, coefficients, latest->color_range == AVCOL_RANGE_JPEG,
                               coefficients, 1, 0, 1 << 16, 1 << 16);
    }
  }
  std::lock_guard<std::mutex> lock(p.m_frameLock);
  uint8_t* dst[4] = {p.m_pixels.data()};
  int strides[4] = {p.m_imageWidth * 4};
  bool ok = m_scale && sws_scale(m_scale, latest->data, latest->linesize, 0, p.m_height,
                                  dst, strides) == p.m_imageHeight;
  av_frame_free(&latest);
  if (ok) p.m_frameReady = p.m_frameDirty = true;
  return ok;
#endif
#endif
}

#ifndef KODI_XODK_PLAYER_PROBE
#ifdef XODK
bool CXboxMP4::DrawPlanar(float x, float y, float width, float height, unsigned alpha)
{
  XboxPlanarPicture picture{};
  if (m_pending)
  {
    std::copy_n(m_pending->data, 3, picture.data);
    std::copy_n(m_pending->linesize, 3, picture.linesize);
    picture.width = m_pending->width;
    picture.height = m_pending->height;
    picture.fullRange = m_pending->color_range == AVCOL_RANGE_JPEG;
    picture.bt709 = m_pending->colorspace == AVCOL_SPC_BT709;
  }
  const bool ok = m_planar.Draw(m_pending ? &picture : nullptr, x, y, width, height, alpha);
  if (ok && m_pending && m_firstFrameAfterSeek >= 0)
  {
    const auto pts = av_rescale_q(m_pending->best_effort_timestamp,
                                  m_format->streams[m_videoIndex]->time_base, AVRational{1, 1000});
    CLog::Log(LOGDEBUG, "Xbox movie seek requested {}ms, first drawn picture {}ms", m_firstFrameAfterSeek, pts);
    m_firstFrameAfterSeek = -1;
  }
  av_frame_free(&m_pending);
  return ok;
}
#endif
void CXboxMP4::UploadYuy2()
{
  if (!m_pending) return;
  XboxVideo::PackYuy2(m_surface, m_pitch, m_width, m_height, m_pending->data, m_pending->linesize);
  av_frame_free(&m_pending);
}
void CXboxMP4::BindYuy2() const { XboxVideo::BindYuy2(m_surface, m_pitch, m_width, m_height); }

#endif

bool CXboxMP4::Run(CXboxPlaybackHost& p)
{
  using Clock = std::chrono::steady_clock;
  auto began = Clock::now();
  double start = 0;
  bool eof = false, running = false, paused = false;
  unsigned underruns = 0;
  bool emptyBefore = false;
  std::chrono::steady_clock::duration videoTime{}, audioTime{}, presentTime{};

  unsigned prebuffer = p.m_rate / 8;
  unsigned highWater = p.m_rate / 4;
#if defined(XODK) && !defined(KODI_XODK_PLAYER_PROBE)
  if (m_audio)
  {
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    // Reserve half the currently available memory for Kodi, the codec and GPU.
    // Budget for aligned YUV420 planes with an extra row of macroblocks.
    const unsigned stride = (p.m_width + 127) & ~63u;
    const unsigned height = (p.m_height + 63) & ~31u;
    const unsigned frameBytes = stride * height * 3 / 2;
    if (memory.totalPhys < 96 * 1024 * 1024 && memory.availPhys < 8 * 1024 * 1024)
    {
      // Keep space for the renderer, reference frames and audio while the
      // library window is handing off the screen to the player.
      const auto limit = std::clamp<uint64_t>(memory.availPhys / 2 / frameBytes, 3, m_pictureLimit);
      m_pictureLimit = static_cast<unsigned>(limit);
      const auto audioLimit = static_cast<unsigned>(p.m_rate * (m_pictureLimit - 1) / m_frameRate);
      highWater = std::min(highWater, audioLimit);
      prebuffer = std::min(prebuffer, highWater);
    }
    else if (p.m_width >= 960 && memory.totalPhys >= 96 * 1024 * 1024)
    {
      const auto limit = std::min<uint64_t>(32, memory.availPhys / 2 / frameBytes);
      if (limit > m_pictureLimit)
      {
        m_pictureLimit = static_cast<unsigned>(limit);
        // The audio device rejects queues over one second. Leave room for a packet.
        const double seconds = std::min(0.9, (m_pictureLimit - 4) / m_frameRate);
        highWater = std::max(highWater, static_cast<unsigned>(p.m_rate * seconds));
        prebuffer = highWater * 9 / 10;
      }
    }
    CLog::Log(LOGDEBUG, "MP4 buffer: {} pictures, {} startup samples, {} high water",
              m_pictureLimit, prebuffer, highWater);
  }
#endif
  auto lastProgress = began;
  double lastMedia = -1;
  // The audio device supplies the master clock while it has samples. A video
  // stream can legally continue for seconds after the final audio packet.
  const AVStream* audioStream = m_audio ? m_format->streams[m_audioIndex] : nullptr;
  const double audioEnd = audioStream && audioStream->duration > 0
      ? ((audioStream->start_time == AV_NOPTS_VALUE ? 0 : audioStream->start_time) +
         audioStream->duration) * av_q2d(audioStream->time_base)
      : -1;
  bool videoTail = false;
  double tailPosition = 0;
  auto tailStart = began;
#ifndef KODI_XODK_PLAYER_PROBE
  auto finalHandoff = Clock::time_point{};
#endif
  if (p.m_start > 0) p.m_seek = static_cast<int64_t>(p.m_start * 1000);
  bool seekPictureNeeded = false;
  const auto readPacket = [&]() {
    int rc = av_read_frame(m_format, m_packet);
    if (rc == AVERROR_EOF) {
      rc = Decode(p, true, nullptr, start);
      if (!rc && m_audio) rc = Decode(p, false, nullptr, start);
      eof = true;
    } else if (rc >= 0) {
      const auto beforeDecode = Clock::now();
      if (m_packet->stream_index == m_videoIndex) {
        rc = Decode(p, true, m_packet, start);
        videoTime += Clock::now() - beforeDecode;
      } else if (m_packet->stream_index == m_audioIndex) {
        rc = Decode(p, false, m_packet, start);
        audioTime += Clock::now() - beforeDecode;
      }
      av_packet_unref(m_packet);
    }
    if (rc < 0) { CLog::Log(LOGERROR, "MP4 decoder error {}", rc); return false; }
    return true;
  };
  auto report = began;
  while (!p.m_bStop && !p.m_failed) {
#ifdef KODI_XODK_PLAYER_PROBE
    p.Poll();
#endif
    const auto requested = p.m_seek.exchange(-1);
    if (requested >= 0) {
      if (av_seek_frame(m_format, -1, requested * 1000, AVSEEK_FLAG_BACKWARD) < 0) return false;
      ClearPictures();
      seekPictureNeeded = true;
      {
        std::lock_guard<std::mutex> lock(p.m_frameLock);
        av_frame_free(&m_pending);
        p.m_frameDirty = false;
#if defined(XODK) && !defined(KODI_XODK_PLAYER_PROBE)
        m_firstFrameAfterSeek = requested;
#endif
      }
      avcodec_flush_buffers(m_video);
      if (m_audio) {
        avcodec_flush_buffers(m_audio);
        XboxPauseAudio(p.m_audioDevice, 1);
        XboxClearAudio(p.m_audioDevice);
      }
      p.m_audioSamples = 0;
      start = requested / 1000.0;
      m_nextVideoTimestamp = std::llrint(start / av_q2d(m_format->streams[m_videoIndex]->time_base));
      lastMedia = -1;
      videoTail = false;
#ifndef KODI_XODK_PLAYER_PROBE
      finalHandoff = {};
#endif
      eof = running = false;
      began = Clock::now();
#ifdef KODI_XODK_PLAYER_PROBE
      p.SetPosition(requested);
#else
      auto& cache = CDataCacheCore::GetInstance();
      const auto offset = requested - cache.GetPlayTime();
      cache.SetPlayTimes(0, requested, 0, p.m_duration * 1000);
      cache.SeekFinished(offset);
      p.m_callback.OnPlayBackSeek(requested, offset);
#endif
    }
    if (p.m_paused) {
      if (!paused && m_audio) XboxPauseAudio(p.m_audioDevice, 1);
      paused = true;
      // A seek while paused still needs one new picture. Keep the audio
      // device paused and retain decoded samples for a seamless restart.
      if (seekPictureNeeded && m_pictures.empty() && !eof)
      {
        if (!readPacket()) return false;
        continue;
      }
      if (seekPictureNeeded && !m_pictures.empty())
      {
        const double pts = m_pictures.front()->best_effort_timestamp *
                           av_q2d(m_format->streams[m_videoIndex]->time_base);
        if (!Present(p, pts)) return false;
      }
      seekPictureNeeded = false;
      const auto before = Clock::now();
      SDL_Delay(5);
      const auto delay = Clock::now() - before;
      began += delay;
      tailStart += delay;
#ifndef KODI_XODK_PLAYER_PROBE
      if (finalHandoff != Clock::time_point{})
        finalHandoff += delay;
#endif
      lastProgress = Clock::now();
      continue;
    }
    if (paused && m_audio && running) XboxPauseAudio(p.m_audioDevice, 0);
    paused = false;
    const unsigned queued = m_audio ? XboxQueuedBytes(p.m_audioDevice)/8 : 0;
    if (!running && (!m_audio || queued >= prebuffer || eof)) {
      if (m_audio) XboxPauseAudio(p.m_audioDevice, 0);
      running = true;
      began = Clock::now();
    }
    const double submittedEnd = m_audio ? start + p.m_audioSamples / static_cast<double>(p.m_rate) : start;
    const bool allAudioSubmitted = audioEnd >= 0 && submittedEnd + 0.001 >= audioEnd;
    const bool empty = running && m_audio && queued == 0 && !eof && !allAudioSubmitted;
    if (empty && !emptyBefore) ++underruns;
    emptyBefore = empty;
    double now = start;
    if (running) {
      now += m_audio ? (p.m_audioSamples - queued) / static_cast<double>(p.m_rate)
                     : std::chrono::duration<double>(Clock::now()-began).count();
      if (m_audio && !queued && !videoTail &&
          (allAudioSubmitted || eof || m_pictures.size() >= m_pictureLimit))
      {
        tailPosition = now;
        tailStart = Clock::now();
        videoTail = true;
      }
      if (queued)
        videoTail = false;
      if (videoTail)
        now = tailPosition + std::chrono::duration<double>(Clock::now() - tailStart).count();
      // A sparse interleave can deliver another audio packet after the
      // bounded video queue filled. Let the device catch up without rewinding.
      now = std::max(lastMedia, now);
      if (now != lastMedia) lastProgress = Clock::now();
      else if (Clock::now() - lastProgress > std::chrono::seconds(4)) {
        CLog::Log(LOGERROR, "MP4 playback clock stalled at {}ms with {} queued samples",
                  int64_t(now*1000), queued);
        return false;
      }
      lastMedia = now;
      const auto beforePresent = Clock::now();
      const auto queuedPictures = m_pictures.size();
      if (!Present(p, now)) return false;
      if (m_pictures.size() < queuedPictures)
        seekPictureNeeded = false;
      presentTime += Clock::now() - beforePresent;
#ifdef KODI_XODK_PLAYER_PROBE
      p.SetPosition(static_cast<int64_t>(now*1000));
#else
      CDataCacheCore::GetInstance().SetPlayTimes(0, now*1000, 0, p.m_duration*1000);
#endif
    }
    bool finished = eof && !queued && m_pictures.empty();
#ifndef KODI_XODK_PLAYER_PROBE
    if (finished)
    {
      std::lock_guard<std::mutex> lock(p.m_frameLock);
      finished = !m_pending;
      if (!finished)
      {
        if (finalHandoff == Clock::time_point{})
          finalHandoff = Clock::now();
        else if (Clock::now() - finalHandoff > std::chrono::seconds(4))
        {
          CLog::Log(LOGERROR, "MP4 renderer did not consume the final picture");
          return false;
        }
      }
    }
#endif
    if (Clock::now()-report >= std::chrono::seconds(5) || finished) {
      CLog::Log(LOGINFO, "MP4 wall={}ms media={}ms decoded={} presented={} samples={} underruns={}",
                std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-began).count(),
                int64_t(now*1000), p.m_decodedFrames, p.m_presentedFrames.load(), p.m_audioSamples, underruns);
      CLog::Log(LOGDEBUG, "MP4 cumulative worker time: video {}ms audio {}ms presentation {}ms",
                std::chrono::duration_cast<std::chrono::milliseconds>(videoTime).count(),
                std::chrono::duration_cast<std::chrono::milliseconds>(audioTime).count(),
                std::chrono::duration_cast<std::chrono::milliseconds>(presentTime).count());
      CLog::Log(LOGDEBUG, "MP4 pending handoffs deferred={} late pictures={} buffer drops={} queued={}",
                m_busyHandoffs, m_latePictures, m_overflowPictures, m_pictures.size());
      report = Clock::now();
    }
    if (finished) break;
    if (running && (allAudioSubmitted || videoTail) && m_pictures.size() >= m_pictureLimit)
    {
      SDL_Delay(1);
      continue;
    }
    if (eof || (m_audio ? queued > highWater :
                         !m_pictures.empty() && running)) { SDL_Delay(1); continue; }
    if (!readPacket()) return false;
  }
  return !p.m_failed;
}
