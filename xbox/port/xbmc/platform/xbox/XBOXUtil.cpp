/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "XBOXUtil.h"

#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "utils/RegExp.h"

#ifdef KODI_XODK_APPLICATION
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "filesystem/File.h"
#include "ServiceBroker.h"
#include "network/Network.h"
#include "network/NetworkServices.h"
#include "utils/log.h"
#include <xodk/network/network.h>
#include "platform/xbox/XodkTitle.h"
#include <windows.h>
#include "runtime/kernel/kernel.h"
#include <array>

// The Snes9xbox launch contract addresses its 3 KiB message to the receiving
// XBE's certificate ID. The SDK's ordinary title launch records the caller ID.
static bool LaunchWithTitleData(const std::string& path, const void* data, const std::string& game)
{
  XFILE::CFile exe;
  std::array<uint32_t, 0x11c / 4> header{};
  if (!URIUtils::IsDOSPath(path) || !exe.Open(path) ||
      exe.Read(header.data(), sizeof(header)) != sizeof(header) ||
      memcmp(header.data(), "XBEH", 4) != 0)
    return false;
  const uint32_t base = header[0x104 / 4], cert = header[0x118 / 4];
  const int64_t idOffset = int64_t(cert) - base + 8;
  uint32_t recipient{};
  if (cert < base || idOffset + 4 > header[0x108 / 4] || idOffset + 4 > exe.GetLength() ||
      exe.Seek(idOffset) != idOffset || exe.Read(&recipient, sizeof(recipient)) != sizeof(recipient))
    return false;
  exe.Close();
  auto device = xodk::console::storage::GetDriveTarget(path.front());
  if (device.empty())
    return false;
  auto target = URIUtils::AddFileToFolder(device, path.substr(3));
  StringUtils::Replace(target, "/", "\\");
  const auto slash = target.find_last_of('\\');
  if (slash == std::string::npos || target.size() >= sizeof(LaunchDataPage->Header.szLaunchPath))
    return false;
  target[slash] = ';';
  if (!LaunchDataPage)
    LaunchDataPage = static_cast<PLAUNCH_DATA_PAGE>(MmAllocateContiguousMemory(sizeof(*LaunchDataPage)));
  if (!LaunchDataPage)
    return false;
  MmPersistContiguousMemory(LaunchDataPage, sizeof(*LaunchDataPage), TRUE);
  memset(LaunchDataPage, 0, sizeof(*LaunchDataPage));
  LaunchDataPage->Header.dwLaunchDataType = LDT_TITLE;
  LaunchDataPage->Header.dwTitleId = recipient;
  memcpy(LaunchDataPage->Header.szLaunchPath, target.c_str(), target.size() + 1);
  memcpy(LaunchDataPage->LaunchData, data, sizeof(LaunchDataPage->LaunchData));
  if (!game.empty()) RememberXboxGameLaunch(game);
  HalReturnToFirmware(HalQuickRebootRoutine);
  return false;
}
#else
#include <hal/xbox.h>
#endif

void CXBOXUtil::LaunchExecutable(const std::string& path, const void* data, const std::string& game)
{
#ifdef KODI_XODK_APPLICATION
  if (!XFILE::CFile::Exists(path))
    return;
  CLog::Log(LOGINFO, "Xbox launching executable {}", path);
  if (!data)
    RememberXboxGameLaunch(game.empty() ? path : game);
  auto& services = CServiceBroker::GetNetwork().GetServices();
  CLog::Log(LOGDEBUG, "Xbox title launch stopping network services");
  services.Stop(true);
  CLog::Log(LOGDEBUG, "Xbox title launch shutting down network");
  if (xodk_network_is_started())
    xodk_network_shutdown();
  // A successful title launch transfers control to the new executable.
  CLog::Log(LOGINFO, "Xbox handing {} to firmware", path);
  if (data)
    LaunchWithTitleData(path, data, game);
  else
    (void)KODI::Xbox::LaunchTitle(path);
  CLog::Log(LOGERROR, "Xbox could not launch {}", path);
  services.Start();
#else
  XLaunchXBE(path.c_str());
#endif
}

CXBOXUtil::CXBOXUtil(void)
{
}

CXBOXUtil::~CXBOXUtil(void)
{
}

