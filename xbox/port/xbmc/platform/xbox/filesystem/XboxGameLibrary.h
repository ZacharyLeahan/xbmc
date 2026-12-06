// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <map>
#include <string>

class CFileItem;

struct XboxGameDetails
{
  std::string title, publisher, genre, released, poster, lastPlayed;
};

// Reads a profile-local Redux catalog, if present, and overlays this profile's launch history.
// Keys are lowercase DOS paths so differently cased mount and folder names match.
std::map<std::string, XboxGameDetails> ReadXboxGameLibrary();
void ApplyXboxGameDetails(CFileItem& item, const XboxGameDetails& details);
bool ShowXboxGameInfo(const CFileItem& item);
void RememberXboxGameLaunch(const std::string& path);
