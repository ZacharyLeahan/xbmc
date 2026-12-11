// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>
#include "filesystem/IDirectory.h"
inline constexpr int N64IndexCache = 7354;
inline constexpr int NesIndexCache = 7353;
inline constexpr int SnesIndexCache = 7352; // independent of the transient Programs window cache
inline constexpr char SnesReturnFile[] = "special://profile/snes-return.xml";
class CURL;
class CFileItemList;
namespace XFILE
{
class CConsoleDirectory : public IDirectory
{
public:
  bool GetDirectory(const CURL& url, CFileItemList& items) override;
  bool AllowAll() const override { return true; } // The index contains only supported ROM files.
  DIR_CACHE_TYPE GetCacheType(const CURL&) const override { return DIR_CACHE_NEVER; }
private:
  bool ReadDirectory(const CURL& url, CFileItemList& items, const std::string& wanted);
};
}
std::string ReadSnesOverview(const std::string& path);

inline constexpr char GameSystemsPath[] = "consoles://platforms/";
void ClearGameCollectionSnapshot();
void LeaveGameCollection(bool returningHome);
void CheckHomeGameCollection(int activeWindow);
bool ReadDisplayedGameCollection(CFileItemList& items);
bool ReadPreparedGamePage(CFileItemList& items, int& total);
void RememberGameCollectionOrder(const CFileItemList& displayed);
bool IsGameCollection(const std::string& path);
std::string GameReturnFolder();
