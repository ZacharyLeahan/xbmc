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
bool PrefersPort(const CFileItem& tile);
bool RememberVersion(const CFileItem& tile, bool port);
// Returns a launch path once setup and any required ROM checks are complete.
std::string Activate(const CFileItem& tile, bool update = false);
void Launch(const std::string& launcher, const std::string& indexedPath);
} // namespace KODI::Xbox::NativePorts
