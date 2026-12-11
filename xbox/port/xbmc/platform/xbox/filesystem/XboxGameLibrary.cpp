// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxGameLibrary.h"
#include "XboxTitleImage.h"

#include "FileItem.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "dialogs/GUIDialogYesNo.h"
#include "dialogs/GUIDialogTextViewer.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "utils/CharsetConverter.h"
#include "utils/StringUtils.h"
#include "utils/log.h"
#include "utils/Variant.h"
#include "utils/URIUtils.h"
#include "utils/XBMCTinyXML.h"
#include "utils/XMLUtils.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>

#include <sqlite3.h>
#include <memory>
#include <optional>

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
struct GameCertificate
{
  uint32_t titleId{};
  std::string name;
};

GameCertificate ReadGameCertificate(const std::string& path)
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
  const uint64_t offset = static_cast<uint64_t>(certificate - base);
  constexpr size_t idOffset = 8;
  std::array<char16_t, nameCharacters> name{};
  GameCertificate result;
  if (offset + nameOffset + sizeof(name) > headersSize ||
      file.Seek(offset + idOffset) != static_cast<int64_t>(offset + idOffset) ||
      file.Read(&result.titleId, sizeof(result.titleId)) != sizeof(result.titleId) ||
      file.Read(name.data(), sizeof(name)) != sizeof(name))
    return {};

  const auto end = std::find(name.begin(), name.end(), u'\0');
  CCharsetConverter::utf16LEtoUTF8(std::u16string(name.begin(), end), result.name);
  StringUtils::Trim(result.name);
  return result;
}

// Xbox save metadata is a UTF-16LE, line-oriented Name=value file.
// A slot with unreadable text still has a useful folder name.
std::optional<std::string> ReadSaveName(const std::string& folder, const char* metadata)
{
  XFILE::CFile file;
  if (!file.Open(URIUtils::AddFileToFolder(folder, metadata)))
    return std::nullopt;
  const int64_t length = file.GetLength();
  if (length <= 0 || length > 65536 || (length & 1))
    return std::string{};
  std::u16string contents(length / 2, u'\0');
  if (file.Read(contents.data(), length) != length)
    return std::string{};
  if (contents.front() == u'\ufeff')
    contents.erase(0, 1);
  contents.resize(std::find(contents.begin(), contents.end(), u'\0') - contents.begin());
  std::string utf8;
  CCharsetConverter::utf16LEtoUTF8(contents, utf8);
  for (auto line : StringUtils::Split(utf8, "\n"))
  {
    StringUtils::Trim(line);
    if (StringUtils::StartsWithNoCase(line, "Name="))
    {
      auto name = line.substr(5);
      StringUtils::Trim(name);
      if (!name.empty())
        return name;
    }
  }
  return std::string{};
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

std::string ReadValues(const TiXmlElement* root, const char* name, const char* separator = ", ")
{
  std::vector<std::string> values;
  for (const auto* node = root->FirstChildElement(name); node; node = node->NextSiblingElement(name))
  {
    if (const char* value = node->GetText())
      values.emplace_back(value);
  }
  return StringUtils::Join(values, separator);
}

std::string CombineFeatures(std::string general, const std::string& online)
{
  if (general.empty())
    return online;
  if (!online.empty())
    general += " / " + online;
  return general;
}

std::string ReadFeatures(const TiXmlElement* root)
{
  std::vector<std::string> labels;
  for (const char* field : {"generalfeature", "features_general", "onlinefeature", "features_online"})
  {
    for (const auto* node = root->FirstChildElement(field); node; node = node->NextSiblingElement(field))
    {
      if (!node->GetText())
        continue;
      std::string text(node->GetText());
      StringUtils::Replace(text, " / ", ",");
      for (auto value : StringUtils::Split(text, ","))
      {
        StringUtils::Trim(value);
        if (!value.empty() && std::none_of(labels.begin(), labels.end(), [&](const auto& existing) {
              return StringUtils::EqualsNoCase(value, existing);
            }))
          labels.emplace_back(std::move(value));
      }
    }
  }
  return StringUtils::Join(labels, " / ");
}

std::string FindGameIcon(const std::string& launcher, uint32_t titleId)
{
  if (titleId)
  {
    const auto path = StringUtils::Format("E:\\UDATA\\{:08x}\\TitleImage.xbx", titleId);
    if (XFILE::CFile::Exists(path))
      return path;
  }
  XFILE::CFile file;
  uint32_t offset, length;
  return file.Open(launcher) && FindXboxTitleImage(file, offset, length) ? launcher : std::string{};
}

template<typename Callback>
void ReadLocalLaunches(Callback add)
{
  if (auto db = Open("XboxGameHistory.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT path,lastPlayed,COALESCE(playCount,1) FROM launches "
                                   "LEFT JOIN launch_counts USING(path)");
    if (!query)
      query = Prepare(db.get(), "SELECT path,lastPlayed,1 FROM launches");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      add(StringUtils::ToLower(Text(query.get(), 0)), Text(query.get(), 1), sqlite3_column_int(query.get(), 2));
    }
  }
}

}

