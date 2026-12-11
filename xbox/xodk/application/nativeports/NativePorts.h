// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>
class CFileItem;
class CFileItemList;
namespace KODI::Xbox::NativePorts
{
void Discover(CFileItem& tile, const CFileItem& rom, const std::string& platform);
void AddStandalone(CFileItemList& rows, const CFileItemList& installed);
void RefreshStatus(CFileItem& tile);
bool CheckForUpdates();
std::string Action(const CFileItem& tile);
// Returns the launcher only after preparing the verified ROM for Play native.
std::string Activate(const CFileItem& tile, bool update = false);
void Launch(const std::string& launcher, const std::string& indexedPath);
} // namespace KODI::Xbox::NativePorts
