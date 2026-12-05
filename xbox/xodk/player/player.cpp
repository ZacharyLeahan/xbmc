// SPDX-License-Identifier: GPL-2.0-or-later
#include "XodkPlayer.h"
#include "XboxMP4.h"
#include "XboxYuy2Pack.h"
#include <xodk/console/storage.hpp>
extern "C" {
#include <libavutil/frame.h>
}
#include <cstring>

FILE* playbackLog{};
bool CXodkPlayer::Init()
{
  if (!SDL_CreateWindowAndRenderer("Kodi XODK",640,480,0,&window,&renderer)) return false;
  texture=SDL_CreateTexture(renderer, SDL_PIXELFORMAT_YUY2,SDL_TEXTUREACCESS_STREAMING,m_width,m_height);
  SDL_AudioSpec spec{SDL_AUDIO_F32,2,m_rate};
  if (m_rate) m_audioDevice=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
  return texture && (!m_rate || m_audioDevice);
}
CXodkPlayer::~CXodkPlayer()
{
  for (auto* pad : pads) if (pad) SDL_CloseGamepad(pad);
  if (m_audioDevice) SDL_DestroyAudioStream(m_audioDevice);
  if (texture) SDL_DestroyTexture(texture);
  if (renderer) SDL_DestroyRenderer(renderer);
  if (window) SDL_DestroyWindow(window);
}
bool CXodkPlayer::Queue(const float* data,unsigned samples)
{
  if (!SDL_PutAudioStreamData(m_audioDevice,data,static_cast<int>(samples*2*sizeof(float)))) return false;
  m_audioSamples+=samples;
  return true;
}
bool CXodkPlayer::Show(AVFrame* frame)
{
  void* pixels=nullptr;
  int pitch=0;
  if (!SDL_LockTexture(texture,nullptr,&pixels,&pitch)) return false;
  XboxVideo::PackYuy2(static_cast<unsigned char*>(pixels),pitch,m_width,m_height,frame->data,frame->linesize);
  SDL_UnlockTexture(texture);
  int w=0,h=0;
  SDL_GetRenderOutputSize(renderer,&w,&h);
  float scale=std::min(float(w)/m_width,float(h)/m_height);
  SDL_FRect dest{(w-scale*m_width)/2,(h-scale*m_height)/2,scale*m_width,scale*m_height};
  SDL_SetRenderDrawColor(renderer,0,0,0,255);
  SDL_RenderClear(renderer);
  if (!SDL_RenderTexture(renderer,texture,nullptr,&dest)) return false;
  SDL_SetRenderDrawColor(renderer,255,255,255,255);
  SDL_RenderDebugTextFormat(renderer,8,8,"Kodi / XODK    %02d:%02d",int(position/60000),int(position/1000%60));
  if (!SDL_RenderPresent(renderer)) return false;
  if (!m_presentedFrames) CLog::Log(LOGINFO,"First displayed video stream timestamp {}",frame->best_effort_timestamp);
  ++m_presentedFrames;
  return true;
}
void CXodkPlayer::Poll()
{
  SDL_Event e;
  while (SDL_PollEvent(&e))
  {
    if (e.type==SDL_EVENT_GAMEPAD_ADDED)
      for (auto& pad : pads)
        if (!pad) { pad=SDL_OpenGamepad(e.gdevice.which); break; }
    if (e.type==SDL_EVENT_GAMEPAD_REMOVED)
      for (auto& pad : pads)
        if (pad && SDL_GetGamepadID(pad)==e.gdevice.which) { SDL_CloseGamepad(pad); pad=nullptr; }
    if (e.type==SDL_EVENT_QUIT) m_bStop=true;
    if (e.type!=SDL_EVENT_GAMEPAD_BUTTON_DOWN) continue;
    switch (e.gbutton.button)
    {
      case SDL_GAMEPAD_BUTTON_SOUTH: m_paused=!m_paused; break;
      case SDL_GAMEPAD_BUTTON_EAST: m_bStop=true; break;
      case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: m_seek=std::min<int64_t>(position+10000,int64_t(m_duration*1000)-100); break;
      case SDL_GAMEPAD_BUTTON_DPAD_LEFT: m_seek=std::max<int64_t>(0,position-10000); break;
    }
  }
}
static int Play()
{
  char path[512]{};
  double start=0;
  auto* config=std::fopen("D:\\movie.txt","rb");
  if (!config) return 1;
  const bool havePath=std::fgets(path,sizeof(path),config)!=nullptr;
  std::fscanf(config,"%lf",&start);
  std::fclose(config);
  path[std::strcspn(path,"\r\n")]=0;
  if (!havePath || !*path) return 1;
  CXodkPlayer host;
  CXboxMP4 player;
  double fps=0;
  if (!player.Open(path,host,fps,false) || !host.Init())
  {
    CLog::Log(LOGERROR,"Open failed: {}",SDL_GetError()); return 1;
  }
  host.m_start=std::clamp(start,0.0,host.m_duration);
  CLog::Log(LOGINFO,"Playback start {} / {} fps",host.m_start,fps);
  bool ok=player.Run(host);
  CLog::Log(LOGINFO,"Finished ok={} position_ms={} decoded={} presented={} {}",ok,host.position,host.m_decodedFrames,host.m_presentedFrames.load(),SDL_GetError());
  if (ok && host.m_bStop)
  {
    if (auto* mark=std::fopen("D:\\bookmark.txt","wb"))
    {
      std::fprintf(mark,"%s\n%.3f\n",path,host.position/1000.0); std::fclose(mark);
    }
  }
  return ok?0:1;
}
int main()
{
  playbackLog=std::fopen("D:\\playback.log","wb");
  CLog::Log(LOGINFO,"Starting Kodi XODK player");
  CLog::Log(LOGINFO,"Mounted drives: {}",xodk::console::storage::MountHardDiskDrives());
  if (!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMEPAD)) return 1;
  int result=Play();
  SDL_Quit();
  if (playbackLog) std::fclose(playbackLog);
  return result;
}