uint32_t ReadXboxGameTitleId(const std::string& path)
{
  return ReadGameCertificate(path).titleId;
}

std::map<std::string, XboxGameDetails> ReadXboxGameLibrary()
{
  std::map<std::string, XboxGameDetails> games;
  if (auto db = Open("MyPrograms1.db", SQLITE_OPEN_READONLY))
  {
    // Redux MyPrograms1: games share the program table with other XBE types.
    auto query = Prepare(db.get(),
        "SELECT c00,c03,c11,c12,c22,c20,lastPlayed,playCount,c10 FROM program WHERE c02='game'");
    if (!query)
      query = Prepare(db.get(), "SELECT c00,c03,c11,c12,c22,c20,lastPlayed,0,c10 FROM program WHERE c02='game'");
    if (!query)
      query = Prepare(db.get(), "SELECT c00,c03,c11,c12,c22,c20,lastPlayed,playCount,NULL FROM program WHERE c02='game'");
    if (!query)
      query = Prepare(db.get(), "SELECT c00,c03,c11,c12,c22,c20,lastPlayed,0,NULL FROM program WHERE c02='game'");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      auto* row = query.get();
      auto entry = games.emplace(StringUtils::ToLower(Text(row, 0)),
                    XboxGameDetails{Text(row, 1), Text(row, 2), Text(row, 3), Text(row, 4),
                                    Text(row, 5), Text(row, 6), sqlite3_column_int(row, 7)});
      entry.first->second.developer = Text(row, 8);
    }
    auto trailers = Prepare(db.get(), "SELECT c00,c19 FROM program WHERE c02='game' AND c19<>''");
    while (trailers && sqlite3_step(trailers.get()) == SQLITE_ROW)
      games[StringUtils::ToLower(Text(trailers.get(), 0))].preview = Text(trailers.get(), 1);
    // Only allocate feature strings for titles with supplied Redux metadata.
    auto features = Prepare(db.get(), "SELECT c00,c14,c15 FROM program WHERE c02='game' "
                                      "AND (c14<>'' OR c15<>'')");
    while (features && sqlite3_step(features.get()) == SQLITE_ROW)
      games[StringUtils::ToLower(Text(features.get(), 0))].features =
          CombineFeatures(Text(features.get(), 1), Text(features.get(), 2));
  }
  if (auto db = Open("XboxGameMetadata.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT path,title,publisher,genre,released,developer FROM games");
    if (!query)
      query = Prepare(db.get(), "SELECT path,title,publisher,genre,released,NULL FROM games");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
    {
      auto& game = games[StringUtils::ToLower(Text(query.get(), 0))];
      auto* row = query.get();
      for (const auto& field : {std::make_pair(1, &game.title), {2, &game.publisher},
                                {3, &game.genre}, {4, &game.released}, {5, &game.developer}})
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
    auto features = Prepare(db.get(), "SELECT path,labels FROM game_features");
    while (features && sqlite3_step(features.get()) == SQLITE_ROW)
      games[StringUtils::ToLower(Text(features.get(), 0))].features = Text(features.get(), 1);
    auto installs = Prepare(db.get(), "SELECT path,stamp,small,full,fanart,thumbnail FROM installs");
    while (installs && sqlite3_step(installs.get()) == SQLITE_ROW)
    {
      auto* row = installs.get();
      auto& game = games[StringUtils::ToLower(Text(row, 0))];
      game.installStamp = sqlite3_column_int64(row, 1);
      game.art = {Text(row, 2), Text(row, 3), Text(row, 4), sqlite3_column_int(row, 5) != 0};
    }
    auto icons = Prepare(db.get(), "SELECT path,image FROM game_icons");
    while (icons && sqlite3_step(icons.get()) == SQLITE_ROW)
      games[StringUtils::ToLower(Text(icons.get(), 0))].nativeIcon = Text(icons.get(), 1);
  }
  ReadLocalLaunches([&](const std::string& path, const std::string& date, int count) {
    auto& game = games[path];
    game.lastPlayed = std::max(game.lastPlayed, date);
    game.playCount += count;
  });
  for (auto& entry : games)
  {
    auto& release = entry.second.released;
    const auto year = release.substr(0, 4);
    if (year.size() != 4 || year.find_first_not_of("0123456789") != std::string::npos ||
        year == "1601" || year == "0000")
      release.clear();
  }
  return games;
}

