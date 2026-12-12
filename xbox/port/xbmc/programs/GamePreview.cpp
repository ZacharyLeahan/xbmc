// SPDX-License-Identifier: GPL-2.0-or-later
#include "GamePreview.h"

#include "FileItem.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "ServiceBroker.h"
#include "filesystem/File.h"
#include "guilib/GUITexture.h"
#include "guilib/Texture.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "windowing/WinSystem.h"
#include "windowing/GraphicContext.h"
#include "utils/log.h"
#include <algorithm>
#include <cmath>
#include <thread>
#include <utility>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

namespace
{
using Clock = std::chrono::steady_clock;
constexpr unsigned width = 256, height = 192;

std::vector<std::string> Candidates(const CFileItem& item)
{
  std::vector<std::string> paths;
  auto add = [&](std::string path) {
    StringUtils::Replace(path, '/', '\\');
    if (URIUtils::IsDOSPath(path) && std::find(paths.begin(), paths.end(), path) == paths.end())
      paths.push_back(std::move(path));
  };
  auto indexed = [&](const std::string& game, const std::string& trailer) {
    const auto dir = URIUtils::GetDirectory(game);
    if (!trailer.empty())
      add(URIUtils::IsDOSPath(trailer) ? trailer : URIUtils::AddFileToFolder(dir, trailer));
  };
  auto sources = [&](const std::string& game, const std::string& emulator) {
    const auto dir = URIUtils::GetDirectory(game);
    if (URIUtils::HasExtension(game, ".xbe"))
    {
      for (const char* ext : {".mp4", ".xmv", ".wmv", ".avi", ".mpg"})
        add(URIUtils::AddFileToFolder(dir, std::string("_resources\\media\\preview") + ext));
    }
    else if (!emulator.empty())
    {
      auto stem = URIUtils::GetFileName(game);
      stem.resize(stem.size() - URIUtils::GetExtension(stem).size());
      const auto base = URIUtils::GetDirectory(emulator);
      if (StringUtils::StartsWithNoCase(stem, "NES_"))
        add(URIUtils::AddFileToFolder(base, "videos\\NES\\" + stem + ".xmv"));
      for (const char* folder : {"videos", "artwork\\movies", "artwork\\videos"})
        for (const char* ext : {".xmv", ".wmv", ".mp4", ".avi"})
          add(URIUtils::AddFileToFolder(URIUtils::AddFileToFolder(base, folder), stem + ext));
    }
  };
  const auto& others = item.GetProperty("game.other");
  indexed(item.GetPath(), item.GetProperty("game.preview").asString());
  for (unsigned i = 0; i < others.size(); ++i)
    indexed(others[i]["path"].asString(), others[i]["preview"].asString());
  sources(item.GetPath(), item.GetProperty("snes.emulator").asString());
  for (unsigned i = 0; i < others.size(); ++i)
    sources(others[i]["path"].asString(), others[i]["emulator"].asString());
  // Emustation keeps videos next to the boxart collection, with the same
  // filename. The artwork index has already resolved region and title aliases.
  auto box = item.GetArt("boxfront");
  const auto marker = StringUtils::ToLower(std::as_const(box)).rfind("\\boxart\\");
  if (marker != std::string::npos && URIUtils::IsDOSPath(box))
  {
    box.replace(marker, 8, "\\videos\\");
    for (const char* ext : {".xmv", ".mp4", ".wmv", ".avi"})
      add(URIUtils::ReplaceExtension(box, ext));
  }
  return paths;
}

int Read(void* opaque, uint8_t* data, int size)
{
  const auto n = static_cast<XFILE::CFile*>(opaque)->Read(data, size);
  return n > 0 ? static_cast<int>(n) : n == 0 ? AVERROR_EOF : AVERROR(EIO);
}
int64_t Seek(void* opaque, int64_t offset, int origin)
{
  auto& file = *static_cast<XFILE::CFile*>(opaque);
  if (origin == AVSEEK_SIZE) return file.GetLength();
  return file.Seek(offset, origin & ~AVSEEK_FORCE);
}

struct Decoder
{
  XFILE::CFile file;
  AVIOContext* io{};
  AVFormatContext* format{};
  AVCodecContext* codec{};
  AVPacket* packet{};
  AVFrame* frame{};
  SwsContext* scaler{};
  ~Decoder()
  {
    sws_freeContext(scaler);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    avformat_close_input(&format);
    if (io) av_freep(&io->buffer);
    avio_context_free(&io);
  }
};
}

std::vector<std::string> CGamePreview::CandidatePaths(const CFileItem& item)
{
  return Candidates(item);
}

bool CGamePreview::CanDecode(const std::string& path)
{
  auto frames = std::make_shared<Frames>();
  Decode({path}, frames, true);
  return frames->serial != 0;
}

