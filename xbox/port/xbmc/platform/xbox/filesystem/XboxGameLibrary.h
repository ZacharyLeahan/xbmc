// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <map>
#include <string>

class CFileItem;
class CFileItemList;
class CGUIDialogProgress;

struct XboxGameDetails
{
  std::string title, publisher, genre, released, poster, lastPlayed;
  int playCount{};
  std::string features;
  std::string nativeIcon;
};

// Reads a profile-local Redux catalog, if present, and overlays this profile's launch history.
// Keys are lowercase DOS paths so differently cased mount and folder names match.
std::map<std::string, XboxGameDetails> ReadXboxGameLibrary();
void ApplyXboxGameDetails(CFileItem& item, const XboxGameDetails& details);
enum class XboxGameScanResult { Completed, Canceled, Failed };
XboxGameScanResult ScanXboxGameMetadata(const CFileItemList& items, CGUIDialogProgress& progress);
bool ShowXboxGameInfo(const CFileItem& item);
void ShowXboxGameSaves(const CFileItem& item);
void BrowseXboxGameSaves();
std::string GetXboxGameOverview(const std::string& path);
void RememberXboxGameLaunch(const std::string& path);
