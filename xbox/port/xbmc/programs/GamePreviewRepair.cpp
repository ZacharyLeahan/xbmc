// SPDX-License-Identifier: GPL-2.0-or-later
#include "GamePreviewRepair.h"

#include "FileItem.h"
#include "GamePreview.h"
#include "ServiceBroker.h"
#include "TextureDatabase.h"
#include "dialogs/GUIDialogBusy.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "guilib/Texture.h"
#include "storage/MediaManager.h"
#include "threads/Event.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"

#include "platform/xbox/filesystem/XboxGameLibrary.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <future>
#include <set>
#include <utility>

#include <windows.h>

namespace
{
constexpr char videos[] = ".mp4|.xmv|.wmv|.avi|.mpg";
using Choices = std::map<std::string, std::string>;

template<typename Function>
bool WhileBusy(Function work,
               const std::atomic<int>* percentage = nullptr,
               int heading = 39444,
               const std::atomic<int>* checked = nullptr,
               int total = 0)
{
  CEvent done;
  std::atomic<bool> cancel{false};
  auto worker = std::async(std::launch::async, [&] {
    struct Signal { CEvent& event; ~Signal() { event.Set(); } } signal{done};
    work(cancel);
  });
  auto* progress = percentage ? CServiceBroker::GetGUI()->GetWindowManager()
                                    .GetWindow<CGUIDialogProgress>(WINDOW_DIALOG_PROGRESS) : nullptr;
  bool completed;
  if (progress)
  {
    progress->SetHeading(heading);
    progress->SetCanCancel(true);
    progress->SetPercentage(0);
    progress->Open();
    while (!done.Wait(std::chrono::milliseconds(16)) && !progress->IsCanceled())
    {
      if (checked)
      {
        const int count = checked->load();
        progress->SetText(count < total
                              ? StringUtils::Format(g_localizeStrings.Get(39465), count, total)
                              : g_localizeStrings.Get(39466));
      }
      progress->SetPercentage(percentage->load());
      progress->Progress();
    }
    completed = !progress->IsCanceled();
    progress->Close();
  }
  else
    completed = CGUIDialogBusy::WaitOnEvent(done, 100, true);
  cancel = true;
  worker.get();
  return completed;
}

bool VersionHasClip(const CFileItem& item, const Choices& choices)
{
  const auto saved = choices.find(StringUtils::ToLower(item.GetPath()));
  if (saved != choices.end() && CGamePreview::CanDecode(saved->second))
    return true;
  for (const auto& path : CGamePreview::CandidatePaths(item))
    if (XFILE::CFile::Exists(path) && CGamePreview::CanDecode(path))
      return true;
  if (!URIUtils::HasExtension(item.GetPath(), ".xbe"))
    return false;
  const auto shared = FindEmustationXboxPreview(item.GetPath());
  return !shared.empty() && CGamePreview::CanDecode(shared);
}

enum class PreviewSource
{
  Direct,
  Grouped,
  Missing
};

PreviewSource ResolvePreview(const CFileItem& game,
                             const Choices& choices,
                             const std::atomic<bool>& cancel)
{
  CFileItem primary(game.GetPath(), false);
  primary.SetProperty("game.preview", game.GetProperty("game.preview"));
  primary.SetProperty("snes.emulator", game.GetProperty("snes.emulator"));
  primary.SetArt("boxfront", game.GetArt("boxfront"));
  if (VersionHasClip(primary, choices))
    return PreviewSource::Direct;
  const auto& versions = game.GetProperty("game.other");
  for (unsigned i = 0; i < versions.size(); ++i)
  {
    CFileItem alternate(versions[i]["path"].asString(), false);
    alternate.SetProperty("game.preview", versions[i]["preview"]);
    alternate.SetProperty("snes.emulator", versions[i]["emulator"]);
    if (cancel)
      return PreviewSource::Missing;
    if (VersionHasClip(alternate, choices))
      return PreviewSource::Grouped;
  }
  return PreviewSource::Missing;
}

std::string SearchKey(const std::string& title)
{
  std::string key;
  for (unsigned char c : StringUtils::ToLower(title))
    if (c >= 128 || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) key += c;
  return key;
}

std::string CandidateCover(std::string clip)
{
  StringUtils::Replace(clip, '/', '\\');
  const auto videosFolder = StringUtils::ToLower(std::as_const(clip)).rfind("\\videos\\");
  if (videosFolder == std::string::npos) return {};
  clip.replace(videosFolder, 8, "\\boxart\\");
  for (const char* extension : {".png", ".jpg", ".jpeg"})
  {
    const auto cover = URIUtils::ReplaceExtension(clip, extension);
    if (XFILE::CFile::Exists(cover)) return cover;
  }
  return {};
}

void AddRow(CGUIDialogSelect& dialog, const std::string& title, const std::string& detail,
            const std::string& cover = {})
{
  CFileItem row(title);
  row.SetLabel2(detail);
  if (!cover.empty()) row.SetArt("thumb", cover);
  dialog.Add(row);
}

bool Repair(CGUIDialogSelect& dialog, const CFileItem& item, const CFileItemList& view)
{
  std::set<std::string> folders;
  auto addFolder = [&](const std::string& clip) {
    if (URIUtils::IsDOSPath(clip)) folders.insert(URIUtils::GetDirectory(clip));
  };
  for (const auto& clip : CGamePreview::CandidatePaths(item)) addFolder(clip);
  const auto platform = item.GetProperty("game.platform").asString();
  for (const auto& other : view)
    if (other->GetProperty("game.platform").asString() == platform)
      addFolder(other->GetProperty("game.preview").asString());

  auto query = item.GetLabel();
  for (;;)
  {
    const auto key = SearchKey(query);
    std::set<std::pair<bool, std::string>> matches;
    std::map<std::string, std::string> covers;
    if (!WhileBusy([&](const std::atomic<bool>& cancel) {
      for (const auto& folder : folders)
      {
        if (cancel) break;
        CFileItemList files;
        XFILE::CDirectory::GetDirectory(folder, files, videos, XFILE::DIR_FLAG_NO_FILE_DIRS);
        for (const auto& file : files)
        {
          if (cancel) break;
          if (file->m_bIsFolder) continue;
          auto stem = URIUtils::GetFileName(file->GetPath());
          stem.resize(stem.size() - URIUtils::GetExtension(stem).size());
          const auto name = SearchKey(stem);
          if (!key.empty() && name.find(key) != std::string::npos)
          {
            matches.emplace(name != key, file->GetPath());
            if (matches.size() > 50) matches.erase(std::prev(matches.end()));
          }
        }
      }
      for (const auto& match : matches)
      {
        if (cancel) break;
        covers.emplace(match.second, CandidateCover(match.second));
      }
    })) return false;
    dialog.Reset();
    dialog.SetHeading(item.GetLabel());
    dialog.SetUseDetails(true);
    for (const auto& match : matches)
      AddRow(dialog, URIUtils::GetFileName(match.second), match.second, covers.at(match.second));
    const int refine = dialog.Add(g_localizeStrings.Get(39445));
    const int browse = dialog.Add(g_localizeStrings.Get(39446));
    dialog.Open();
    const int index = dialog.GetSelectedItem();
    if (index < 0) return false;
    if (index == refine)
    {
      auto refined = query;
      if (CGUIKeyboardFactory::ShowAndGetInput(refined, g_localizeStrings.Get(39445), false))
        query = std::move(refined);
      continue;
    }
    std::string clip;
    if (index == browse)
    {
      VECSOURCES drives;
      CServiceBroker::GetMediaManager().GetLocalDrives(drives);
      if (!CGUIDialogFileBrowser::ShowAndGetFile(drives, videos, item.GetLabel(), clip)) continue;
    }
    else
      clip = std::next(matches.begin(), index)->second;
    if (!URIUtils::IsDOSPath(clip) ||
        !CGUIDialogYesNo::ShowAndGetInput(39452, item.GetLabel() + " (" + platform + ")[CR]" + URIUtils::GetFileName(clip)))
      continue;
    bool decodes = false;
    if (!WhileBusy([&](const std::atomic<bool>&) { decodes = CGamePreview::CanDecode(clip); }))
      continue;
    if (decodes && SavePreviewChoice(item.GetPath(), clip)) return true;
    CGUIDialogOK::ShowAndGetInput(item.GetLabel(), decodes ? 39451 : 39450);
  }
}
}

