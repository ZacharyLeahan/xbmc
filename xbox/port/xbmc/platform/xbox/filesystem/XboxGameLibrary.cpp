// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxGameLibrary.h"

#include "FileItem.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogTextViewer.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "utils/CharsetConverter.h"
#include "utils/StringUtils.h"
#include "utils/log.h"
#include "utils/Variant.h"
#include "utils/URIUtils.h"
#include "utils/XBMCTinyXML.h"
#include "utils/XMLUtils.h"

#include <algorithm>
#include <array>
#include <cstring>

#include <sqlite3.h>
#include <memory>

namespace
{
using Database = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;
using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;

Database Open(const char* name, int flags)
{
  const auto path = CSpecialProtocol::TranslatePath(std::string("special://database/") + name);
  sqlite3* handle = nullptr;
  const int result = sqlite3_open_v2(path.c_str(), &handle, flags, nullptr);
  Database db{handle, sqlite3_close};
  if (result != SQLITE_OK)
    db.reset();
  return db;
}

Statement Prepare(sqlite3* db, const char* sql)
{
  sqlite3_stmt* statement = nullptr;
  sqlite3_prepare_v2(db, sql, -1, &statement, nullptr);
  return Statement{statement, sqlite3_finalize};
}

std::string Text(sqlite3_stmt* row, int column)
{
  const auto* text = sqlite3_column_text(row, column);
  return text ? reinterpret_cast<const char*>(text) : "";
}

std::string ReadOverview(const char* database, const char* sql, const std::string& path)
{
  auto db = Open(database, SQLITE_OPEN_READONLY);
  if (!db)
    return {};
  auto query = Prepare(db.get(), sql);
  if (!query)
    return {};
  sqlite3_bind_text(query.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
  return sqlite3_step(query.get()) == SQLITE_ROW ? Text(query.get(), 0) : std::string{};
}

// Read only the XBE header fields and certificate name. A scan of hundreds of
// games should never pull each executable or its executable sections into RAM.
std::string ReadXbeTitle(const std::string& path)
{
  constexpr size_t headerEnd = 0x11c;
  constexpr size_t nameOffset = 0x0c;
  constexpr size_t nameCharacters = 40;
  XFILE::CFile file;
  std::array<uint8_t, headerEnd> header{};
  if (!file.Open(path) || file.Read(header.data(), header.size()) != header.size() ||
      std::memcmp(header.data(), "XBEH", 4) != 0)
    return {};

  const auto word = [&header](size_t offset) {
    uint32_t value;
    std::memcpy(&value, header.data() + offset, sizeof(value));
    return value; // Original Xbox is little-endian.
  };
  const uint32_t base = word(0x104);
  const uint32_t headersSize = word(0x108);
  const uint32_t certificate = word(0x118);
  if (certificate < base || headersSize > file.GetLength())
    return {};
  const uint64_t offset = static_cast<uint64_t>(certificate - base) + nameOffset;
  std::array<char16_t, nameCharacters> name{};
  if (offset + sizeof(name) > headersSize || file.Seek(offset) != static_cast<int64_t>(offset) ||
      file.Read(name.data(), sizeof(name)) != sizeof(name))
    return {};

  const auto end = std::find(name.begin(), name.end(), u'\0');
  std::string title;
  CCharsetConverter::utf16LEtoUTF8(std::u16string(name.begin(), end), title);
  StringUtils::Trim(title);
  return title;
}

// Redux checks these names in the same order when scanning an executable.
bool LoadGameDescription(const std::string& launcher, CXBMCTinyXML& document)
{
  const auto folder = URIUtils::GetDirectory(launcher);
  for (const auto& path : {URIUtils::ReplaceExtension(launcher, ".nfo"),
                           URIUtils::AddFileToFolder(folder, "program.nfo"),
                           URIUtils::AddFileToFolder(folder, "_resources", "default.xml")})
  {
    if (XFILE::CFile::Exists(path) && document.LoadFile(path) && document.RootElement())
      return true;
  }
  return false;
}

std::string ReadValues(const TiXmlElement* root, const char* name)
{
  std::vector<std::string> values;
  for (const auto* node = root->FirstChildElement(name); node; node = node->NextSiblingElement(name))
  {
    if (const char* value = node->GetText())
      values.emplace_back(value);
  }
  return StringUtils::Join(values, ", ");
}

}

std::map<std::string, XboxGameDetails> ReadXboxGameLibrary()
{
  std::map<std::string, XboxGameDetails> games;
  if (auto db = Open("MyPrograms1.db", SQLITE_OPEN_READONLY))
  {
    // Redux MyPrograms1: games share the program table with other XBE types.
    auto query = Prepare(db.get(),
        "SELECT c00,c03,c11,c12,c22,c20,lastPlayed,playCount FROM program WHERE c02='game'");
    if (!query)
      query = Prepare(db.get(), "SELECT c00,c03,c11,c12,c22,c20,lastPlayed,0 FROM program WHERE c02='game'");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      auto* row = query.get();
      games.emplace(StringUtils::ToLower(Text(row, 0)),
                    XboxGameDetails{Text(row, 1), Text(row, 2), Text(row, 3), Text(row, 4),
                                    Text(row, 5), Text(row, 6), sqlite3_column_int(row, 7)});
    }
  }
  if (auto db = Open("XboxGameMetadata.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT path,title,publisher,genre,released FROM games");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      auto& game = games[StringUtils::ToLower(Text(query.get(), 0))];
      auto* row = query.get();
      for (const auto& field : {std::make_pair(1, &game.title), {2, &game.publisher},
                                {3, &game.genre}, {4, &game.released}})
      {
        const auto value = Text(row, field.first);
        if (!value.empty())
          *field.second = value;
      }
    }
    auto fallback = Prepare(db.get(), "SELECT path,title FROM xbe_titles");
    while (fallback && sqlite3_step(fallback.get()) == SQLITE_ROW)
    {
      auto& game = games[StringUtils::ToLower(Text(fallback.get(), 0))];
      if (game.title.empty())
        game.title = Text(fallback.get(), 1);
    }
  }
  if (auto db = Open("XboxGameHistory.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT path,lastPlayed,COALESCE(playCount,1) FROM launches "
                                   "LEFT JOIN launch_counts USING(path)");
    if (!query)
      query = Prepare(db.get(), "SELECT path,lastPlayed,1 FROM launches");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      auto& game = games[StringUtils::ToLower(Text(query.get(), 0))];
      game.lastPlayed = std::max(game.lastPlayed, Text(query.get(), 1));
      game.playCount += sqlite3_column_int(query.get(), 2);
    }
  }
  return games;
}

