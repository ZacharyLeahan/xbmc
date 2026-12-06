/*
 *  Copyright (C) 2005-2020 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUIWindowPrograms.h"

#include "Autorun.h"
#include "FileItem.h"
#include "GUIPassword.h"
#include "ServiceBroker.h"
#include "Util.h"
#include "addons/gui/GUIDialogAddonInfo.h"
#include "dialogs/GUIDialogMediaSource.h"
#include "view/GUIViewState.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "input/actions/ActionIDs.h"
#include "media/MediaLockState.h"
#include "settings/MediaSourceSettings.h"
#include "utils/StringUtils.h"
#include <atomic>
#ifdef _XBOX
#include "dialogs/GUIDialogSelect.h"
#include <map>
#include "filesystem/Directory.h"
#include "filesystem/MultiPathDirectory.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "utils/URIUtils.h"
#include "utils/JobManager.h"
#include <windows.h>
#include "utils/log.h"
#include "platform/xbox/XBOXUtil.h"
#include "platform/xbox/filesystem/XboxDirectory.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"
#endif

#define CONTROL_BTNVIEWASICONS 2
#define CONTROL_BTNSORTBY      3
#define CONTROL_BTNSORTASC     4
#define CONTROL_LABELFILES    12

CGUIWindowPrograms::CGUIWindowPrograms(void)
    : CGUIMediaWindow(WINDOW_PROGRAMS, "MyPrograms.xml")
{
  m_thumbLoader.SetObserver(this);
  m_dlgProgress = NULL;
  m_rootDir.AllowNonLocalSources(false); // no nonlocal shares for this window please
}


CGUIWindowPrograms::~CGUIWindowPrograms(void) = default;

struct CGUIWindowPrograms::GameOverview
{
  std::string text;
  std::atomic<bool> ready{false};
};

void CGUIWindowPrograms::FrameMove()
{
  CGUIMediaWindow::FrameMove();
  const int selection = m_viewControl.GetCurrentControl() == 560 ? m_viewControl.GetSelectedItem() : -1;
  const bool show = m_vecItems->GetContent() == "games" && selection >= 0 &&
                    selection < m_vecItems->Size() && !(*m_vecItems)[selection]->m_bIsFolder;
  if (!show)
  {
    if (!m_overviewPath.empty())
    {
      m_overviewPath.clear();
      m_gameOverview.reset();
      SetProperty("XboxGameOverview", {});
    }
    return;
  }
  const auto& path = (*m_vecItems)[selection]->GetPath();
  if (path != m_overviewPath)
  {
    m_overviewPath = path;
    m_selectionChanged = std::chrono::steady_clock::now();
    m_overviewRequested = false;
    m_gameOverview.reset();
    SetProperty("XboxGameOverview", {});
  }
  if (!m_overviewRequested && std::chrono::steady_clock::now() - m_selectionChanged >=
                                  std::chrono::milliseconds(180))
  {
    m_overviewRequested = true;
    m_gameOverview = std::make_shared<GameOverview>();
    // Only the result object is shared with the worker. A newer selection
    // can discard its reference without racing the window or its controls.
    CServiceBroker::GetJobManager()->Submit([path, result = m_gameOverview] {
      result->text = GetXboxGameOverview(path);
      result->ready.store(true, std::memory_order_release);
    });
  }
  if (m_gameOverview && m_gameOverview->ready.load(std::memory_order_acquire))
  {
    SetProperty("XboxGameOverview", m_gameOverview->text.empty() ? g_localizeStrings.Get(19055) :
                                                                  m_gameOverview->text);
    m_gameOverview.reset();
  }
}

bool CGUIWindowPrograms::OnMessage(CGUIMessage& message)
{
  switch ( message.GetMessage() )
  {
  case GUI_MSG_WINDOW_DEINIT:
    {
      m_overviewPath.clear();
      m_gameOverview.reset();
      SetProperty("XboxGameOverview", {});
      if (m_thumbLoader.IsLoading())
        m_thumbLoader.StopThread();
    }
    break;

  case GUI_MSG_WINDOW_INIT:
    {
      m_dlgProgress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(WINDOW_DIALOG_PROGRESS);

      // is this the first time accessing this window?
      if (m_vecItems->GetPath() == "?" && message.GetStringParam().empty())
        message.SetStringParam(CMediaSourceSettings::GetInstance().GetDefaultSource("programs"));

      return CGUIMediaWindow::OnMessage(message);
    }
  break;

  case GUI_MSG_CLICKED:
    {
#ifdef _XBOX
      if (message.GetSenderId() == 634 && m_viewControl.GetCurrentControl() == 500 &&
          URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames"))
      {
        auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
        if (!dialog)
          return true;
        std::map<char, int> firstItem;
        char current = '#';
        for (int i = 0; i < m_vecItems->Size(); ++i)
        {
          const auto& item = (*m_vecItems)[i];
          if (item->m_bIsFolder)
            continue;
          const auto& title = item->GetLabel();
          const char c = title.empty() ? '#' : title.front();
          const char initial = c >= 'a' && c <= 'z' ? c - 'a' + 'A' :
                               c >= 'A' && c <= 'Z' ? c : '#';
          firstItem.emplace(initial, i);
          if (i == m_viewControl.GetSelectedItem())
            current = initial;
        }
        if (firstItem.empty())
          return true;
        dialog->Reset();
        dialog->SetHeading(39331);
        std::vector<int> targets;
        for (const auto& [letter, index] : firstItem)
        {
          dialog->Add(std::string(1, letter));
          targets.push_back(index);
        }
        dialog->SetSelected(std::string(1, current));
        dialog->Open();
        const int selected = dialog->GetSelectedItem();
        if (dialog->IsConfirmed() && selected >= 0 && static_cast<size_t>(selected) < targets.size())
        {
          SET_CONTROL_FOCUS(500, 0);
          m_viewControl.SetSelectedItem(targets[selected]);
        }
        return true;
      }
      if (message.GetSenderId() == 632 && URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames"))
      {
        BrowseXboxGameSaves();
        return true;
      }
      if (message.GetSenderId() == 629 && m_dlgProgress &&
          m_vecItems->GetPath() == "xboxgames://installed/")
      {
        // Discover titles copied since the last visit before reading sidecars.
        XFILE::CXboxGamesDirectory::InvalidateCache();
        if (!Update("xboxgames://installed/"))
          return true;
        const auto scan = ScanXboxGameMetadata(*m_unfilteredItems, *m_dlgProgress);
        if (scan == XboxGameScanResult::Completed)
        {
          XFILE::CXboxGamesDirectory::InvalidateCache();
          Update("xboxgames://installed/");
        }
        else if (scan == XboxGameScanResult::Failed)
        {
          CLog::Log(LOGERROR, "Xbox Games could not update the profile metadata database");
          KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not update the game library.");
        }
        return true;
      }
#endif
      if (m_viewControl.HasControl(message.GetSenderId()))  // list/thumb control
      {
        int iAction = message.GetParam1();
        int iItem = m_viewControl.GetSelectedItem();
        if (iAction == ACTION_PLAYER_PLAY)
        {
          OnPlayMedia(iItem);
          return true;
        }
        else if (iAction == ACTION_SHOW_INFO)
        {
          OnItemInfo(iItem);
          return true;
        }
      }
    }
    break;
  }

  return CGUIMediaWindow::OnMessage(message);
}

void CGUIWindowPrograms::GetContextButtons(int itemNumber, CContextButtons &buttons)
{
  if (itemNumber < 0 || itemNumber >= m_vecItems->Size())
    return;
  CFileItemPtr item = m_vecItems->Get(itemNumber);
  if (item)
  {
#ifdef _XBOX
    if (URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") && !item->m_bIsFolder)
    {
      buttons.Add(CONTEXT_BUTTON_INFO, 14116);
      buttons.Add(CONTEXT_BUTTON_NAVIGATE, 39323);
    }
#endif
    if ( m_vecItems->IsVirtualDirectoryRoot() || m_vecItems->GetPath() == "sources://programs/" )
    {
      CGUIDialogContextMenu::GetContextButtons("programs", item, buttons);
    }
  }
  CGUIMediaWindow::GetContextButtons(itemNumber, buttons);
}

bool CGUIWindowPrograms::OnContextButton(int itemNumber, CONTEXT_BUTTON button)
{
  CFileItemPtr item = (itemNumber >= 0 && itemNumber < m_vecItems->Size()) ? m_vecItems->Get(itemNumber) : CFileItemPtr();

#ifdef _XBOX
  if (button == CONTEXT_BUTTON_NAVIGATE && item && !item->m_bIsFolder &&
      URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames"))
  {
    ShowXboxGameSaves(*item);
    return true;
  }
  if (button == CONTEXT_BUTTON_INFO && item && URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames"))
  {
    OnItemInfo(itemNumber);
    return true;
  }
#endif
  if (CGUIDialogContextMenu::OnContextButton("programs", item, button))
  {
    Update("");
    return true;
  }
  return CGUIMediaWindow::OnContextButton(itemNumber, button);
}

bool CGUIWindowPrograms::OnAddMediaSource()
{
  return CGUIDialogMediaSource::ShowAndAddMediaSource("programs");
}

void CGUIWindowPrograms::OnPrepareFileItems(CFileItemList& items)
{
  CGUIMediaWindow::OnPrepareFileItems(items);
  if (!items.IsPath("sources://programs/") ||
      (!items.IsEmpty() && m_guiState->DisableAddSourceButtons()))
    return;

  auto add = std::make_shared<CFileItem>(g_localizeStrings.Get(1026));
  add->SetPath("add");
  add->m_bIsFolder = true;
  add->SetLabelPreformatted(true);
  add->SetArt("icon", "DefaultAddSource.png");
  add->SetSpecialSort(SortSpecialOnBottom);
  items.Add(add);
}

bool CGUIWindowPrograms::Update(const std::string &strDirectory, bool updateFilterPath /* = true */)
{
  if (m_thumbLoader.IsLoading())
    m_thumbLoader.StopThread();

  if (!CGUIMediaWindow::Update(strDirectory, updateFilterPath))
    return false;

  if (CLog::IsLogLevelLogged(LOGDEBUG) && URIUtils::IsProtocol(strDirectory, "xboxgames"))
  {
    MM_STATISTICS memory{};
    memory.Length = sizeof(memory);
    if (MmQueryStatistics(&memory) == STATUS_SUCCESS)
    {
      const auto pageKiB = PAGE_SIZE / 1024;
      CLog::Log(LOGDEBUG, "Xbox Games view ready: {} entries, {} KiB available",
                m_vecItems->Size(), memory.AvailablePages * pageKiB);
    }
  }

  m_overviewPath.clear();
  m_gameOverview.reset();
  SetProperty("XboxGameOverview", {});
#ifdef _XBOX
  // The native game list supplies its own covers. Let the view load visible
  // artwork instead of caching every installed game's image on entry.
  if (!URIUtils::IsProtocol(strDirectory, "xboxgames"))
#endif
    m_thumbLoader.Load(*m_vecItems);
  return true;
}

