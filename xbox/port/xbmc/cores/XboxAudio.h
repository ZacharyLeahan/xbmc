// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef XODK
#include <algorithm>
#include <SDL3/SDL.h>

inline void XboxPauseAudio(SDL_AudioStream* stream, bool paused)
{
  if (paused)
    SDL_PauseAudioStreamDevice(stream);
  else
    SDL_ResumeAudioStreamDevice(stream);
}
inline int XboxQueuedBytes(SDL_AudioStream* stream)
{
  return std::max(0, SDL_GetAudioStreamQueued(stream));
}
inline void XboxClearAudio(SDL_AudioStream* stream) { SDL_ClearAudioStream(stream); }
#else
#include <SDL.h>
#define XboxPauseAudio SDL_PauseAudioDevice
#define XboxQueuedBytes SDL_GetQueuedAudioSize
#define XboxClearAudio SDL_ClearQueuedAudio
#endif