bool CXBOXUtil::ShortenFileName(std::string& strFileNameAndPath)
{
  std::string strFile = URIUtils::GetFileName(strFileNameAndPath);
  if (strFile.size() > 42)
  {
    std::string strExtension = URIUtils::GetExtension(strFileNameAndPath);
    std::string strPath = strFileNameAndPath.substr(0, strFileNameAndPath.size() - strFile.size());

    CRegExp reg;
    std::string strSearch=strFile; StringUtils::ToLower(strSearch);
    reg.RegComp("([_\\-\\. ](cd|part)[0-9]*)[_\\-\\. ]");          // this is to ensure that cd1, cd2 or partXXX. do not
    int matchPos = reg.RegFind(strSearch.c_str());                 // get cut from filenames when they are shortened.

    std::string strPartNumber = reg.GetReplaceString("\\1");

    int partPos = 42 - strPartNumber.size() - strExtension.size();

    if (matchPos > partPos )
    {
       strFile = strFile.substr(0, partPos);
       strFile += strPartNumber;
    }
    else
    {
       strFile = strFile.substr(0, 42 - strExtension.size());
    }
    strFile += strExtension;

    std::string strNewFile = strPath;
    if (!URIUtils::HasSlashAtEnd(strNewFile) && !strNewFile.empty())
      strNewFile += "\\";

    strNewFile += strFile;
    strFileNameAndPath = strNewFile;

    // We shortened the file:
    return true;
  }

  return false;
}

void CXBOXUtil::RemoveIllegalChars(std::string& strText)
{
  char szRemoveIllegal [1024];
  strcpy(szRemoveIllegal , strText.c_str());
  static char legalChars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890!#$%&'()-@[]^_`{}~.��������������������������������";

  char *cursor;
  for (cursor = szRemoveIllegal; *(cursor += strspn(cursor, legalChars)); /**/ )
  {
    // Convert FatX illegal characters, if possible, to the closest "looking" character:
    if (strchr("������", (int) *cursor)) *cursor = 'A';
    else
    if (strchr("������", (int) *cursor)) *cursor = 'a';
    else
    if (strchr("�����", (int) *cursor)) *cursor = 'O';
    else
    if (strchr("�����", (int) *cursor)) *cursor = 'o';
    else
    if (strchr("����", (int) *cursor)) *cursor = 'U';
    else
    if (strchr("�����", (int) *cursor)) *cursor = 'u';
    else
    if (strchr("����", (int) *cursor)) *cursor = 'E';
    else
    if (strchr("����", (int) *cursor)) *cursor = 'e';
    else
    if (strchr("����", (int) *cursor)) *cursor = 'I';
    else
    if (strchr("����", (int) *cursor)) *cursor = 'i';
    else
    *cursor = '_';
  }

  strText = szRemoveIllegal;
}

std::string CXBOXUtil::GetFatXQualifiedPath(const std::string& strPath)
{
  std::string strFileNameAndPath(strPath);
  // This routine gets rid of any "\\"'s at the start of the path.
  // Should this be the case?
  std::string strBasePath, strFileName;

  // We need to check whether we must use forward (ie. special://)
  // or backslashes (ie. Q:\)
  std::string sep;
  if (strFileNameAndPath.c_str()[1] == ':' || strFileNameAndPath.find('\\')>=0)
  {
    StringUtils::Replace(strFileNameAndPath, '/', '\\');
    sep="\\";
  }
  else
  {
//    strFileNameAndPath.Replace('\\', '/');
    sep="/";
  }

  if(strFileNameAndPath.substr(std::max(0, (int)strFileNameAndPath.size() - 1)) == sep)
  {
    strBasePath = strFileNameAndPath;
    strFileName = "";
  }
  else
  {
    strBasePath = URIUtils::GetDirectory(strFileNameAndPath);
    // TODO: GETDIR - is this required?  What happens to the tokenize below otherwise?
    strFileName = URIUtils::GetFileName(strFileNameAndPath);
  }

  std::vector<std::string> tokens = StringUtils::Split(strBasePath, sep);
  if (tokens.empty())
    return strPath; // nothing to do here (invalid path)

  strFileNameAndPath = tokens.front();
  for (std::vector<std::string>::iterator token=tokens.begin()+1;token != tokens.end();++token)
  {
    std::string strToken = token->substr(0, 42);
    if (token->size() > 42)
    {
      // remove any spaces as a result of truncation (only):
      while (strToken[strToken.size()-1] == ' ')
        strToken.erase(strToken.size()-1);
    }
    CXBOXUtil::RemoveIllegalChars(strToken);
    strFileNameAndPath += sep+strToken;
  }

  if (!strFileName.empty())
  {
    CXBOXUtil::RemoveIllegalChars(strFileName);

    if (strFileName.substr(0, 1) == sep)
      strFileName.erase(0,1);

    if (CXBOXUtil::ShortenFileName(strFileName))
    {
      std::string strExtension = URIUtils::GetExtension(strFileName);
      std::string strNoExt(URIUtils::ReplaceExtension(strFileName, ""));
      // remove any spaces as a result of truncation (only):
      while (strNoExt[strNoExt.size()-1] == ' ')
        strNoExt.erase(strNoExt.size()-1);

      strFileNameAndPath += strNoExt+strExtension;
    }
    else
      strFileNameAndPath += strFileName;
  }

  return strFileNameAndPath;
}

std::string CXBOXUtil::GetFatXQualifiedPath(const CURL& url)
{
  return CXBOXUtil::GetFatXQualifiedPath(url.Get());
}