void ApplyXboxGameDetails(CFileItem& item, const XboxGameDetails& game)
{
  if (!game.title.empty())
    item.SetLabel(game.title);
  item.SetProperty("game.publisher", game.publisher);
  item.SetProperty("game.developer", game.developer);
  if (!game.preview.empty()) item.SetProperty("game.preview", game.preview);
  item.SetProperty("game.genre", game.genre);
  item.SetProperty("game.year", game.released.substr(0, 4));
  item.SetProperty("game.lastplayed", game.lastPlayed);
  item.m_iprogramCount = game.playCount;
  if (!game.features.empty())
    item.SetProperty("game.features", game.features);
}

XboxGameScanResult ScanXboxGameMetadata(CGUIDialogProgress& progress)
{
  auto db = Open("XboxGameMetadata.db", SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE);
  if (!db || sqlite3_exec(db.get(),
      "CREATE TABLE IF NOT EXISTS games (path TEXT PRIMARY KEY COLLATE NOCASE, title TEXT, "
      "publisher TEXT, genre TEXT, released TEXT, overview TEXT, developer TEXT);"
      "CREATE TABLE IF NOT EXISTS xbe_titles (path TEXT PRIMARY KEY COLLATE NOCASE,title TEXT);"
      "CREATE TABLE IF NOT EXISTS game_features (path TEXT PRIMARY KEY COLLATE NOCASE,labels TEXT NOT NULL);"
      "CREATE TABLE IF NOT EXISTS installs(path TEXT PRIMARY KEY COLLATE NOCASE,stamp INTEGER,small TEXT,full TEXT,fanart TEXT,thumbnail INTEGER);"
      "CREATE TABLE IF NOT EXISTS game_icons (path TEXT PRIMARY KEY COLLATE NOCASE,image TEXT NOT NULL)", nullptr, nullptr, nullptr) != SQLITE_OK)
    return XboxGameScanResult::Failed;
  if (!Prepare(db.get(), "SELECT developer FROM games LIMIT 0") &&
      sqlite3_exec(db.get(), "ALTER TABLE games ADD COLUMN developer TEXT", nullptr, nullptr, nullptr) != SQLITE_OK)
    return XboxGameScanResult::Failed;
  auto update = Prepare(db.get(), "INSERT OR REPLACE INTO games "
      "(path,title,publisher,genre,released,overview,developer) VALUES (?,?,?,?,?,?,?)");
  auto remove = Prepare(db.get(), "DELETE FROM games WHERE path=?");
  auto fallback = Prepare(db.get(), "INSERT OR REPLACE INTO xbe_titles VALUES (?,?)");
  auto writeFeatures = Prepare(db.get(), "INSERT OR REPLACE INTO game_features VALUES (?,?)");
  auto clearFeatures = Prepare(db.get(), "DELETE FROM game_features WHERE path=?");
  auto writeIcon = Prepare(db.get(), "INSERT OR REPLACE INTO game_icons VALUES (?,?)");
  auto clearIcon = Prepare(db.get(), "DELETE FROM game_icons WHERE path=?");
  auto storeInstall = Prepare(db.get(), "INSERT OR REPLACE INTO installs VALUES (?,?,?,?,?,?)");
  if (!storeInstall || !update || !remove || !fallback || !writeFeatures || !clearFeatures || !writeIcon || !clearIcon ||
      sqlite3_exec(db.get(), "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) != SQLITE_OK)
    return XboxGameScanResult::Failed;

  progress.SetHeading(653);
  progress.SetCanCancel(true);
  progress.ShowProgressBar(true);
  progress.SetPercentage(0);
  progress.Open();
  auto result = XboxGameScanResult::Completed;
  const auto folders = ListXboxGameFolders();
  unsigned scanned = 0;
  auto nextProgress = std::chrono::steady_clock::now();
  for (size_t i = 0; i < folders.size(); ++i)
  {
    const auto& folder = folders[i];
    if (std::chrono::steady_clock::now() >= nextProgress)
    {
      progress.SetText(URIUtils::GetFileName(folder.path));
      progress.SetPercentage(100 * (i + 1) / folders.size());
      progress.Progress();
      nextProgress = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
    }
    if (progress.IsCanceled())
    {
      result = XboxGameScanResult::Canceled;
      break;
    }
    XboxInstallArt art;
    if (!InspectXboxInstall(folder.path, art))
      continue;
    ++scanned;
    const auto path = URIUtils::AddFileToFolder(folder.path, "default.xbe");
    sqlite3_bind_text(storeInstall.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(storeInstall.get(), 2, folder.stamp);
    sqlite3_bind_text(storeInstall.get(), 3, art.small.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(storeInstall.get(), 4, art.full.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(storeInstall.get(), 5, art.fanart.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(storeInstall.get(), 6, art.thumbnail);
    if (sqlite3_step(storeInstall.get()) != SQLITE_DONE)
    {
      result = XboxGameScanResult::Failed;
      break;
    }
    sqlite3_reset(storeInstall.get());
    CXBMCTinyXML document;
    const bool hasDescription = LoadGameDescription(path, document);
    const auto features = hasDescription
        ? ReadFeatures(document.RootElement())
        : std::string{};
    auto* featureQuery = features.empty() ? clearFeatures.get() : writeFeatures.get();
    sqlite3_bind_text(featureQuery, 1, path.c_str(), -1, SQLITE_TRANSIENT);
    if (!features.empty())
      sqlite3_bind_text(featureQuery, 2, features.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(featureQuery) != SQLITE_DONE)
    {
      result = XboxGameScanResult::Failed;
      break;
    }
    sqlite3_reset(featureQuery);
    const auto title = hasDescription ? XMLUtils::GetString(document.RootElement(), "title") : std::string{};
    const bool needsIcon = art.small.empty() && art.full.empty() && !art.thumbnail;
    const auto certificate = needsIcon || title.empty() ? ReadGameCertificate(path) : GameCertificate{};
    const auto icon = needsIcon ? FindGameIcon(path, certificate.titleId) : std::string{};
    auto* iconQuery = icon.empty() ? clearIcon.get() : writeIcon.get();
    sqlite3_bind_text(iconQuery, 1, path.c_str(), -1, SQLITE_TRANSIENT);
    if (!icon.empty())
      sqlite3_bind_text(iconQuery, 2, icon.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(iconQuery) != SQLITE_DONE)
    {
      result = XboxGameScanResult::Failed;
      break;
    }
    sqlite3_reset(iconQuery);
    if (title.empty())
    {
      sqlite3_bind_text(fallback.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(fallback.get(), 2, certificate.name.c_str(), -1, SQLITE_TRANSIENT);
      if (sqlite3_step(fallback.get()) != SQLITE_DONE)
      {
        result = XboxGameScanResult::Failed;
        break;
      }
      sqlite3_reset(fallback.get());
    }
    if (!hasDescription)
    {
      sqlite3_bind_text(remove.get(), 1, path.c_str(), -1, SQLITE_TRANSIENT);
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
    for (const auto& field : {path, title,
                              ReadValues(root, "publisher", " / "), ReadValues(root, "genre"),
                              release, XMLUtils::GetString(root, "overview"), ReadValues(root, "developer", " / ")})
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
  CLog::Log(LOGNOTICE, "Xbox Games scan processed {} installations, committed={}", scanned, result == XboxGameScanResult::Completed);
  progress.Close();
  return result;
}

std::string GetRomOverview(const std::string& platform, const std::string& title)
{
  std::string key = platform + "/";
  for (unsigned char c : title)
  {
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key += c;
  }
  return ReadOverview("RomDescriptions.db",
                      "SELECT body FROM names JOIN descriptions USING(id) WHERE name=?", key);
}

std::map<std::string, std::string> ReadPreviewChoices(const std::vector<std::string>& games)
{
  std::map<std::string, std::string> choices;
  auto db = Open("GamePreviewChoices.db", SQLITE_OPEN_READONLY);
  if (!db) return choices;
  if (!games.empty())
  {
    auto query = Prepare(db.get(), "SELECT clip FROM choices WHERE game=?");
    if (!query) return choices;
    for (const auto& game : games)
    {
      const auto key = StringUtils::ToLower(game);
      sqlite3_bind_text(query.get(), 1, key.c_str(), -1, SQLITE_TRANSIENT);
      if (sqlite3_step(query.get()) == SQLITE_ROW) choices.emplace(key, Text(query.get(), 0));
      sqlite3_reset(query.get());
    }
  }
  else
  {
    auto query = Prepare(db.get(), "SELECT game, clip FROM choices");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
      choices.emplace(Text(query.get(), 0), Text(query.get(), 1));
  }
  return choices;
}

bool SavePreviewChoice(const std::string& game, const std::string& clip)
{
  return SaveGameMediaChoices({{game, clip, false}});
}

std::map<std::string, std::string> ReadGameCoverChoices()
{
  std::map<std::string, std::string> covers;
  auto db = Open("GamePreviewChoices.db", SQLITE_OPEN_READONLY);
  if (db)
  {
    auto query = Prepare(db.get(), "SELECT game, cover FROM covers");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
      covers.emplace(Text(query.get(), 0), Text(query.get(), 1));
  }
  return covers;
}

bool SaveGameMediaChoices(const std::vector<XboxMediaChoice>& choices)
{
  auto db = Open("GamePreviewChoices.db", SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
  if (!db ||
      sqlite3_exec(db.get(),
                   "BEGIN IMMEDIATE;"
                   "CREATE TABLE IF NOT EXISTS choices(game TEXT PRIMARY KEY, clip TEXT NOT NULL);"
                   "CREATE TABLE IF NOT EXISTS covers(game TEXT PRIMARY KEY, cover TEXT NOT NULL);",
                   nullptr, nullptr, nullptr) != SQLITE_OK)
    return false;
  auto clips = Prepare(db.get(), "INSERT OR REPLACE INTO choices VALUES (?,?)");
  auto covers = Prepare(db.get(), "INSERT OR REPLACE INTO covers VALUES (?,?)");
  if (!clips || !covers)
    return false;
  for (const auto& choice : choices)
  {
    auto* row = choice.cover ? covers.get() : clips.get();
    auto key = StringUtils::ToLower(choice.game);
    sqlite3_bind_text(row, 1, key.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(row, 2, choice.path.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(row) != SQLITE_DONE)
      return false;
    sqlite3_reset(row);
  }
  return sqlite3_exec(db.get(), "COMMIT", nullptr, nullptr, nullptr) == SQLITE_OK;
}

std::string FindEmustationXboxPreview(const std::string& path)
{
  CXBMCTinyXML doc;
  if (!LoadGameDescription(path, doc)) return {};
  auto id = XMLUtils::GetString(doc.RootElement(), "titleid");
  auto title = XMLUtils::GetString(doc.RootElement(), "title");
  StringUtils::Trim(id);
  StringUtils::Trim(title);
  if (title.empty() || id.size() != 8 || id.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
    return {};
  for (char drive : {'F', 'E', 'G'})
  {
    const auto clip = StringUtils::Format("{}:\\Apps\\Xbmc-Emustation\\emustation\\media\\xbox\\videos\\{}\\{}.mp4",
                                          drive, title.substr(0, 1), id);
    if (XFILE::CFile::Exists(clip)) return clip;
  }
  return {};
}

std::string GetXboxGameOverview(const std::string& path)
{
  auto overview = ReadOverview("XboxGameMetadata.db", "SELECT overview FROM games WHERE path=?", path);
  if (overview.empty())
    overview = ReadOverview("MyPrograms1.db", "SELECT c04 FROM program WHERE c00=? COLLATE NOCASE AND c02='game'", path);
  if (overview.empty())
  {
    CXBMCTinyXML doc;
    if (LoadGameDescription(path, doc))
      overview = XMLUtils::GetString(doc.RootElement(), "overview");
  }
  return overview;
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
  const auto features = item.GetProperty("game.features").asString();
  if (!features.empty())
    text += (text.empty() ? "" : "\n") + features;
  // The overview can run to several paragraphs. Read only the selected game's
  // text, even when the full library is open on a 64 MiB console.
  const auto overview = GetXboxGameOverview(item.GetPath());
  if (!text.empty() && !overview.empty())
    text += "\n\n";
  text += overview;
  const auto cover = item.HasArt("poster") ? item.GetArt("poster") : item.GetArt("thumb");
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

namespace
{
int SelectSaveItem(CFileItemList& items, const std::string& heading, int selected)
{
  auto* list = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
  if (!list)
    return -1;
  list->Reset();
  list->SetHeading(heading);
  list->SetItems(items);
  list->SetSelected(selected);
  list->SetUseDetails(true);
  list->Open();
  const int index = list->GetSelectedItem();
  return list->IsConfirmed() && index >= 0 && index < items.Size() ? index : -1;
}

bool ShowSaveSlots(const std::string& title, const std::string& folder)
{
  const auto heading = StringUtils::Format(g_localizeStrings.Get(39324), title);
  CFileItemList slots, saves;
  if (XFILE::CDirectory::GetDirectory(folder, slots, "", XFILE::DIR_FLAG_BYPASS_CACHE))
  {
    for (const auto& slot : slots)
    {
      if (!slot->m_bIsFolder || slot->IsParentFolder())
        continue;
      const auto name = ReadSaveName(slot->GetPath(), "SaveMeta.xbx");
      if (!name)
        continue;
      if (!name->empty())
        slot->SetLabel(*name);
      for (const auto& image : {URIUtils::AddFileToFolder(slot->GetPath(), "SaveImage.xbx"),
                                URIUtils::AddFileToFolder(slot->GetPath(), "TitleImage.xbx"),
                                URIUtils::AddFileToFolder(folder, "TitleImage.xbx"),
                                URIUtils::AddFileToFolder(folder, "SaveImage.xbx")})
      {
        if (XFILE::CFile::Exists(image))
        {
          slot->SetArt("thumb", image);
          slot->SetArt("icon", image);
          break;
        }
      }
      slot->SetLabel2(slot->m_dateTime.GetAsLocalizedDateTime(false, false));
      saves.Add(slot);
    }
  }
  if (saves.IsEmpty())
  {
    KODI::MESSAGING::HELPERS::ShowOKDialogText(heading, 39326);
    return false;
  }
  saves.Sort(SortByLabel, SortOrderAscending);
  int selected = 0;
  while ((selected = SelectSaveItem(saves, heading, selected)) >= 0)
  {
    const auto& save = saves[selected];
    bool canceled = false;
    if (CGUIDialogYesNo::ShowAndGetInput(save->GetLabel(), save->GetLabel2(), save->GetPath(), "",
                                        canceled, 186, 10003, CGUIDialogYesNo::NO_TIMEOUT))
    {
      CServiceBroker::GetGUI()->GetWindowManager().ActivateWindow(WINDOW_FILES, save->GetPath());
      return true;
    }
  }
  return false;
}

} // namespace

void ShowXboxGameSaves(const CFileItem& item)
{
  const auto game = ReadGameCertificate(item.GetPath());
  if (!game.titleId)
  {
    KODI::MESSAGING::HELPERS::ShowOKDialogText(item.GetLabel(), 39325);
    return;
  }
  ShowSaveSlots(item.GetLabel(), StringUtils::Format("E:\\UDATA\\{:08x}\\", game.titleId));
}

void BrowseXboxGameSaves()
{
  CFileItemList folders, titles;
  XFILE::CDirectory::GetDirectory("E:\\UDATA\\", folders, "", XFILE::DIR_FLAG_BYPASS_CACHE);
  for (const auto& title : folders)
  {
    if (!title->m_bIsFolder || title->IsParentFolder())
      continue;
    const auto id = title->GetLabel();
    if (id.size() != 8 || id.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
      continue;
    const auto name = ReadSaveName(title->GetPath(), "TitleMeta.xbx");
    if (!name)
    {
      // Homebrew can create slots without a title metadata file. Show those
      // saves by title ID while skipping unrelated application data folders.
      CFileItemList slots;
      XFILE::CDirectory::GetDirectory(title->GetPath(), slots, "", XFILE::DIR_FLAG_BYPASS_CACHE);
      bool hasSave = false;
      for (const auto& slot : slots)
        if (slot->m_bIsFolder && !slot->IsParentFolder() &&
            XFILE::CFile::Exists(URIUtils::AddFileToFolder(slot->GetPath(), "SaveMeta.xbx")))
        {
          hasSave = true;
          break;
        }
      if (!hasSave)
        continue;
    }
    if (name && !name->empty())
    {
      title->SetLabel(*name);
      title->SetLabel2(id);
    }
    const auto icon = URIUtils::AddFileToFolder(title->GetPath(), "TitleImage.xbx");
    if (XFILE::CFile::Exists(icon))
      title->SetArt("thumb", icon);
    titles.Add(title);
  }
  if (titles.IsEmpty())
  {
    KODI::MESSAGING::HELPERS::ShowOKDialogText(39323, 39326);
    return;
  }
  titles.Sort(SortByLabel, SortOrderAscending);
  int selected = 0;
  const auto heading = g_localizeStrings.Get(39323);
  while ((selected = SelectSaveItem(titles, heading, selected)) >= 0)
    if (ShowSaveSlots(titles[selected]->GetLabel(), titles[selected]->GetPath()))
      return;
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

std::map<std::string, XboxPlayHistory> ReadXboxPlayHistory()
{
  std::map<std::string, XboxPlayHistory> history;
  if (auto db = Open("MyPrograms1.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT c00,lastPlayed,playCount FROM program WHERE c02='game' "
                                   "AND (lastPlayed > '' OR playCount > 0)");
    if (!query)
      query = Prepare(db.get(), "SELECT c00,lastPlayed,0 FROM program WHERE c02='game' AND lastPlayed > ''");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
      history.emplace(StringUtils::ToLower(Text(query.get(), 0)),
                      XboxPlayHistory{Text(query.get(), 1), sqlite3_column_int(query.get(), 2)});
  }
  ReadLocalLaunches([&](const std::string& path, const std::string& date, int count) {
    auto& record = history[path];
    record.lastPlayed = std::max(record.lastPlayed, date);
    record.playCount += count;
  });
  return history;
}

std::map<std::string, std::string> ReadGameLaunchTimes()
{
  std::map<std::string, std::string> times;
  if (auto db = Open("XboxGameHistory.db", SQLITE_OPEN_READONLY))
  {
    auto query = Prepare(db.get(), "SELECT path,lastPlayed FROM launches");
    while (query && sqlite3_step(query.get()) == SQLITE_ROW)
      times.emplace(StringUtils::ToLower(Text(query.get(), 0)), Text(query.get(), 1));
  }
  return times;
}