void RepairGamePreviews(const CFileItem& selected, const CFileItemList& view, bool batch)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
  if (!dialog) return;
  std::vector<CFileItemPtr> missing;
  bool covered = false;
  std::atomic<int> percentage{0};
  int scanned = 0;
  if (!WhileBusy([&](const std::atomic<bool>& cancel) {
    const auto choices = ReadPreviewChoices();
    if (!batch)
      covered = ResolvePreview(selected, choices, cancel) != PreviewSource::Missing;
    else
      for (const auto& game : view)
      {
        if (cancel) break;
        if (!game->m_bIsFolder && ResolvePreview(*game, choices, cancel) == PreviewSource::Missing)
          missing.push_back(game);
        percentage = 100 * ++scanned / view.Size();
      }
  }, batch ? &percentage : nullptr)) return;
  if (!batch)
  {
    if (covered) CGUIDialogOK::ShowAndGetInput(selected.GetLabel(), 39448);
    else Repair(*dialog, selected, view);
    return;
  }
  while (!missing.empty())
  {
    dialog->Reset();
    dialog->SetHeading(StringUtils::Format(g_localizeStrings.Get(39447), missing.size()));
    dialog->SetUseDetails(true);
    for (const auto& game : missing)
      AddRow(*dialog, game->GetLabel(), game->GetProperty("game.platform").asString());
    dialog->Open();
    const int i = dialog->GetSelectedItem();
    if (i < 0) return;
    if (Repair(*dialog, *missing[i], view)) missing.erase(missing.begin() + i);
  }
  CGUIDialogOK::ShowAndGetInput(39444, 39449);
}

