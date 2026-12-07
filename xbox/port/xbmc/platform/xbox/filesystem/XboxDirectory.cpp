/*
 *  Copyright (C) 2014-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "XboxDirectory.h"
#include "XboxGameLibrary.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <set>
#include <utility>

#include "FileItem.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "utils/Crc32.h"
#include "settings/MediaSourceSettings.h"
#include "URL.h"
#include "utils/CharsetConverter.h"
#include "utils/MemUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/log.h"

#include "platform/xbox/XBOXUtil.h"


#include <windows.h>

#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD) -1)
#endif

using namespace XFILE;

namespace
{
bool IsLocalFile(const std::string& path)
{
  const DWORD attributes = GetFileAttributesA(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

struct GameFiles
{
  bool launcher{};
  bool resources{};
  bool thumbnail{};
};

struct GameArtwork
{
  std::string smallPoster, poster, fanart;
};

GameArtwork ReadGameArtwork(const std::string& gameFolder)
{
  GameArtwork art;
  const auto folder = URIUtils::AddFileToFolder(gameFolder, "_resources", "artwork");
  WIN32_FIND_DATA file{};
  const auto search = FindFirstFileA(URIUtils::AddFileToFolder(folder, "*").c_str(), &file);
  if (search == INVALID_HANDLE_VALUE)
    return art;
  do
  {
    const std::string fileName = file.cFileName;
    if ((file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        !URIUtils::HasExtension(fileName, ".jpg|.jpeg|.png"))
      continue;
    auto name = fileName;
    URIUtils::RemoveExtension(name);
    std::string* target;
    if (StringUtils::EqualsNoCase(name, "poster_small"))
      target = &art.smallPoster;
    else if (StringUtils::EqualsNoCase(name, "poster"))
      target = &art.poster;
    else if (StringUtils::EqualsNoCase(name, "fanart"))
      target = &art.fanart;
    else
      continue;
    if (target->empty() || URIUtils::HasExtension(fileName, ".jpg"))
      *target = URIUtils::AddFileToFolder(folder, fileName);
  } while (FindNextFileA(search, &file));
  FindClose(search);
  return art;
}

GameFiles InspectGameFolder(const std::string& folder)
{
  GameFiles files;
  WIN32_FIND_DATA entry{};
  const auto search = FindFirstFileA(URIUtils::AddFileToFolder(folder, "*").c_str(), &entry);
  if (search == INVALID_HANDLE_VALUE)
    return files;

  // Most installed titles have a small root directory. A single directory
  // stream avoids repeatedly walking the (possibly very large) Games folder.
  unsigned int inspected = 0;
  do
  {
    const bool directory = (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (StringUtils::EqualsNoCase(entry.cFileName, "default.xbe"))
      files.launcher = !directory;
    else if (StringUtils::EqualsNoCase(entry.cFileName, "_resources"))
      files.resources = directory;
    else if (StringUtils::EqualsNoCase(entry.cFileName, "default.tbn"))
      files.thumbnail = !directory;
    if (++inspected == 16)
      break;
  } while (FindNextFileA(search, &entry));
  FindClose(search);

  // Large game directories can contain thousands of data files. Use exact
  // names after the bounded scan instead of walking the remainder.
  if (inspected == 16)
  {
    if (!files.launcher)
      files.launcher = IsLocalFile(URIUtils::AddFileToFolder(folder, "default.xbe"));
    if (!files.resources)
    {
      const auto attributes = GetFileAttributesA(URIUtils::AddFileToFolder(folder, "_resources").c_str());
      files.resources = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
    }
    if (!files.thumbnail)
      files.thumbnail = IsLocalFile(URIUtils::AddFileToFolder(folder, "default.tbn"));
  }
  return files;
}

// Track roots and their installed folders while enumerating. A warm directory
// must still obey the current profile's source locks and notice installations.
std::atomic<unsigned> scanRevision{0};
bool IsGamesSource(const std::string& name)
{
  if (StringUtils::EqualsNoCase(name, "Games"))
    return true;
  // Omega appends a number when multiple folders are added with the same name.
  return StringUtils::StartsWithNoCase(name, "Games (") && name.size() > 8 &&
         name.back() == ')' && name.find_first_not_of("0123456789", 7) == name.size() - 1;
}

auto GameCacheSession()
{
  static const auto started = std::chrono::system_clock::now().time_since_epoch().count();
  return started;
}
template<typename Visitor>
std::string VisitGameFolders(Visitor&& visit)
{
  std::string scope = CSpecialProtocol::TranslatePath("special://profile/");
  Crc32 membership;
  const auto roots = CXboxGamesDirectory::GameRoots();
  std::set<std::string> scanned;
  for (const auto& root : roots)
  {
    if (!URIUtils::IsDOSPath(root))
      continue;
    auto base = CXBOXUtil::GetFatXQualifiedPath(root);
    URIUtils::AddSlashAtEnd(base);
    if (!scanned.insert(StringUtils::ToLower(std::as_const(base))).second)
      continue;
    scope += "\n" + base;
    WIN32_FIND_DATA entry{};
    const auto search = FindFirstFileA((base + "*").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE)
      continue;
    do
    {
      const std::string name(entry.cFileName);
      if (!(entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || name == "." || name == "..")
        continue;
      membership.Compute(name.c_str(), name.size() + 1);
      membership.Compute(reinterpret_cast<const char*>(&entry.ftLastWriteTime), sizeof(entry.ftLastWriteTime));
      visit(base, name, (static_cast<int64_t>(entry.ftLastWriteTime.dwHighDateTime) << 32) | entry.ftLastWriteTime.dwLowDateTime);
    } while (FindNextFileA(search, &entry));
    FindClose(search);
  }
  return StringUtils::Format("{}\n{}:{}:{}", scope, GameCacheSession(), scanRevision.load(), static_cast<uint32_t>(membership));
}

}

std::vector<XboxInstallFolder> ListXboxGameFolders()
{
  std::vector<XboxInstallFolder> folders;
  VisitGameFolders([&](const auto& base, const auto& name, int64_t stamp) {
    folders.push_back({URIUtils::AddFileToFolder(base, name), stamp});
  });
  return folders;
}

bool InspectXboxInstall(const std::string& folder, XboxInstallArt& art)
{
  const auto files = InspectGameFolder(folder);
  if (!files.launcher)
    return false;
  if (files.resources)
  {
    const auto local = ReadGameArtwork(folder);
    art = {local.smallPoster, local.poster, local.fanart, files.thumbnail};
  }
  else
    art.thumbnail = files.thumbnail;
  return true;
}

std::vector<std::string> CXboxGamesDirectory::GameRoots()
{
  std::vector<std::string> roots;
  bool configured = false;
  if (const auto* sources = CMediaSourceSettings::GetInstance().GetSources("programs"))
  {
    for (const auto& source : *sources)
    {
      if (!IsGamesSource(source.strName))
        continue;
      configured = true;
      if (source.m_iHasLock != LOCK_STATE_LOCKED)
        roots.insert(roots.end(), source.vecPaths.begin(), source.vecPaths.end());
    }
  }
  if (!configured)
    roots = {"E:\\Games\\", "F:\\Games\\", "G:\\Games\\"};

  return roots;
}

std::string CXboxGamesDirectory::CacheContext()
{
  return VisitGameFolders([](const std::string&, const std::string&, int64_t) {});
}

void CXboxGamesDirectory::InvalidateCache()
{
  ++scanRevision;
}

bool CXboxGamesDirectory::GetDirectory(const CURL& url, CFileItemList& items)
{
  const auto& section = url.GetHostName();
  const bool preview = section == "preview";
  const bool grouped = section == "genres" || section == "publishers" || section == "years" ||
                       section == "features";
  if (!preview && section != "installed" && !grouped)
    return false;

  std::string selection = url.GetFileName();
  StringUtils::TrimRight(selection, "/");
  selection = CURL::Decode(selection);
  const bool listGroups = grouped && selection.empty();
  items.SetContent(listGroups ? "files" : "games");
  if (!selection.empty())
    items.SetLabel(selection);
  std::set<std::string, sortstringbyname> groups;
  struct InstalledGame
  {
    std::string name;
    std::string folder;
    std::string launcher;
    int64_t stamp;
    const XboxGameDetails* details;
  };
  const auto library = ReadXboxGameLibrary();
  std::vector<InstalledGame> candidates;
  // Keep short folder records while ordering the home widget. The full Kodi
  // list item, its art and its properties are needed only for selected covers.
  const auto context = VisitGameFolders([&](const std::string& base, const std::string& name, int64_t stamp) {
    const auto folder = URIUtils::AddFileToFolder(base, name);
    const auto launcher = URIUtils::AddFileToFolder(folder, "default.xbe");
    const auto found = library.find(StringUtils::ToLower(launcher));
    candidates.push_back({name, folder, launcher, stamp, found == library.end() ? nullptr : &found->second});
  });
  items.SetProperty("XboxGameCacheContext", context);
  if (preview)
  {
    std::sort(candidates.begin(), candidates.end(), [](const auto& left, const auto& right) {
      const std::string_view a = left.details ? std::string_view(left.details->lastPlayed) : std::string_view{};
      const std::string_view b = right.details ? std::string_view(right.details->lastPlayed) : std::string_view{};
      if (a != b)
        return a > b;
      const auto& leftTitle = left.details && !left.details->title.empty() ? left.details->title : left.name;
      const auto& rightTitle = right.details && !right.details->title.empty() ? right.details->title : right.name;
      return StringUtils::CompareNoCase(leftTitle, rightTitle) < 0;
    });
  }
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  const bool preferFullCover = memory.totalPhys > 64 * 1024 * 1024;
  for (const auto& candidate : candidates)
  {
    const auto& launcher = candidate.launcher;
    if (grouped)
    {
      if (!candidate.details)
        continue;
      const auto& details = *candidate.details;
      std::vector<std::string> values;
      if (section == "genres")
      {
        auto genres = details.genre;
        StringUtils::Replace(genres, " / ", ",");
        values = StringUtils::Split(genres, ",");
      }
      else if (section == "publishers")
        values = StringUtils::Split(details.publisher, " / ");
      else if (section == "features")
        values = StringUtils::Split(details.features, " / ");
      else
        values.emplace_back(details.released.substr(0, 4));

      bool matched = false;
      for (auto& value : values)
      {
        StringUtils::Trim(value);
        if (value.empty())
          continue;
        if (listGroups)
        {
          if (groups.find(value) == groups.end() && IsLocalFile(launcher))
            groups.insert(value);
        }
        else if (StringUtils::EqualsNoCase(value, selection))
          matched = true;
      }
      if (!matched)
        continue;
    }
    XboxInstallArt art;
    if (candidate.details && candidate.details->installStamp == candidate.stamp)
      art = candidate.details->art;
    else if (!InspectXboxInstall(candidate.folder, art))
      continue;
    auto game = std::make_shared<CFileItem>(launcher, false);
    game->SetLabel(candidate.name);
    if (candidate.details)
    {
      ApplyXboxGameDetails(*game, *candidate.details);
      if (!candidate.details->features.empty())
        items.SetProperty("XboxGameFeatures", true);
    }
    game->SetLabelPreformatted(true);
    game->SetArt("icon", "DefaultProgram.png");
    auto cover = preferFullCover && !art.full.empty() ? art.full : art.small;
    if (cover.empty() && candidate.details && !candidate.details->poster.empty() &&
        CFile::Exists(candidate.details->poster))
      cover = candidate.details->poster;
    if (cover.empty())
      cover = art.full;
    const bool hasPoster = !cover.empty();
    if (cover.empty() && art.thumbnail)
      cover = URIUtils::AddFileToFolder(candidate.folder, "default.tbn");
    if (cover.empty() && candidate.details)
      cover = candidate.details->nativeIcon;
    if (!art.fanart.empty())
      game->SetArt("fanart", art.fanart);
    if (!cover.empty())
    {
      game->SetArt("icon", cover);
      game->SetArt("thumb", cover);
      // Estuary's icon layout keeps square title art and the game's name
      // together. Its poster layout is designed for full box covers.
      if (hasPoster)
      {
        game->SetArt("poster", cover);
        game->SetArt("boxfront", art.full.empty() ? cover : art.full);
      }
    }
    items.Add(game);
    if (preview && items.Size() >= 25)
      break;
  }
  for (const auto& label : groups)
  {
    auto item = std::make_shared<CFileItem>("xboxgames://" + section + "/" + CURL::Encode(label) + "/", true);
    item->SetLabel(label);
    item->SetLabelPreformatted(true);
    item->SetArt("icon", "DefaultFolder.png");
    items.Add(item);
  }
  CLog::Log(LOGDEBUG, "Xbox games: {} launchers in {}", items.Size(), url.Get());
  return true;
}

// check for empty string, remove trailing slash if any, convert to xbox form
inline static std::string prepareXboxDirectoryName(const std::string& strPath)
{
  if (strPath.empty())
    return std::string(); // empty string

  std::string name(CXBOXUtil::GetFatXQualifiedPath(strPath));
  if (!name.empty())
  {
    if (name.back() == '\\')
      name.pop_back(); // remove slash at the end if any
    if (name.length() == 6 && name.back() == ':') // 6 is the length of "\\?\x:"
      name.push_back('\\'); // always add backslash for root folders
  }
  return name;
}

CXboxDirectory::CXboxDirectory(void)
{}

CXboxDirectory::~CXboxDirectory(void)
{}

bool CXboxDirectory::GetDirectory(const CURL& url, CFileItemList &items)
{
  std::string pathWithSlash(url.Get());
  if (!pathWithSlash.empty() && pathWithSlash.back() != '\\')
    pathWithSlash.push_back('\\');

  std::string searchMask(CXBOXUtil::GetFatXQualifiedPath(pathWithSlash));
  if (searchMask.empty())
    return false;

  //! @todo support m_strFileMask, require rewrite of internal caching
  searchMask += '*';

  WIN32_FIND_DATA findData = {};
  HANDLE hSearch = FindFirstFileA(searchMask.c_str(), &findData);

  if (hSearch == INVALID_HANDLE_VALUE)
    return GetLastError() == ERROR_FILE_NOT_FOUND ? Exists(url) : false; // return true if directory exist and empty

  do
  {
    std::string itemName(findData.cFileName);
    if (itemName == "." || itemName == "..")
      continue;

    CFileItemPtr pItem(new CFileItem(itemName));

    pItem->m_bIsFolder = ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
    if (pItem->m_bIsFolder)
      pItem->SetPath(pathWithSlash + itemName + '\\');
    else
      pItem->SetPath(pathWithSlash + itemName);

    if ((findData.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0
          || itemName.front() == '.') // mark files starting from dot as hidden
      pItem->SetProperty("file:hidden", true);

    // calculation of size and date costs a little on win32
    // so DIR_FLAG_NO_FILE_INFO flag is ignored
    KODI::TIME::FileTime fileTime;
    fileTime.lowDateTime = findData.ftLastWriteTime.dwLowDateTime;
    fileTime.highDateTime = findData.ftLastWriteTime.dwHighDateTime;
    KODI::TIME::FileTime localTime;
    if (KODI::TIME::FileTimeToLocalFileTime(&fileTime, &localTime) == TRUE)
      pItem->m_dateTime = localTime;
    else
      pItem->m_dateTime = 0;

    if (!pItem->m_bIsFolder)
        pItem->m_dwSize = (static_cast<int64_t>(findData.nFileSizeHigh) << 32) + findData.nFileSizeLow;

    items.Add(pItem);
  } while (FindNextFileA(hSearch, &findData));

  FindClose(hSearch);

  return true;
}

bool CXboxDirectory::Create(const CURL& url)
{
  auto name(prepareXboxDirectoryName(url.Get()));
  if (name.empty())
    return false;

  if (!Create(name))
    return Exists(url);

  return true;
}

bool CXboxDirectory::Remove(const CURL& url)
{
  std::string name(prepareXboxDirectoryName(url.Get()));
  if (name.empty())
    return false;

  if (RemoveDirectoryA(name.c_str()))
    return true;

  return !Exists(url);
}

bool CXboxDirectory::Exists(const CURL& url)
{
  std::string name(prepareXboxDirectoryName(url.Get()));
  if (name.empty())
    return false;

  DWORD fileAttrs = GetFileAttributesA(name.c_str());
  if (fileAttrs == INVALID_FILE_ATTRIBUTES || (fileAttrs & FILE_ATTRIBUTE_DIRECTORY) == 0)
    return false;

  return true;
}

bool CXboxDirectory::RemoveRecursive(const CURL& url)
{
  std::string pathWithSlash(url.Get());
  if (!pathWithSlash.empty() && pathWithSlash.back() != '\\')
    pathWithSlash.push_back('\\');

  auto basePath = CXBOXUtil::GetFatXQualifiedPath(pathWithSlash);
  if (basePath.empty())
    return false;

  auto searchMask = basePath + '*';

  WIN32_FIND_DATA findData = {};
  HANDLE hSearch = FindFirstFileA(searchMask.c_str(), &findData);

  if (hSearch == INVALID_HANDLE_VALUE)
    return GetLastError() == ERROR_FILE_NOT_FOUND ? Exists(url) : false; // return true if directory exist and empty

  bool success = true;
  do
  {
    std::string itemName(findData.cFileName);
    if (itemName == "." || itemName == "..")
      continue;

    auto path = basePath + itemName;
    if (0 != (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
    {
      if (!RemoveRecursive(CURL{ path }))
      {
        success = false;
        break;
      }
    }
    else
    {
      if (FALSE == DeleteFileA(path.c_str()))
      {
        success = false;
        break;
      }
    }
  } while (FindNextFileA(hSearch, &findData));

  FindClose(hSearch);

  if (success)
  {
    if (FALSE == RemoveDirectoryA(basePath.c_str()))
      success = false;
  }

  return success;
}

bool CXboxDirectory::Create(std::string path) const
{
  if (!CreateDirectoryA(path.c_str(), nullptr))
  {
    if (GetLastError() == ERROR_ALREADY_EXISTS)
      return true;

    if (GetLastError() != ERROR_PATH_NOT_FOUND)
      return false;

    auto sep = path.rfind('\\');
    if (sep == std::string::npos)
      return false;

    if (Create(path.substr(0, sep)))
      return Create(path);

    return false;
  }

  return true;
}
