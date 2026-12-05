// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <format>
#include <mutex>
#include <string>

struct AVFrame;
extern FILE* playbackLog;
enum { LOGERROR, LOGINFO, LOGDEBUG };
struct CLog
{
  template<class... T>
  static void Log(int, std::format_string<T...> fmt, T&&... values)
  {
    if (playbackLog)
    {
      auto line = std::format(fmt, std::forward<T>(values)...);
      std::fprintf(playbackLog, "%llu %s\n", static_cast<unsigned long long>(SDL_GetTicks()), line.c_str());
      std::fflush(playbackLog);
    }
  }
};
namespace XFILE
{
class CFile
{
public:
  ~CFile() { if (m_file) std::fclose(m_file); }
  bool Open(const std::string& path) { m_file=std::fopen(path.c_str(),"rb"); return m_file!=nullptr; }
  size_t Read(void* dst,size_t size) { return std::fread(dst,1,size,m_file); }
  int64_t Seek(int64_t n,int origin) { return fseeko(m_file,n,origin)==0 ? ftello(m_file) : -1; }
  int64_t GetLength() { auto old=ftello(m_file); auto size=Seek(0,SEEK_END); Seek(old,SEEK_SET); return size; }
private:
  FILE* m_file{};
};
}
constexpr int PLM_AUDIO_SAMPLES_PER_FRAME=1152;
struct plm_samples_t { unsigned count{}; float interleaved[2*PLM_AUDIO_SAMPLES_PER_FRAME]; };
inline void SDL_PauseAudioDevice(SDL_AudioStream* stream,int paused)
{
  if (paused) SDL_PauseAudioStreamDevice(stream); else SDL_ResumeAudioStreamDevice(stream);
}
inline void SDL_ClearQueuedAudio(SDL_AudioStream* stream) { SDL_ClearAudioStream(stream); }
inline int SDL_GetQueuedAudioSize(SDL_AudioStream* stream) { return SDL_GetAudioStreamQueued(stream); }

class CXodkPlayer
{
public:
  bool Init();
  bool Queue(const float* data,unsigned samples);
  bool Show(AVFrame* frame);
  void Poll();
  void SetPosition(int64_t ms) { position=ms; }
  ~CXodkPlayer();
  XFILE::CFile m_file;
  SDL_AudioStream* m_audioDevice{};
  int m_width{},m_height{},m_rate{};
  double m_duration{},m_start{};
  uint64_t m_audioSamples{},m_decodedFrames{};
  std::atomic<unsigned> m_presentedFrames{};
  std::atomic<int64_t> m_seek{-1};
  bool m_bStop{},m_failed{},m_paused{},m_frameDirty{};
  std::mutex m_frameLock;
  int64_t position{};
private:
  SDL_Window* window{};
  SDL_Renderer* renderer{};
  SDL_Texture* texture{};
  SDL_Gamepad* pads[4]{};
};
