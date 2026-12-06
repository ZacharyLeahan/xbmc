// SPDX-License-Identifier: GPL-2.0-or-later
#include "NXDKPlayer.h"

#include "FileItem.h"
#include "ServiceBroker.h"
#include "Util.h"
#include "cores/DataCacheCore.h"
#include "cores/IPlayerCallback.h"
#include "cores/VideoPlayer/Interface/StreamInfo.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/WindowIDs.h"
#include "utils/CharsetConverter.h"
#include "utils/MemUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/log.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <windows.h>

namespace
{
bool ReadTrack(const std::string& path, CXboxSubRip& track)
{
  XFILE::CFile file;
  if (!URIUtils::HasExtension(path, ".srt") || !file.Open(path))
    return false;
  const int64_t length = file.GetLength();
  if (length <= 0 || length > 2 * 1024 * 1024)
    return false;
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  // The text, converted bytes and cue index can coexist during a switch.
  // Leave the bulk of the remaining pages to the playing movie.
  if (memory.availPhys && static_cast<uint64_t>(length) > memory.availPhys / 8)
    return false;
  std::string bytes(static_cast<size_t>(length), '\0');
  size_t used = 0;
  while (used < bytes.size())
  {
    const auto count = file.Read(bytes.data() + used, bytes.size() - used);
    if (count <= 0)
      return false;
    used += count;
  }
  if (bytes.compare(0, 2, "\xff\xfe") == 0 && bytes.size() % 2 == 0)
  {
    std::u16string utf16((bytes.size() - 2) / 2, u'\0');
    std::memcpy(utf16.data(), bytes.data() + 2, bytes.size() - 2);
    CCharsetConverter::utf16LEtoUTF8(utf16, bytes);
  }
  return track.Load(bytes);
}
}

void CNXDKPlayer::OpenSubtitles(const std::string& movie)
{
  const auto folder = URIUtils::GetDirectory(movie);
  auto prefix = URIUtils::GetFileName(movie);
  URIUtils::RemoveExtension(prefix);
  prefix += ".";
  std::vector<std::string> paths;
  WIN32_FIND_DATA entry{};
  const auto search = FindFirstFileA(URIUtils::AddFileToFolder(folder, "*").c_str(), &entry);
  if (search != INVALID_HANDLE_VALUE)
  {
    do
    {
      const std::string name(entry.cFileName);
      if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
          StringUtils::StartsWithNoCase(name, prefix) && URIUtils::HasExtension(name, ".srt"))
        paths.push_back(URIUtils::AddFileToFolder(folder, name));
    } while (FindNextFileA(search, &entry));
    FindClose(search);
  }
  const auto plain = URIUtils::ReplaceExtension(movie, ".srt");
  std::sort(paths.begin(), paths.end(), [&plain](const auto& a, const auto& b) {
    const bool aPlain = StringUtils::EqualsNoCase(a, plain);
    const bool bPlain = StringUtils::EqualsNoCase(b, plain);
    return aPlain != bPlain ? aPlain : StringUtils::CompareNoCase(a, b) < 0;
  });
  const int count = paths.size();
  {
    std::lock_guard<std::mutex> lock(m_subtitleLock);
    m_subtitleMovie = movie;
    m_subtitlePaths = std::move(paths);
  }
  for (int i = 0; i < count && GetSubtitle() < 0; ++i)
    SetSubtitle(i);
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  m_subtitleSettingsChanged = false;
}

void CNXDKPlayer::CloseSubtitles(const CFileItem* item)
{
  CVideoSettings settings;
  bool changed;
  {
    std::lock_guard<std::mutex> lock(m_subtitleLock);
    settings = m_videoSettings;
    changed = m_subtitleSettingsChanged;
    m_videoSettings = {};
    m_subtitleSettingsChanged = false;
    m_subtitleIndex = -1;
    m_subtitles = {};
    m_subtitlePaths.clear();
    m_subtitleMovie.clear();
    m_captionFrom = m_captionUntil = 0;
    m_checkCaption = true;
  }
  if (item && changed)
    m_callback.StoreVideoSettings(*item, settings);
}

void CNXDKPlayer::GetSubtitleCapabilities(std::vector<int>& caps) const
{
  caps = {IPC_SUBS_EXTERNAL, IPC_SUBS_SELECT, IPC_SUBS_OFFSET};
}

int CNXDKPlayer::GetSubtitleCount() const
{
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  return m_subtitlePaths.size();
}

int CNXDKPlayer::GetSubtitle()
{
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  return m_subtitleIndex;
}

