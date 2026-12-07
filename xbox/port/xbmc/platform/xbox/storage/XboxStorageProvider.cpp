/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */
#include "XboxStorageProvider.h"

#include "ServiceBroker.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/LocalizeStrings.h"
#include "storage/MediaManager.h"
#include "utils/StringUtils.h"
#include "utils/log.h"

#include "platform/win32/CharsetConverter.h"

#include "platform/xbox/filesystem/XboxDirectory.h"
#include "utils/URIUtils.h"

#include <array>
#include <set>
#include <windows.h>
#ifdef XODK
#include <xodk/console/storage.h>
#include <xodk/console/storage.hpp>
#else
#include <nxdk/mount.h>
#endif

const struct HddDrive
{
  char letter;
  const int haddrive;
  const int partition;
} drives[] = {{'C', 0, 2},
              {'E', 0, 1},
              {'X', 0, 3},
              {'Y', 0, 4},
              {'Z', 0, 5},
              {'F', 0, 6},
              {'G', 0, 7},
              {'R', 0, 8},
              {'S', 0, 9},
              {'V', 0, 10},
              {'W', 0, 11},
              {'A', 0, 12},
              {'B', 0, 13},
              {'P', 0, 14}};

bool CXboxStorageProvider::xbevent = false;

std::unique_ptr<IStorageProvider> IStorageProvider::CreateInstance()
{
  return std::make_unique<CXboxStorageProvider>();
}

