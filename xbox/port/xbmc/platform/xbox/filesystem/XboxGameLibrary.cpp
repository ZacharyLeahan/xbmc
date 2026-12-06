// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxGameLibrary.h"

#include "FileItem.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogTextViewer.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "utils/StringUtils.h"
#include "utils/log.h"
#include "utils/Variant.h"

#include <algorithm>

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
}

std::map<std::string, XboxGameDetails> ReadXboxGameLibrary()
{
  std::map<std::string, XboxGameDetails> games;
  if (auto db = Open("MyPrograms1.db", SQLITE_OPEN_READONLY))
  {
    // Redux MyPrograms1: games share the program table with other XBE types.
    auto query = Prepare(db.get(),
        "SELECT c00,c03,c11,c12,c22,c20,lastPlayed FROM program WHERE c02='game'");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      auto* row = query.get();
      games.emplace(StringUtils::ToLower(Text(row, 0)),
                    XboxGameDetails{Text(row, 1), Text(row, 2), Text(row, 3), Text(row, 4),
                                    Text(row, 5), Text(row, 6)});
    }
  }
  if (auto db = Open("XboxGameHistory.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT path,lastPlayed FROM launches");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      auto& time = games[StringUtils::ToLower(Text(query.get(), 0))].lastPlayed;
      time = std::max(time, Text(query.get(), 1));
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
  if (auto db = Open("MyPrograms1.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT c04 FROM program WHERE c00=? COLLATE NOCASE AND c02='game'");
    if (query)
    {
      sqlite3_bind_text(query.get(), 1, item.GetPath().c_str(), -1, SQLITE_TRANSIENT);
      if (sqlite3_step(query.get()) == SQLITE_ROW)
      {
        const auto overview = Text(query.get(), 0);
        if (!text.empty() && !overview.empty())
          text += "\n\n";
        text += overview;
      }
    }
  }
  dialog->SetHeading(item.GetLabel());
  dialog->SetText(text.empty() ? item.GetPath() : text);
  dialog->UseMonoFont(false);
  dialog->Open();
  return true;
}

void RememberXboxGameLaunch(const std::string& path)
{
  auto db = Open("XboxGameHistory.db", SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE);
  if (!db || sqlite3_exec(db.get(), "CREATE TABLE IF NOT EXISTS launches (path TEXT PRIMARY KEY COLLATE NOCASE, lastPlayed TEXT NOT NULL)", nullptr, nullptr, nullptr) != SQLITE_OK)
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