void CNXDKPlayer::GetSubtitleStreamInfo(int index, SubtitleStreamInfo& info) const
{
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  if (index >= 0 && static_cast<size_t>(index) < m_subtitlePaths.size())
  {
    info.valid = true;
    const auto details = CUtil::GetExternalStreamDetailsFromFilename(m_subtitleMovie, m_subtitlePaths[index]);
    info.name = details.name;
    info.language = details.language;
    info.flags = static_cast<StreamFlags>(details.flag);
    info.codecName = "SubRip";
  }
}

void CNXDKPlayer::SetSubtitle(int index)
{
  std::string path;
  {
    std::lock_guard<std::mutex> lock(m_subtitleLock);
    if (index < 0 || static_cast<size_t>(index) >= m_subtitlePaths.size() || index == m_subtitleIndex)
      return;
    path = m_subtitlePaths[index];
  }
  CXboxSubRip track;
  if (!ReadTrack(path, track))
  {
    CLog::Log(LOGWARNING, "Xbox subtitles: could not read {}", path);
    return;
  }
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  if (static_cast<size_t>(index) >= m_subtitlePaths.size() || m_subtitlePaths[index] != path)
    return;
  m_subtitles = std::move(track);
  m_subtitleIndex = index;
  CLog::Log(LOGDEBUG, "Xbox subtitles: selected track {} ({})", index, path);
  m_videoSettings.m_SubtitleStream = index;
  m_captionFrom = m_captionUntil = 0;
  m_subtitleSettingsChanged = true;
  m_checkCaption = true;
}

void CNXDKPlayer::AddSubtitle(const std::string& path)
{
  if (!URIUtils::HasExtension(path, ".srt"))
    return;
  int index;
  {
    std::lock_guard<std::mutex> lock(m_subtitleLock);
    const auto found = std::find_if(m_subtitlePaths.begin(), m_subtitlePaths.end(),
        [&path](const auto& entry) { return StringUtils::EqualsNoCase(path, entry); });
    index = found - m_subtitlePaths.begin();
    if (found == m_subtitlePaths.end())
      m_subtitlePaths.push_back(path);
  }
  SetSubtitle(index);
  if (GetSubtitle() == index)
    SetSubtitleVisible(true);
  else
  {
    std::lock_guard<std::mutex> lock(m_subtitleLock);
    if (index >= 0 && static_cast<size_t>(index + 1) == m_subtitlePaths.size() &&
        m_subtitlePaths[index] == path && m_subtitleIndex != index)
      m_subtitlePaths.pop_back();
  }
}

bool CNXDKPlayer::GetSubtitleVisible() const
{
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  return m_subtitleIndex >= 0 && m_videoSettings.m_SubtitleOn;
}

void CNXDKPlayer::SetSubtitleVisible(bool visible)
{
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  m_videoSettings.m_SubtitleOn = visible;
  m_subtitleSettingsChanged = true;
  m_captionFrom = m_captionUntil = 0;
  m_checkCaption = true;
}

float CNXDKPlayer::GetSubTitleDelay()
{
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  return m_videoSettings.m_SubtitleDelay;
}

void CNXDKPlayer::SetSubTitleDelay(float seconds)
{
  if (!std::isfinite(seconds))
    return;
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  m_videoSettings.m_SubtitleDelay = seconds;
  m_subtitleSettingsChanged = true;
  m_captionFrom = m_captionUntil = 0;
  m_checkCaption = true;
}

CVideoSettings CNXDKPlayer::GetVideoSettings() const
{
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  return m_videoSettings;
}

void CNXDKPlayer::SetVideoSettings(CVideoSettings& settings)
{
  SetSubtitle(settings.m_SubtitleStream);
  std::lock_guard<std::mutex> lock(m_subtitleLock);
  m_videoSettings = settings;
  m_subtitleSettingsChanged = false;
  m_captionFrom = m_captionUntil = 0;
  m_checkCaption = true;
}

void CNXDKPlayer::DrawSubtitle()
{
  std::string text;
  {
    std::lock_guard<std::mutex> lock(m_subtitleLock);
    if (m_subtitleIndex >= 0 && m_videoSettings.m_SubtitleOn)
    {
      const int64_t position = CDataCacheCore::GetInstance().GetPlayTime() -
                               std::llround(m_videoSettings.m_SubtitleDelay * 1000);
      if (position >= m_captionFrom && position < m_captionUntil)
        return;
      text = m_subtitles.At(position, m_captionUntil);
      m_captionFrom = position;
    }
    else
      m_checkCaption = false;
  }
  // Updated on the GUI thread at cue boundaries. The skin owns wrapping,
  // scaling and z-order while the video worker continues to decode.
  auto* window = CServiceBroker::GetGUI()->GetWindowManager().GetWindow(WINDOW_FULLSCREEN_VIDEO);
  if (window)
    window->SetProperty("XboxSubtitle", text);
}
