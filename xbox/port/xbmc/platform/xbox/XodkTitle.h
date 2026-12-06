// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <xodk/console/storage.hpp>
#include <xodk/title/title.hpp>

#include "utils/StringUtils.h"

#include <string>

namespace KODI::Xbox
{
// Drive aliases belong to this title. The next kernel boot must receive the
// backing device path, including for an optical disc or an extended partition.
inline bool LaunchTitle(const std::string& path)
{
  if (path.size() >= 3 && path[1] == ':' && (path[2] == '\\' || path[2] == '/'))
  {
    auto device = xodk::console::storage::GetDriveTarget(path[0]);
    if (device.empty())
      return false;
    // Booting the root title of a mounted game disc uses the firmware disc
    // boot sequence. Subdirectory executables still use an explicit path.
    if (StringUtils::EqualsNoCase(device, "\\Device\\CdRom0") &&
        StringUtils::EqualsNoCase(path.substr(3), "default.xbe"))
      xodk::title::Reboot();
    if (device.back() != '\\')
      device += '\\';
    device.append(path, 3);
    return xodk::title::LaunchTitle(device.c_str(), nullptr);
  }
  return xodk::title::LaunchTitle(path.c_str(), nullptr);
}
}
