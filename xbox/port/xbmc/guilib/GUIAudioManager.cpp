/*
 *      Copyright (C) 2005-2013 Team XBMC
 *      http://xbmc.org
 *
 *  This Program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This Program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with XBMC; see the file COPYING.  If not, see
 *  <http://www.gnu.org/licenses/>.
 *
 */

#include "GUIAudioManager.h"
#include "GUISound.h"
#include "input/keyboard/Key.h"
#include "input/WindowTranslator.h"
#include "input/actions/Action.h"
#include "input/actions/ActionIDs.h"
#include "input/actions/ActionTranslator.h"
#include "filesystem/Directory.h"
#include "threads/SingleLock.h"
#include "utils/URIUtils.h"
#include "utils/XBMCTinyXML.h"
#include "utils/log.h"
#include "platform/xbox/AudioContext.h"
#include "ServiceBroker.h"

#include <mutex>
#ifdef KODI_XODK_APPLICATION
#include <SDL3/SDL.h>
#include "utils/ComponentContainer.h"
#include "application/ApplicationPlayer.h"
#include "application/ApplicationVolumeHandling.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "filesystem/File.h"

#endif

using namespace std;
using namespace XFILE;

CGUIAudioManager::CGUIAudioManager()
{
  m_actionSound=NULL;
}

CGUIAudioManager::~CGUIAudioManager()
{
#ifdef KODI_XODK_APPLICATION
  Stop();
#endif

}

void CGUIAudioManager::Initialize(int iDevice)
{
  std::unique_lock<CCriticalSection> lock(m_cs);

  if (iDevice==CAudioContext::DEFAULT_DEVICE)
  {
    bool bAudioOnAllSpeakers=false;
    g_audioContext.SetupSpeakerConfig(2, bAudioOnAllSpeakers);
    g_audioContext.SetActiveDevice(CAudioContext::DIRECTSOUND_DEVICE);
  }
}

void CGUIAudioManager::DeInitialize(int iDevice)
{
  if (!(iDevice == CAudioContext::DIRECTSOUND_DEVICE || iDevice == CAudioContext::DEFAULT_DEVICE)) return;

  std::unique_lock<CCriticalSection> lock(m_cs);
  if (m_actionSound) //  Wait for finish when an action sound is playing
    while(m_actionSound->IsPlaying()) {}

  Stop();
}

void CGUIAudioManager::Stop()
{
  std::unique_lock<CCriticalSection> lock(m_cs);
#ifdef KODI_XODK_APPLICATION
  if (m_menuStream)
  {
    SDL_DestroyAudioStream(m_menuStream);
    m_menuStream = nullptr;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }
  m_menuSamples.clear();
#endif
  if (m_actionSound)
  {
    delete m_actionSound;
    m_actionSound=NULL;
  }

  for (windowSoundsMap::iterator it=m_windowSounds.begin();it!=m_windowSounds.end();it++)
  {
    CGUISound* sound=it->second;
    if (sound->IsPlaying())
      sound->Stop();

    delete sound;
  }
  m_windowSounds.clear();

  for (pythonSoundsMap::iterator it1=m_pythonSounds.begin();it1!=m_pythonSounds.end();it1++)
  {
    CGUISound* sound=it1->second;
    if (sound->IsPlaying())
      sound->Stop();

    delete sound;
  }
  m_pythonSounds.clear();
}

// \brief Clear any unused audio buffers
void CGUIAudioManager::FreeUnused()
{
  std::unique_lock<CCriticalSection> lock(m_cs);

  //  Free the sound from the last action
  if (m_actionSound && !m_actionSound->IsPlaying())
  {
    delete m_actionSound;
    m_actionSound=NULL;
  }

  //  Free sounds from windows
  windowSoundsMap::iterator it=m_windowSounds.begin();
  while (it!=m_windowSounds.end())
  {
    CGUISound* sound=it->second;
    if (!sound->IsPlaying())
    {
      delete sound;
      m_windowSounds.erase(it++);
    }
    else ++it;
  }

  // Free sounds from python
  pythonSoundsMap::iterator it1=m_pythonSounds.begin();
  while (it1!=m_pythonSounds.end())
  {
    CGUISound* sound=it1->second;
    if (!sound->IsPlaying())
    {
      delete sound;
      m_pythonSounds.erase(it1++);
    }
    else ++it1;
  }
}