CGamePreview::CGamePreview() = default;
CGamePreview::~CGamePreview() { Clear(); }

void CGamePreview::Clear()
{
  if (m_frames) m_frames->cancel = true;
  m_frames.reset();
  m_texture.reset();
  m_path.clear();
  m_serial = 0;
}

void CGamePreview::Focus(const CFileItem* item, bool immediate)
{
  if (!item || item->GetPath() != m_path)
  {
    Clear();
    if (!item) return;
    m_path = item->GetPath();
    m_since = Clock::now();
  }
  if (m_frames && m_frames->ended)
    m_texture.reset();
  if (!m_frames && (immediate || Clock::now() - m_since >= std::chrono::milliseconds(1200)))
  {
    if (m_worker.valid() && m_worker.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
      return;
    m_frames = std::make_shared<Frames>();
    // Keep the active preview independent of the library thumbnail job queue.
    std::vector<std::string> versions{m_path};
    const auto& others = item->GetProperty("game.other");
    for (unsigned i = 0; i < others.size(); ++i)
      versions.push_back(others[i]["path"].asString());
    m_worker = std::async(
        std::launch::async,
        [paths = Candidates(*item), versions = std::move(versions), frames = m_frames]() mutable
        {
          const auto choices = ReadPreviewChoices(versions);
          for (auto it = versions.rbegin(); it != versions.rend(); ++it)
          {
            const auto choice = choices.find(StringUtils::ToLower(std::as_const(*it)));
            if (choice != choices.end())
              paths.insert(paths.begin(), choice->second);
          }
          Decode(paths, frames);
          for (const auto& game : versions)
          {
            if (frames->cancel || frames->serial != 0)
              break;
            if (!URIUtils::HasExtension(game, ".xbe"))
              continue;
            const auto shared = FindEmustationXboxPreview(game);
            if (!shared.empty() && std::find(paths.begin(), paths.end(), shared) == paths.end())
              Decode({shared}, frames);
          }
          // The wall returns to cover art at EOF. Drop the last CPU frame even
          // if focus stays on this tile or the finished future is kept alive.
          std::lock_guard<std::mutex> lock(frames->mutex);
          std::vector<uint8_t>().swap(frames->pixels);
          frames->ended = true;
        });
  }
}

void CGamePreview::Decode(const std::vector<std::string>& paths, const std::shared_ptr<Frames>& frames, bool probe)
{
  for (const auto& path : paths)
  {
    if (frames->cancel) return;
    Decoder d;
    if (!d.file.Open(path, XFILE::READ_NO_BUFFER)) continue;
    auto* buffer = static_cast<uint8_t*>(av_malloc(32768));
    if (!buffer) return;
    d.io = avio_alloc_context(buffer, 32768, 0, &d.file, Read, nullptr, Seek);
    if (!d.io) { av_free(buffer); return; }
    d.format = avformat_alloc_context();
    if (!d.format) return;
    d.format->pb = d.io;
    d.format->flags |= AVFMT_FLAG_CUSTOM_IO;
    d.format->probesize = 512 * 1024;
    d.format->max_analyze_duration = AV_TIME_BASE;
    d.format->interrupt_callback = {[](void* p) -> int { return static_cast<Frames*>(p)->cancel.load(); }, frames.get()};
    if (avformat_open_input(&d.format, nullptr, nullptr, nullptr) < 0) continue;
    d.packet = av_packet_alloc();
    if (!d.packet) return;
    // XMV declares its streams and WMV2 initialization data in its first packet.
    bool pendingPacket = std::string(d.format->iformat->name) == "xmv";
    if (pendingPacket)
    {
      if (av_read_frame(d.format, d.packet) < 0) continue;
    }
    else if (avformat_find_stream_info(d.format, nullptr) < 0) continue;
    const AVCodec* decoder{};
    const int video = av_find_best_stream(d.format, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (video < 0 || !decoder) continue;
    auto* stream = d.format->streams[video];
    d.codec = avcodec_alloc_context3(decoder);
    if (!d.codec || avcodec_parameters_to_context(d.codec, stream->codecpar) < 0) continue;
    d.codec->thread_count = 1;
    d.codec->max_pixels = 1920 * 1080;
    if (avcodec_open2(d.codec, decoder, nullptr) < 0) continue;
    if (!probe) CLog::Log(LOGNOTICE, "Games preview opened {}", path);
    d.frame = av_frame_alloc();
    if (!d.frame) return;
    const double fps = av_q2d(av_guess_frame_rate(d.format, stream, nullptr));
    const double step = std::isfinite(fps) && fps >= 1 && fps <= 120 ? 1.0 / fps : 1.0 / 30;
    double last = -step, first = NAN, lastShown = -1;
    Clock::time_point start;
    std::vector<uint8_t> pixels(probe ? 0 : width * height * 4);
    bool eof = false;
    while (!frames->cancel)
    {
      const int result = avcodec_receive_frame(d.codec, d.frame);
      if (result == AVERROR(EAGAIN) && !eof)
      {
        int status = pendingPacket ? 0 : av_read_frame(d.format, d.packet);
        pendingPacket = false;
        if (status < 0)
        {
          eof = true;
          avcodec_send_packet(d.codec, nullptr);
        }
        else
        {
          if (d.packet->stream_index == video) status = avcodec_send_packet(d.codec, d.packet);
          av_packet_unref(d.packet);
          if (status < 0) break;
        }
        continue;
      }
      if (result < 0) break;
      if (probe) { ++frames->serial; return; }
      auto pts = d.frame->best_effort_timestamp;
      double t = last + step;
      if (pts != AV_NOPTS_VALUE)
      {
        const double seconds = pts * av_q2d(stream->time_base);
        if (!std::isfinite(first)) first = seconds - t;
        const double relative = seconds - first;
        if (relative >= last && relative < t + 2) t = relative;
      }
      last = t;
      if (t - lastShown < 1.0 / 16) continue;
      if (lastShown < 0) start = Clock::now();
      const auto due = start + std::chrono::milliseconds(static_cast<int64_t>(t * 1000));
      while (!frames->cancel && Clock::now() < due)
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
      if (frames->cancel) return;
      if (lastShown >= 0 && Clock::now() - due > std::chrono::milliseconds(150)) continue;
      auto* f = d.frame;
      d.scaler = sws_getCachedContext(d.scaler, f->width, f->height, static_cast<AVPixelFormat>(f->format),
                                      width, height, AV_PIX_FMT_BGRA, SWS_FAST_BILINEAR, nullptr, nullptr, nullptr);
      if (!d.scaler) return;
      uint8_t* dest[] = {pixels.data(), nullptr, nullptr, nullptr};
      int pitch[] = {width * 4, 0, 0, 0};
      if (sws_scale(d.scaler, f->data, f->linesize, 0, f->height, dest, pitch) != static_cast<int>(height)) return;
      const auto sar = av_guess_sample_aspect_ratio(d.format, stream, f);
      std::lock_guard<std::mutex> lock(frames->mutex);
      frames->aspect = float(f->width) / f->height * (sar.num > 0 && sar.den > 0 ? av_q2d(sar) : 1);
      frames->pixels.swap(pixels);
      if (pixels.empty()) pixels.resize(width * height * 4);
      ++frames->serial;
      if (frames->serial == 1) CLog::Log(LOGNOTICE, "Games preview decoded {}", path);
      lastShown = t;
    }
    if (lastShown >= 0) return;
  }
}

bool CGamePreview::Draw(const std::string& path, const CRect& bounds)
{
  if (!m_frames || path != m_path) return false;
  {
    std::lock_guard<std::mutex> lock(m_frames->mutex);
    if (m_frames->ended) return false;
    if (m_frames->serial != m_serial)
    {
      if (!m_texture) m_texture = CTexture::CreateTexture();
      if (!m_texture || !m_texture->LoadFromMemory(width, height, width * 4, XB_FMT_A8R8G8B8, false,
                                                   m_frames->pixels.data())) return false;
      if (!m_serial) CLog::Log(LOGNOTICE, "Games preview rendering {}", path);
      m_serial = m_frames->serial;
      m_aspect = m_frames->aspect;
    }
  }
  if (!m_serial) return false;
  float w = std::min(bounds.Width(), bounds.Height() * m_aspect);
  float h = w / m_aspect;
  float x = bounds.x1 + (bounds.Width() - w) / 2, y = bounds.y1 + (bounds.Height() - h) / 2;
  CRect uv(0, 0, float(width) / m_texture->GetTextureWidth(), float(height) / m_texture->GetTextureHeight());
  const auto& gfx = CServiceBroker::GetWinSystem()->GetGfxContext();
  auto screen = [&](const CRect& r) {
    return CRect(gfx.ScaleFinalXCoord(r.x1,r.y1), gfx.ScaleFinalYCoord(r.x1,r.y1),
                 gfx.ScaleFinalXCoord(r.x2,r.y2), gfx.ScaleFinalYCoord(r.x2,r.y2));
  };
  CGUITexture::DrawQuad(screen(bounds), 0xff000000);
  CGUITexture::DrawQuad(screen(CRect(x,y,x+w,y+h)), 0xffffffff, m_texture.get(), &uv);
  return true;
}