bool CGUIWindowPrograms::OnPlayMedia(int iItem, const std::string&)
{
  if ( iItem < 0 || iItem >= m_vecItems->Size() ) return false;
  CFileItemPtr pItem = m_vecItems->Get(iItem);

#ifdef HAS_OPTICAL_DRIVE
  if (pItem->IsDVD())
    return MEDIA_DETECT::CAutorun::PlayDiscAskResume(m_vecItems->Get(iItem)->GetPath());
#endif

  if (pItem->m_bIsFolder) return false;

#ifdef _XBOX
  const auto& path = pItem->GetPath();
  if (URIUtils::IsDOSPath(path) && URIUtils::HasExtension(path, ".xbe"))
  {
    CXBOXUtil::LaunchExecutable(path);
    return false; // A successful launch transfers control to the selected title.
  }
#endif

  return false;
}

std::string CGUIWindowPrograms::GetStartFolder(const std::string &dir)
{
  std::string lower(dir); StringUtils::ToLower(lower);
#ifdef _XBOX
  if (lower == "games")
    return "xboxgames://installed/";
#endif
  if (lower == "plugins" || lower == "addons")
    return "addons://sources/executable/";
  else if (lower == "androidapps")
    return "androidapp://sources/apps/";

  SetupShares();
  VECSOURCES shares;
  m_rootDir.GetSources(shares);
  bool bIsSourceName = false;
  int iIndex = CUtil::GetMatchingSource(dir, shares, bIsSourceName);
  if (iIndex > -1)
  {
    if (iIndex < static_cast<int>(shares.size()) && shares[iIndex].m_iHasLock == LOCK_STATE_LOCKED)
    {
      CFileItem item(shares[iIndex]);
      if (!g_passwordManager.IsItemUnlocked(&item,"programs"))
        return "";
    }
    if (bIsSourceName)
      return shares[iIndex].strPath;
    return dir;
  }
#ifdef _XBOX
  if (lower == "emulators")
  {
    std::vector<std::string> paths;
    for (const auto* path : {"E:\\Emulators\\", "F:\\Emulators\\", "G:\\Emulators\\"})
    {
      if (XFILE::CDirectory::Exists(path))
        paths.emplace_back(path);
    }
    if (paths.size() == 1)
      return paths.front();
    if (!paths.empty())
      return XFILE::CMultiPathDirectory::ConstructMultiPath(paths);
    return "sources://programs/";
  }
#endif
  return CGUIMediaWindow::GetStartFolder(dir);
}

void CGUIWindowPrograms::OnItemInfo(int iItem)
{
  if (iItem < 0 || iItem >= m_vecItems->Size())
    return;

  CFileItemPtr item = m_vecItems->Get(iItem);
#ifdef _XBOX
  if (URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") && !item->m_bIsFolder)
  {
    ShowXboxGameInfo(*item);
    return;
  }
#endif
  if (!m_vecItems->IsPlugin() && (item->IsPlugin() || item->IsScript()))
  {
    CGUIDialogAddonInfo::ShowForItem(item);
  }
}