#ifdef KODI_XODK_APPLICATION
void CGUIAudioManager::PlaySkinSound(const std::string& name)
{
  if (!m_bEnabled || name.empty())
    return;
  const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  const int mode = settings->GetInt(CSettings::SETTING_AUDIOOUTPUT_GUISOUNDMODE);
  static bool first = true;
  if (first) { CLog::Log(LOGNOTICE, "First menu sound {} mode {}", name, mode); first = false; }
  if (mode == 0 /* Off */ || (mode == 1 /* Only when playback is idle */ &&
      CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>()->IsPlaying()))
    return;
  const auto volume = CServiceBroker::GetAppComponents().GetComponent<CApplicationVolumeHandling>();
  const float gain = volume->GetVolumeRatio() * settings->GetInt(CSettings::SETTING_AUDIOOUTPUT_GUISOUNDVOLUME) / 100.0f;
  if (volume->IsMuted() || gain <= 0.0f)
    return;

  const SDL_AudioSpec output{SDL_AUDIO_S16, 2, 48000};
  if (!m_menuStream)
  {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
      return;
    m_menuStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &output, nullptr, nullptr);
    if (!m_menuStream)
    {
      CLog::Log(LOGERROR, "Menu audio device: {}", SDL_GetError());
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
      return;
    }
  }
  auto found = m_menuSamples.find(name);
  if (found == m_menuSamples.end())
  {
    std::vector<uint8_t> wav;
    XFILE::CFile file;
    if (file.LoadFile(URIUtils::AddFileToFolder(m_strMediaDir, name), wav) <= 0)
    {
      CLog::Log(LOGERROR, "Missing menu sound {}", name);
      return;
    }
    SDL_AudioSpec format{};
    Uint8* samples = nullptr;
    Uint32 length = 0;
    if (!SDL_LoadWAV_IO(SDL_IOFromConstMem(wav.data(), wav.size()), true, &format, &samples, &length))
      return;
    Uint8* pcm = nullptr;
    int bytes = 0;
    const bool converted = SDL_ConvertAudioSamples(&format, samples, length, &output, &pcm, &bytes);
    SDL_free(samples);
    if (!converted)
      return;
    found = m_menuSamples.emplace(name, std::vector<uint8_t>(pcm, pcm + bytes)).first;
    SDL_free(pcm);
    CLog::Log(LOGNOTICE, "Loaded menu sample {} ({} bytes)", name, bytes);
  }
  SDL_SetAudioStreamGain(m_menuStream, gain);
  SDL_ClearAudioStream(m_menuStream);
  SDL_PutAudioStreamData(m_menuStream, found->second.data(), found->second.size());
  SDL_FlushAudioStream(m_menuStream);
  SDL_ResumeAudioStreamDevice(m_menuStream);
}
#endif

// \brief Play a sound associated with a CAction
void CGUIAudioManager::PlayActionSound(const CAction& action)
{
  // it's not possible to play gui sounds when passthrough is active
  if (g_audioContext.IsPassthroughActive())
    return;

  std::unique_lock<CCriticalSection> lock(m_cs);

  actionSoundMap::iterator it=m_actionSoundMap.find(action.GetID());
  if (it==m_actionSoundMap.end())
    return;

#ifdef KODI_XODK_APPLICATION
  PlaySkinSound(it->second);
  return;
#endif
  if (m_actionSound)
  {
    delete m_actionSound;
    m_actionSound=NULL;
  }

  m_actionSound=new CGUISound();
  if (!m_actionSound->Load(URIUtils::AddFileToFolder(m_strMediaDir, it->second)))
  {
    delete m_actionSound;
    m_actionSound=NULL;
    return;
  }

  m_actionSound->Play();
}