void ApplyXboxGameDetails(CFileItem& item, const XboxGameDetails& game)
{
  if (!game.title.empty())
    item.SetLabel(game.title);
  item.SetProperty("game.publisher", game.publisher);
  item.SetProperty("game.genre", game.genre);
  item.SetProperty("game.year", game.released.substr(0, 4));
  item.SetProperty("game.lastplayed", game.lastPlayed);
  item.m_iprogramCount = game.playCount;
}

XboxGameScanResult ScanXboxGameMetadata(const CFileItemList& items, CGUIDialogProgress& progress)
{
  auto db = Open("XboxGameMetadata.db", SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE);
  if (!db || sqlite3_exec(db.get(),
      "CREATE TABLE IF NOT EXISTS games (path TEXT PRIMARY KEY COLLATE NOCASE, title TEXT, "
      "publisher TEXT, genre TEXT, released TEXT, overview TEXT);"
      "CREATE TABLE IF NOT EXISTS xbe_titles (path TEXT PRIMARY KEY COLLATE NOCASE,title TEXT)", nullptr, nullptr, nullptr) != SQLITE_OK)
    return XboxGameScanResult::Failed;
  auto update = Prepare(db.get(), "INSERT OR REPLACE INTO games VALUES (?,?,?,?,?,?)");
  auto remove = Prepare(db.get(), "DELETE FROM games WHERE path=?");
  auto fallback = Prepare(db.get(), "INSERT OR REPLACE INTO xbe_titles VALUES (?,?)");
  if (!update || !remove || !fallback || sqlite3_exec(db.get(), "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) != SQLITE_OK)
    return XboxGameScanResult::Failed;

  progress.SetHeading(653);
  progress.SetCanCancel(true);
  progress.ShowProgressBar(true);
  progress.SetPercentage(0);
  progress.Open();
  auto result = XboxGameScanResult::Completed;
  for (int i = 0; i < items.Size(); ++i)
  {
    const auto& item = items[i];
    if (item->m_bIsFolder || !URIUtils::HasExtension(item->GetPath(), ".xbe"))
      continue;
    progress.SetText(item->GetLabel());
    progress.SetPercentage(100 * (i + 1) / items.Size());
    progress.Progress();
    if (progress.IsCanceled())
    {
      result = XboxGameScanResult::Canceled;
      break;
    }
    CXBMCTinyXML document;
    const bool hasDescription = LoadGameDescription(item->GetPath(), document);
    const auto title = hasDescription ? XMLUtils::GetString(document.RootElement(), "title") : std::string{};
    if (title.empty())
    {
      const auto xbeTitle = ReadXbeTitle(item->GetPath());
      sqlite3_bind_text(fallback.get(), 1, item->GetPath().c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(fallback.get(), 2, xbeTitle.c_str(), -1, SQLITE_TRANSIENT);
      if (sqlite3_step(fallback.get()) != SQLITE_DONE)
      {
        result = XboxGameScanResult::Failed;
        break;
      }
      sqlite3_reset(fallback.get());
    }
    if (!hasDescription)
    {
      sqlite3_bind_text(remove.get(), 1, item->GetPath().c_str(), -1, SQLITE_TRANSIENT);
      if (sqlite3_step(remove.get()) != SQLITE_DONE)
      {
        result = XboxGameScanResult::Failed;
        break;
      }
      sqlite3_reset(remove.get());
      continue;
    }
    const auto* root = document.RootElement();
    auto release = XMLUtils::GetString(root, "releasedate");
    if (release.empty())
      release = XMLUtils::GetString(root, "year");
    int column = 1;
    for (const auto& field : {item->GetPath(), title,
                              ReadValues(root, "publisher"), ReadValues(root, "genre"),
                              release, XMLUtils::GetString(root, "overview")})
      sqlite3_bind_text(update.get(), column++, field.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(update.get()) != SQLITE_DONE)
    {
      result = XboxGameScanResult::Failed;
      break;
    }
    sqlite3_reset(update.get());
  }
  if (result == XboxGameScanResult::Completed &&
      sqlite3_exec(db.get(), "COMMIT", nullptr, nullptr, nullptr) != SQLITE_OK)
    result = XboxGameScanResult::Failed;
  if (result != XboxGameScanResult::Completed)
    sqlite3_exec(db.get(), "ROLLBACK", nullptr, nullptr, nullptr);
  progress.Close();
  return result;
}

bool ShowXboxGameInfo(const CFileItem& item)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogTextViewer>(
      WINDOW_DIALOG_TEXT_VIEWER);
  if (!dialog)
    return false;

  std::vector<std::string> byline;
  for (const char* key : {"game.year", "game.publisher", "game.genre"})
  {
    const auto value = item.GetProperty(key).asString();
    if (!value.empty())
      byline.push_back(value);
  }
  std::string text = StringUtils::Join(byline, "  |  ");
  // The overview can run to several paragraphs. Read only the selected game's
  // text, even when the full library is open on a 64 MiB console.
  auto overview = ReadOverview("XboxGameMetadata.db", "SELECT overview FROM games WHERE path=?", item.GetPath());
  if (overview.empty())
    overview = ReadOverview("MyPrograms1.db", "SELECT c04 FROM program WHERE c00=? COLLATE NOCASE AND c02='game'", item.GetPath());
  if (!text.empty() && !overview.empty())
    text += "\n\n";
  text += overview;
  const auto cover = item.GetArt("poster");
  if (!cover.empty())
  {
    dialog->SetProperty("XboxGameCover", cover);
    dialog->SetProperty("XboxGameDescription", text.empty() ? item.GetPath() : text);
  }
  dialog->SetHeading(item.GetLabel());
  dialog->SetText(text.empty() ? item.GetPath() : text);
  dialog->UseMonoFont(false);
  dialog->Open();
  dialog->SetProperty("XboxGameCover", {});
  dialog->SetProperty("XboxGameDescription", {});
  return true;
}

void RememberXboxGameLaunch(const std::string& path)
{
  auto db = Open("XboxGameHistory.db", SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE);
  // Keep the two-column launch table usable by earlier Omega builds. A trigger
  // counts inserts from either version. Older history establishes one known play.
  constexpr char schema[] =
      "CREATE TABLE IF NOT EXISTS launches (path TEXT PRIMARY KEY COLLATE NOCASE, lastPlayed TEXT NOT NULL);"
      "CREATE TABLE IF NOT EXISTS launch_counts (path TEXT PRIMARY KEY COLLATE NOCASE, playCount INTEGER NOT NULL);"
      "CREATE TRIGGER IF NOT EXISTS count_game_launch BEFORE INSERT ON launches BEGIN "
      "INSERT INTO launch_counts(path,playCount) VALUES(NEW.path,1+EXISTS(SELECT 1 FROM launches WHERE path=NEW.path)) "
      "ON CONFLICT(path) DO UPDATE SET playCount=playCount+1; END;";
  if (!db || sqlite3_exec(db.get(), schema, nullptr, nullptr, nullptr) != SQLITE_OK)
    return;
  auto query = Prepare(db.get(), "INSERT OR REPLACE INTO launches VALUES (?, ?)");
  if (query)
  {
    const auto now = CDateTime::GetCurrentDateTime().GetAsDBDateTime();
    sqlite3_bind_text(query.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(query.get(), 2, now.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(query.get()) != SQLITE_DONE)
      CLog::Log(LOGWARNING, "Xbox Games could not save launch history");
  }
}