namespace
{
enum class Asset
{
  Preview,
  Cover
};
struct MissingAsset
{
  CFileItemPtr game;
  Asset kind;
  std::vector<std::string> candidates;
  bool exact{};
};
struct Coverage
{
  unsigned games{}, covers{}, direct{}, grouped{};
  std::vector<MissingAsset> gaps;
};

bool IsPlayable(const std::string& path, Asset kind)
{
  if (path.empty() || !XFILE::CFile::Exists(path))
    return false;
  return kind == Asset::Preview ? CGamePreview::CanDecode(path)
                                : static_cast<bool>(CTexture::LoadFromFile(path, 96, 96, true));
}

void InspectTile(Coverage& result,
                 const CFileItemPtr& game,
                 const Choices& choices,
                 const std::atomic<bool>& cancel)
{
  ++result.games;
  std::set<std::string> seen;
  bool hasCover = false;
  for (const auto* type : {"boxfront", "poster", "thumb", "icon"})
  {
    const auto path = CSpecialProtocol::TranslatePath(game->GetArt(type));
    if (URIUtils::IsDOSPath(path) && seen.insert(path).second && IsPlayable(path, Asset::Cover))
    {
      hasCover = true;
      break;
    }
  }
  if (hasCover)
    ++result.covers;
  else
    result.gaps.push_back({game, Asset::Cover, {}});
  const auto preview = ResolvePreview(*game, choices, cancel);
  if (preview == PreviewSource::Direct)
  {
    ++result.direct;
    return;
  }
  if (preview == PreviewSource::Grouped)
  {
    ++result.grouped;
    return;
  }
  result.gaps.push_back({game, Asset::Preview, {}});
}

// Index only the current platform's pack, one directory at a time. Keep filenames
// with editions and regions intact. A similarity match always needs a person.
using MediaIndex = std::multimap<std::string, std::string>;
void IndexFolder(const std::string& folder,
                 Asset kind,
                 MediaIndex& index,
                 const std::atomic<bool>& cancel)
{
  WIN32_FIND_DATA data{};
  auto handle = FindFirstFileA((folder + "\\*").c_str(), &data);
  if (handle == INVALID_HANDLE_VALUE)
    return;
  do
  {
    std::string stem = data.cFileName;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
        !URIUtils::HasExtension(stem, kind == Asset::Preview ? videos : ".png|.jpg|.jpeg|.tbn"))
      continue;
    auto path = folder + "\\" + stem;
    stem.resize(stem.size() - URIUtils::GetExtension(stem).size());
    index.emplace(StringUtils::ToLower(std::as_const(stem)), std::move(path));
  } while (!cancel && FindNextFileA(handle, &data));
  FindClose(handle);
}