// \brief Play a sound associated with a window and its event
// Events: SOUND_INIT, SOUND_DEINIT
void CGUIAudioManager::PlayWindowSound(int id, WINDOW_SOUND event)
{
  // it's not possible to play gui sounds when passthrough is active
  if (g_audioContext.IsPassthroughActive())
    return;

  std::unique_lock<CCriticalSection> lock(m_cs);

  windowSoundMap::iterator it=m_windowSoundMap.find(id);
  if (it==m_windowSoundMap.end())
    return;

  CWindowSounds sounds=it->second;
  std::string strFile;
  switch (event)
  {
  case SOUND_INIT:
    strFile=sounds.strInitFile;
    break;
  case SOUND_DEINIT:
    strFile=sounds.strDeInitFile;
    break;
  }

  if (strFile.empty())
    return;

  //  One sound buffer for each window
#ifdef KODI_XODK_APPLICATION
  PlaySkinSound(strFile);
  return;
#endif
  windowSoundsMap::iterator itsb=m_windowSounds.find(id);
  if (itsb!=m_windowSounds.end())
  {
    CGUISound* sound=itsb->second;
    if (sound->IsPlaying())
      sound->Stop();
    delete sound;
    m_windowSounds.erase(itsb++);
  }

  CGUISound* sound=new CGUISound();
  if (!sound->Load(URIUtils::AddFileToFolder(m_strMediaDir, strFile)))
  {
    delete sound;
    return;
  }

  m_windowSounds.insert(pair<int, CGUISound*>(id, sound));
  sound->Play();
}

// \brief Play a sound given by filename
void CGUIAudioManager::PlayPythonSound(const std::string& strFileName)
{
  // it's not possible to play gui sounds when passthrough is active
  if (g_audioContext.IsPassthroughActive())
    return;

  std::unique_lock<CCriticalSection> lock(m_cs);

  // If we already loaded the sound, just play it
  pythonSoundsMap::iterator itsb=m_pythonSounds.find(strFileName);
  if (itsb!=m_pythonSounds.end())
  {
    CGUISound* sound=itsb->second;
    if (sound->IsPlaying())
      sound->Stop();

    sound->Play();

    return;
  }

  CGUISound* sound=new CGUISound();
  if (!sound->Load(strFileName))
  {
    delete sound;
    return;
  }

  m_pythonSounds.insert(std::pair<std::string, CGUISound*>(strFileName, sound));
  sound->Play();
}

std::string GetSoundSkinPath()
{
#if 0
  auto setting = static_cast<CSettingString*>(CSettings::GetInstance().GetSetting(CSettings::SETTING_LOOKANDFEEL_SOUNDSKIN));
#endif
#ifdef KODI_XODK_APPLICATION
  const auto value = CServiceBroker::GetSettingsComponent()->GetSettings()->GetString(CSettings::SETTING_LOOKANDFEEL_SOUNDSKIN);
  if (value == "resource.uisounds.kodi")
    return "special://xbmc/addons/resource.uisounds.kodi/resources";
#else
  std::string value = "resource.uisounds.kodi";
#endif
  if (value.empty())
    return "";

#if 0
  ADDON::AddonPtr addon;
  if (!CServiceBroker::GetAddonMgr().GetAddon(value, addon, ADDON::ADDON_RESOURCE_UISOUNDS))
  {
    CLog::Log(LOGNOTICE, "Unknown sounds addon '{}'. Setting default sounds.", value.c_str());
    setting->Reset();
  }
#endif
  return URIUtils::AddFileToFolder("resource://", value);
}


