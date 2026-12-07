// SPDX-License-Identifier: GPL-2.0-or-later
#include "GamePreviewRepair.h"
#include "GamePreview.h"
#include "FileItem.h"
#include "ServiceBroker.h"
#include "dialogs/GUIDialogBusy.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#include "storage/MediaManager.h"
#include "threads/Event.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"

#include <algorithm>
#include <atomic>
#include <future>
#include <set>
#include <utility>

namespace
{
constexpr char videos[] = ".mp4|.xmv|.wmv|.avi|.mpg";
using Choices = std::map<std::string, std::string>;

template<typename Function>
bool WhileBusy(Function work, const std::atomic<int>* percentage = nullptr)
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
    progress->SetHeading(39444);
    progress->SetCanCancel(true);
    progress->SetPercentage(0);
    progress->Open();
    while (!done.Wait(std::chrono::milliseconds(16)) && !progress->IsCanceled())
    {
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

bool Covered(const CFileItem& item, const Choices& choices, const std::atomic<bool>& cancel)
{
  auto paths = CGamePreview::CandidatePaths(item);
  std::vector<std::string> games{item.GetPath()};
  const auto& others = item.GetProperty("game.other");
  for (unsigned i = 0; i < others.size(); ++i)
    games.push_back(others[i]["path"].asString());
  for (const auto& game : games)
  {
    const auto saved = choices.find(StringUtils::ToLower(game));
    if (saved != choices.end()) paths.insert(paths.begin(), saved->second);
  }
  for (const auto& path : paths)
    if (cancel || (XFILE::CFile::Exists(path) && CGamePreview::CanDecode(path))) return true;
  if (URIUtils::HasExtension(item.GetPath(), ".xbe") && !cancel)
  {
    auto path = FindEmustationXboxPreview(item.GetPath());
    return !path.empty() && CGamePreview::CanDecode(path);
  }
  return false;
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
          URIUtils::RemoveExtension(stem);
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
      covered = Covered(selected, choices, cancel);
    else
      for (const auto& game : view)
      {
        if (cancel) break;
        if (!game->m_bIsFolder && !Covered(*game, choices, cancel)) missing.push_back(game);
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