const std::map<std::string, std::string> packNames = {{"DOS", "dos"},
                                                      {"Amiga", "amiga"},
                                                      {"Amstrad", "amstradcpc"},
                                                      {"Arcade", "mame fbl fba"},
                                                      {"Atari 2600", "atari2600"},
                                                      {"Atari ST", "atarist"},
                                                      {"Atari XL", "atarixl atari800"},
                                                      {"ColecoVision", "colecovision"},
                                                      {"Commodore 64", "c64"},
                                                      {"Game Boy", "gb"},
                                                      {"Game Boy Advance", "gba"},
                                                      {"Game Boy Color", "gbc"},
                                                      {"Master System", "mastersystem"},
                                                      {"Mega CD", "segacd"},
                                                      {"MSX", "msx"},
                                                      {"NeoGeo Pocket", "ngpc ngp"},
                                                      {"Nintendo 64", "n64"},
                                                      {"PC Engine", "pcengine tg16"},
                                                      {"PC Engine CD", "pce-cd tg-cd"},
                                                      {"PlayStation", "psx playstation"},
                                                      {"Sega 32X", "sega32x"},
                                                      {"Sega Genesis", "genesis megadrive"},
                                                      {"Spectrum", "zxspectrum"},
                                                      {"Nintendo (NES)", "nes"},
                                                      {"Super Nintendo", "snes"},
                                                      {"X68000", "x68000"},
                                                      {"Xbox", "xbox"}};

void FindBulkMatches(Coverage& result, const CFileItemList& view, const std::atomic<bool>& cancel)
{
  std::map<std::pair<std::string, Asset>, std::vector<MissingAsset*>> groups;
  for (auto& gap : result.gaps)
    groups[{gap.game->GetProperty("game.platform").asString(), gap.kind}].push_back(&gap);
  for (const auto& group : groups)
  {
    if (cancel)
      return;
    auto names = packNames.find(group.first.first);
    if (names == packNames.end())
      continue;
    MediaIndex index;
    const auto kind = group.first.second;
    std::set<std::string> folders;
    const auto aliases = StringUtils::Split(names->second, " ");
    const auto leaf = kind == Asset::Preview ? "videos" : "boxart";
    for (const auto& alias : aliases)
    {
      const auto suffix = StringUtils::Format("\\media\\{}\\", alias);
      for (char drive : {'F', 'E', 'G'})
        folders.insert(
            StringUtils::Format("{}:\\Apps\\Xbmc-Emustation\\emustation{}{}", drive, suffix, leaf));
      // A catalog can point to a relocated media pack. The system directory
      // is the evidence that an identical filename belongs to this console.
      for (const auto& game : view)
      {
        if (game->GetProperty("game.platform").asString() != group.first.first)
          continue;
        for (auto path : {game->GetProperty("game.preview").asString(), game->GetArt("boxfront")})
        {
          if (!URIUtils::IsDOSPath(path))
            continue;
          StringUtils::Replace(path, '/', '\\');
          StringUtils::ToLower(path);
          auto pos = path.rfind(suffix);
          if (pos != std::string::npos)
            folders.insert(path.substr(0, pos + suffix.size()) + leaf);
        }
      }
    }
    std::set<std::string> indexed;
    for (const auto& folder : folders)
    {
      if (cancel)
        return;
      if (indexed.insert(StringUtils::ToLower(folder)).second)
        IndexFolder(folder, kind, index, cancel);
    }
    for (auto* gap : group.second)
    {
      if (cancel)
        return;
      const auto label = StringUtils::ToLower(gap->game->GetLabel());
      if (label.empty())
        continue;
      auto matches = index.equal_range(label);
      for (auto it = matches.first; it != matches.second; ++it)
        if (IsPlayable(it->second, kind))
          gap->candidates.push_back(it->second);
      gap->exact = gap->candidates.size() == 1;
      if (!gap->candidates.empty() || label.size() < 3)
        continue;
      for (auto it = index.lower_bound(label);
           it != index.end() && StringUtils::StartsWith(it->first, label); ++it)
      {
        if (cancel || gap->candidates.size() == 12)
          break;
        if (it->first != label) gap->candidates.push_back(it->second);
      }
    }
  }
}