// \brief Load the config file (sounds.xml) for nav sounds
bool CGUIAudioManager::Load()
{
  std::unique_lock<CCriticalSection> lock(m_cs);
#ifdef KODI_XODK_APPLICATION
  m_menuSamples.clear();
#endif
  m_actionSoundMap.clear();
  m_windowSoundMap.clear();

  m_strMediaDir = GetSoundSkinPath();
  if (m_strMediaDir.empty())
    return true;

  Enable(true);
  std::string strSoundsXml = URIUtils::AddFileToFolder(m_strMediaDir, "sounds.xml");

  //  Load our xml file
  CXBMCTinyXML xmlDoc;

  CLog::Log(LOGNOTICE, "Loading {}", strSoundsXml.c_str());

  //  Load the config file
  if (!xmlDoc.LoadFile(strSoundsXml))
  {
    CLog::Log(LOGNOTICE, "{}, Line {}\n{}", strSoundsXml.c_str(), xmlDoc.ErrorRow(), xmlDoc.ErrorDesc());
    return false;
  }

  TiXmlElement* pRoot = xmlDoc.RootElement();
  std::string strValue = pRoot->Value();
  if ( strValue != "sounds")
  {
    CLog::Log(LOGNOTICE, "{} Doesn't contain <sounds>", strSoundsXml.c_str());
    return false;
  }

  //  Load sounds for actions
  TiXmlElement* pActions = pRoot->FirstChildElement("actions");
  if (pActions)
  {
    TiXmlNode* pAction = pActions->FirstChild("action");

    while (pAction)
    {
      TiXmlNode* pIdNode = pAction->FirstChild("name");
      unsigned int id = 0;    // action identity
      if (pIdNode && pIdNode->FirstChild())
      {
        KODI::ACTION::CActionTranslator::TranslateString(pIdNode->FirstChild()->Value(), id);
      }

      TiXmlNode* pFileNode = pAction->FirstChild("file");
      std::string strFile;
      if (pFileNode && pFileNode->FirstChild())
        strFile += pFileNode->FirstChild()->Value();

      if (id > 0 && !strFile.empty())
        m_actionSoundMap.insert(std::pair<int, std::string>(id, strFile));

      pAction = pAction->NextSibling();
    }
  }

  CLog::Log(LOGNOTICE, "Loaded {} menu sound bindings", m_actionSoundMap.size());

  //  Load window specific sounds
  TiXmlElement* pWindows = pRoot->FirstChildElement("windows");
  if (pWindows)
  {
    TiXmlNode* pWindow = pWindows->FirstChild("window");

    while (pWindow)
    {
      int id = 0;

      TiXmlNode* pIdNode = pWindow->FirstChild("name");
      if (pIdNode)
      {
        if (pIdNode->FirstChild())
          id = CWindowTranslator::TranslateWindow(pIdNode->FirstChild()->Value());
      }

      CWindowSounds sounds;
      LoadWindowSound(pWindow, "activate", sounds.strInitFile);
      LoadWindowSound(pWindow, "deactivate", sounds.strDeInitFile);

      if (id > 0)
        m_windowSoundMap.insert(std::pair<int, CWindowSounds>(id, sounds));

      pWindow = pWindow->NextSibling();
    }
  }

  return true;
}

// \brief Load a window node of the config file (sounds.xml)
bool CGUIAudioManager::LoadWindowSound(TiXmlNode* pWindowNode, const std::string& strIdentifier, std::string& strFile)
{
  if (!pWindowNode)
    return false;

  TiXmlNode* pFileNode = pWindowNode->FirstChild(strIdentifier);
  if (pFileNode && pFileNode->FirstChild())
  {
    strFile = pFileNode->FirstChild()->Value();
    return true;
  }

  return false;
}

// \brief Enable/Disable nav sounds
void CGUIAudioManager::Enable(bool bEnable)
{
#if 0
  // Enable/Disable has no effect if nav sounds are turned off
  if (CSettings::GetInstance().GetString("lookandfeel.soundskin")=="OFF")
    bEnable = false;
#endif

  m_bEnabled = bEnable;
  if (bEnable)
    Initialize(CAudioContext::DEFAULT_DEVICE);
  else
    DeInitialize(CAudioContext::DEFAULT_DEVICE);
}

// \brief Sets the volume of all playing sounds
void CGUIAudioManager::SetVolume(int iLevel)
{
  std::unique_lock<CCriticalSection> lock(m_cs);

  if (m_actionSound)
    m_actionSound->SetVolume(iLevel);

  windowSoundsMap::iterator it=m_windowSounds.begin();
  while (it != m_windowSounds.end())
  {
    if (it->second)
      it->second->SetVolume(iLevel);

    ++it;
  }

  pythonSoundsMap::iterator it1=m_pythonSounds.begin();
  while (it1 != m_pythonSounds.end())
  {
    if (it1->second)
      it1->second->SetVolume(iLevel);

    ++it1;
  }
}