bool CXboxStorageProvider::HasReadableDisc()
{
#ifdef XODK
  auto target = xodk::console::storage::GetDriveTarget('D');
  StringUtils::TrimRight(target, "\\");
  if (!StringUtils::EqualsNoCase(target, "\\Device\\CdRom0"))
    return false;
#endif
  const auto attributes = GetFileAttributesA("D:\\");
  return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

void CXboxStorageProvider::Initialize()
{
  // check for a DVD drive
  if (HasReadableDisc())
    CServiceBroker::GetMediaManager().SetHasOpticalDrive(true);
  else
    CLog::Log(LOGDEBUG, "{}: No optical drive found.", __FUNCTION__);

#ifdef HAS_DVD_DRIVE
  // Can be removed once the StorageHandler supports optical media
  for (const auto& it : vShare)
    if (CServiceBroker::GetMediaManager().GetDriveStatus(it.strPath) ==
        DriveState::CLOSED_MEDIA_PRESENT)
      CServiceBroker::GetJobManager()->AddJob(new CDetectDisc(it.strPath, false), nullptr);
      // remove end
#endif

  // first five partition are mounted on app launch
  for (int i = 5; i < sizeof(drives) / sizeof(HddDrive); ++i)
  {
    std::string strPath = StringUtils::Format("\\Device\\Harddisk{}\\Partition{}\\", drives[i].haddrive, drives[i].partition);
#ifdef XODK
    if (!xodk_console_is_drive_mounted(drives[i].letter))
      xodk_console_mount_drive(drives[i].letter, strPath.c_str());
#else
    nxMountDrive(drives[i].letter, strPath.c_str());
#endif
  }
}

void CXboxStorageProvider::GetLocalDrives(VECSOURCES &localDrives)
{
  CMediaSource share;
  share.strPath = CSpecialProtocol::TranslatePath("special://home");
  share.strName = g_localizeStrings.Get(21440);
  share.m_ignore = true;
  share.m_iDriveType = CMediaSource::SOURCE_TYPE_LOCAL;
  localDrives.push_back(share);

  for (const HddDrive& drive : drives)
  {
    // don't expose cache partitions
    if (drive.letter == 'X' || drive.letter == 'Y' || drive.letter == 'Z')
      continue;

    std::string strPath = StringUtils::Format("{}:\\", drive.letter);
    DWORD fileAttrs = GetFileAttributesA(strPath.c_str());
    if (fileAttrs != INVALID_FILE_ATTRIBUTES && (fileAttrs & FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
      share.strPath = strPath;
      share.strName = StringUtils::Format(g_localizeStrings.Get(21438), drive.letter);
      localDrives.push_back(share);
    }
  }
}

void CXboxStorageProvider::GetRemovableDrives(VECSOURCES &removableDrives)
{
  if (HasReadableDisc())
  {
    CMediaSource disc;
    disc.strPath = "D:\\";
    disc.strName = g_localizeStrings.Get(218);
    disc.m_ignore = true;
    disc.m_iDriveType = CMediaSource::SOURCE_TYPE_DVD;
    removableDrives.push_back(disc);
  }
}

std::string CXboxStorageProvider::GetFirstOpticalDeviceFileName()
{
  std::string strdevice = "\\\\.\\";
  if (HasReadableDisc())
    return strdevice.append("D:\\");
  else
    return "";
}

bool CXboxStorageProvider::Eject(const std::string& mountpath)
{
  // TODO: implement this
  return false;
}

namespace
{
using IdentifySector = std::array<uint16_t, 256>;

bool ReadIdentify(IdentifySector& sector)
{
  // Original Xbox IDE pass-through ABI, as documented in Team Assembly's XKHDD.
  // Submit only ATA IDENTIFY DEVICE, with a device-to-host data buffer.
  struct Request
  {
    uint8_t registers[8];
    uint32_t length;
    void* buffer;
  } request{};
  static_assert(sizeof(Request) == 16);
  request.registers[6] = 0xec;
  request.length = sizeof(sector);
  request.buffer = sector.data();
  ANSI_STRING path;
  RtlInitAnsiString(&path, "\\Device\\Harddisk0\\Partition0");
  OBJECT_ATTRIBUTES attributes{};
  attributes.ObjectName = &path;
  attributes.Attributes = OBJ_CASE_INSENSITIVE;
  IO_STATUS_BLOCK io{};
  HANDLE device;
  if (!NT_SUCCESS(NtOpenFile(&device, SYNCHRONIZE | GENERIC_READ | GENERIC_WRITE,
                             &attributes, &io, FILE_SHARE_READ | FILE_SHARE_WRITE,
                             FILE_SYNCHRONOUS_IO_NONALERT)))
    return false;
  constexpr ULONG idePassThrough = 0x4d028;
  const auto status = NtDeviceIoControlFile(device, nullptr, nullptr, nullptr, &io,
      idePassThrough, &request, sizeof(request), &request, sizeof(request));
  NtClose(device);
  return NT_SUCCESS(status) && NT_SUCCESS(io.Status) && !(request.registers[6] & 0x21) &&
         sector[0] != 0 && sector[0] != 0xffff;
}

std::string IdentifyText(const IdentifySector& sector, unsigned start, unsigned count)
{
  std::string text;
  for (unsigned i = start; i < start + count; ++i)
  {
    for (char c : {static_cast<char>(sector[i] >> 8), static_cast<char>(sector[i])})
    {
      if (!c)
        break;
      if (c < 32 || c > 126)
        return {};
      text += c;
    }
  }
  StringUtils::Trim(text);
  return text;
}

uint64_t Capacity(const IdentifySector& words)
{
  uint64_t sectors = 0;
  if ((words[83] & 0xc400) == 0x4400)
    for (int i = 103; i >= 100; --i)
      sectors = (sectors << 16) | words[i];
  if (!sectors && (words[49] & 0x0200))
    sectors = words[60] | (uint32_t(words[61]) << 16);
  uint64_t bytesPerSector = 512;
  if ((words[106] & 0xd000) == 0x5000)
    bytesPerSector = 2ull * (words[117] | (uint32_t(words[118]) << 16));
  return bytesPerSector >= 512 && sectors <= UINT64_MAX / bytesPerSector ? sectors * bytesPerSector : 0;
}

std::string Size(uint64_t bytes)
{
  if (bytes < (1ull << 30))
    return StringUtils::Format("{:.0f} MiB", bytes / 1048576.0);
  return StringUtils::Format("{:.1f} GiB", bytes / 1073741824.0);
}
}

std::string CXboxStorageProvider::GamesSpace()
{
  std::set<char> seen;
  std::vector<std::string> volumes;
  for (const auto& path : XFILE::CXboxGamesDirectory::GameRoots())
  {
    if (!URIUtils::IsDOSPath(path) || GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
      continue;
    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(path[0])));
    ULARGE_INTEGER available{};
    if (seen.insert(letter).second && GetDiskFreeSpaceExA(path.c_str(), &available, nullptr, nullptr))
      volumes.push_back(StringUtils::Format("{}: {}", letter, Size(available.QuadPart)));
  }
  return volumes.empty() ? std::string() :
      StringUtils::Format(g_localizeStrings.Get(39400), StringUtils::Join(volumes, "   "));
}

std::vector<std::string> CXboxStorageProvider::GetDiskUsage()
{
  IdentifySector sector{};
  const bool read = ReadIdentify(sector);
  const auto unknown = g_localizeStrings.Get(39401);
  std::vector<std::string> rows;
  auto add = [&](int label, const std::string& value)
  {
    rows.push_back(StringUtils::Format("{}: {}", g_localizeStrings.Get(label), value.empty() ? unknown : value));
  };
  auto model = read ? IdentifyText(sector, 27, 20) : unknown;
  if (read && sector[217] == 1)
    model += " (SSD)";
  else if (read && sector[217] >= 0x401 && sector[217] != 0xffff)
    model += StringUtils::Format(" ({} RPM)", sector[217]);
  add(39402, model);
  add(39403, read ? IdentifyText(sector, 23, 4) : unknown);
  const auto capacity = read ? Capacity(sector) : 0;
  add(39404, capacity ? Size(capacity) : unknown);
  const auto security = sector[128];
  const bool reported = read && security != 0xffff;
  const bool supported = (security & 1) != 0;
  add(39405, !reported ? unknown : g_localizeStrings.Get(!supported ? 39407 : (security & 2) ? 39408 : 39409));
  add(39406, !reported ? unknown : g_localizeStrings.Get(!supported ? 39407 : (security & 4) ? 39410 : 39411));
  if (read && (sector[53] & 4) && sector[88] != 0xffff)
  {
    unsigned active = (sector[88] >> 8) & 0x7f;
    for (unsigned mode = 0; mode <= 6; ++mode)
      if (active == (1u << mode))
        add(39439, StringUtils::Format("Ultra DMA {}", mode));
  }
  if (read && (sector[83] & 0xc000) == 0x4000 && (sector[82] & 1))
  {
    const bool valid = (sector[87] & 0xc000) == 0x4000;
    add(39440, valid ? g_localizeStrings.Get((sector[85] & 1) ? 39408 : 39409) : g_localizeStrings.Get(39441));
  }
  for (const auto& drive : drives)
  {
    if (drive.letter == 'X' || drive.letter == 'Y' || drive.letter == 'Z')
      continue;
    ULARGE_INTEGER total{}, free{};
    const auto root = StringUtils::Format("{}:\\", drive.letter);
    if (GetDiskFreeSpaceExA(root.c_str(), nullptr, &total, &free))
    {
      auto row = StringUtils::Format(g_localizeStrings.Get(39412), drive.letter, Size(free.QuadPart), Size(total.QuadPart));
      DWORD sectors{}, bytes{}, freeClusters{}, totalClusters{};
      if (GetDiskFreeSpaceA(root.c_str(), &sectors, &bytes, &freeClusters, &totalClusters) && sectors && bytes)
        row += StringUtils::Format(g_localizeStrings.Get(39442), (uint64_t(sectors) * bytes) / 1024);
      rows.push_back(row);
    }
  }
  return rows;
}


bool CXboxStorageProvider::PumpDriveChangeEvents(IStorageEventsCallback *callback)
{
  bool b = xbevent;
  xbevent = false;
  return b;
}

CDetectDisc::CDetectDisc(const std::string &strPath, const bool bautorun)
  : m_strPath(strPath), m_bautorun(bautorun)
{
}

bool CDetectDisc::DoWork()
{
#ifdef HAS_DVD_DRIVE
  CLog::Log(LOGDEBUG, "{}: Optical media found in drive {}", __FUNCTION__, m_strPath);
  CMediaSource share;
  share.strPath = m_strPath;
  share.strStatus = CServiceBroker::GetMediaManager().GetDiskLabel(share.strPath);
  share.strDiskUniqueId = CServiceBroker::GetMediaManager().GetDiskUniqueId(share.strPath);
  if (CServiceBroker::GetMediaManager().IsAudio(share.strPath))
    share.strStatus = "Audio-CD";
  else if(share.strStatus == "")
    share.strStatus = g_localizeStrings.Get(446);
  share.strName = share.strPath;
  share.m_ignore = true;
  share.m_iDriveType = CMediaSource::SOURCE_TYPE_DVD;
  CServiceBroker::GetMediaManager().AddAutoSource(share, m_bautorun);
#endif
  return true;
}