bool ExportGaps(const Coverage& result, std::string& filename)
{
  const auto folder = CSpecialProtocol::TranslatePath("special://profile/");
  filename = StringUtils::Format("game-media-{}.csv", static_cast<unsigned>(GetTickCount()));
  const auto path = URIUtils::AddFileToFolder(folder, filename);
  if (XFILE::CFile::Exists(path))
    return false;
  FILE* file = fopen((path + ".tmp").c_str(), "wb");
  if (!file)
    return false;
  auto quote = [](std::string value)
  {
    StringUtils::Replace(value, "\"", "\"\"");
    return "\"" + value + "\"";
  };
  bool ok = fputs("Platform,Title,Installation,Missing media,Status\r\n", file) >= 0;
  for (const auto& gap : result.gaps)
  {
    const auto line = quote(gap.game->GetProperty("game.platform").asString()) + "," +
                      quote(gap.game->GetLabel()) + "," + quote(gap.game->GetPath()) + "," +
                      (gap.kind == Asset::Cover ? "thumbnail" : "preview") + "," +
                      (gap.exact                ? "exact match"
                       : gap.candidates.empty() ? "needs media"
                                                : "needs review") +
                      "\r\n";
    ok = ok && fputs(line.c_str(), file) >= 0;
  }
  ok = fclose(file) == 0 && ok;
  if (ok && rename((path + ".tmp").c_str(), path.c_str()) == 0)
    return true;
  remove((path + ".tmp").c_str());
  return false;
}
} // namespace

void AuditGameMedia(const CFileItemList& visibleGames)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
      WINDOW_DIALOG_SELECT);
  if (!dialog)
    return;
  CFileItemList view;
  view.Assign(visibleGames);
  Coverage result;
  std::atomic<int> percent{0}, checked{0};
  if (!WhileBusy(
          [&](const std::atomic<bool>& cancel)
          {
            auto saved = ReadPreviewChoices();
            for (int i = 0; i < view.Size(); ++i)
            {
              if (cancel)
                return;
              if (!view[i]->m_bIsFolder)
                InspectTile(result, view[i], saved, cancel);
              checked = i + 1;
              percent = 90 * (i + 1) / view.Size();
            }
            FindBulkMatches(result, view, cancel);
            percent = 100;
          },
          &percent, 39453, &checked, view.Size()))
    return;
  // Keep the completed audit available over FTP even if the player backs out.
  std::string reportName;
  bool exported = ExportGaps(result, reportName);
  for (;;)
  {
    std::vector<XboxMediaChoice> writes;
    std::vector<size_t> review, absent;
    for (size_t i = 0; i < result.gaps.size(); ++i)
    {
      const auto& gap = result.gaps[i];
      if (gap.exact)
        writes.push_back({gap.game->GetPath(), gap.candidates.front(), gap.kind == Asset::Cover});
      else if (!gap.candidates.empty())
        review.push_back(i);
      else
        absent.push_back(i);
    }
    dialog->Reset();
    dialog->SetHeading(39453);
    dialog->SetUseDetails(true);
    AddRow(*dialog, StringUtils::Format(g_localizeStrings.Get(39457), result.games, result.covers),
           StringUtils::Format(g_localizeStrings.Get(39458), result.direct, result.grouped,
                               result.games - result.direct - result.grouped));
    const int apply =
        writes.empty()
            ? -1
            : dialog->Add(StringUtils::Format(g_localizeStrings.Get(39454), writes.size()));
    const int choose =
        review.empty()
            ? -1
            : dialog->Add(StringUtils::Format(g_localizeStrings.Get(39455), review.size()));
    const int needs =
        absent.empty()
            ? -1
            : dialog->Add(StringUtils::Format(g_localizeStrings.Get(39464), absent.size()));
    const int exportRow =
        dialog->Add(StringUtils::Format(g_localizeStrings.Get(39456), result.gaps.size()));
    dialog->SetSelected(apply >= 0 ? apply : choose >= 0 ? choose : exportRow);
    dialog->Open();
    const int action = dialog->GetSelectedItem();
    if (action < 0)
      return;
    if (action == exportRow)
    {
      if (!exported) exported = ExportGaps(result, reportName);
      if (exported)
        CGUIDialogOK::ShowAndGetInput(39461, reportName);
      else
        CGUIDialogOK::ShowAndGetInput(39453, 39462);
      continue;
    }
    if (action == needs)
    {
      dialog->Reset();
      dialog->SetHeading(39453);
      dialog->SetUseDetails(true);
      for (const auto i : absent)
      {
        const auto& gap = result.gaps[i];
        AddRow(*dialog, gap.game->GetLabel(),
               gap.game->GetProperty("game.platform").asString() + " · " +
                   g_localizeStrings.Get(gap.kind == Asset::Cover ? 39460 : 39459));
      }
      dialog->Open();
      continue;
    }
    if (action == 0)
      continue;
    std::vector<size_t> accepted;
    if (action == apply)
    {
      if (!CGUIDialogYesNo::ShowAndGetInput(
              39453, StringUtils::Format(g_localizeStrings.Get(39454), writes.size())))
        continue;
      for (size_t i = 0; i < result.gaps.size(); ++i)
        if (result.gaps[i].exact)
          accepted.push_back(i);
    }
    else
    {
      dialog->Reset();
      dialog->SetHeading(39453);
      dialog->SetUseDetails(true);
      for (auto i : review)
      {
        const auto& gap = result.gaps[i];
        AddRow(*dialog, gap.game->GetLabel(),
               gap.game->GetProperty("game.platform").asString() + " · " +
                   g_localizeStrings.Get(gap.kind == Asset::Cover ? 39460 : 39459));
      }
      dialog->Open();
      const auto row = dialog->GetSelectedItem();
      if (row < 0)
        continue;
      auto& gap = result.gaps[review[row]];
      dialog->Reset();
      dialog->SetHeading(gap.game->GetLabel());
      dialog->SetUseDetails(true);
      for (const auto& path : gap.candidates)
        AddRow(*dialog, URIUtils::GetFileName(path), path, gap.kind == Asset::Cover ? path : "");
      dialog->Open();
      const int match = dialog->GetSelectedItem();
      if (match < 0)
        continue;
      const auto& path = gap.candidates[match];
      if (!CGUIDialogYesNo::ShowAndGetInput(gap.game->GetLabel(), path))
        continue;
      if (!IsPlayable(path, gap.kind))
      {
        CGUIDialogOK::ShowAndGetInput(39453, 39450);
        continue;
      }
      writes = {{gap.game->GetPath(), path, gap.kind == Asset::Cover}};
      accepted.push_back(review[row]);
    }
    if (!SaveGameMediaChoices(writes))
    {
      CGUIDialogOK::ShowAndGetInput(39453, 39451);
      continue;
    }
    exported = false;
    for (size_t n = accepted.size(); n-- > 0;)
    {
      auto i = accepted[n];
      const auto& gap = result.gaps[i];
      if (gap.kind == Asset::Cover)
      {
        for (const char* type : {"boxfront", "poster", "thumb", "icon"})
          gap.game->SetArt(type, writes[n].path);
        gap.game->SetArt("wall", CTextureUtils::GetWrappedImageURL(writes[n].path, "gamewall"));
        ++result.covers;
      }
      else
        ++result.direct;
      result.gaps.erase(result.gaps.begin() + i);
    }
  }
}
