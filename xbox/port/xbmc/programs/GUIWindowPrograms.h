/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#include <array>
#include <chrono>
#include <memory>
#include <vector>

#ifdef KODI_XODK_APPLICATION
#include <nlohmann/json_fwd.hpp>
#include "guilib/GUIMessage.h"
#endif

#include "ThumbLoader.h"
#include "dialogs/GUIDialogProgress.h"
#include "windows/GUIMediaWindow.h"

#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
#include "GamePreview.h"
#endif

class CGUIWindowPrograms :
      public CGUIMediaWindow, public IBackgroundLoaderObserver
{
public:
  CGUIWindowPrograms(void);
  ~CGUIWindowPrograms(void) override;
  bool OnMessage(CGUIMessage& message) override;
  bool LaunchLibraryGame(const CFileItemPtr& item, bool fromWall, bool changeVersion = false);
  void FrameMove() override;
#ifdef KODI_XODK_APPLICATION
  static constexpr int WebPlayGame = GUI_MSG_USER + 823;
  bool OnAction(const CAction& action) override;
  nlohmann::json QueryGames(const nlohmann::json& args);
#endif
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  bool StartGameplayBrowser(bool idle = false);
  void StopGameplayBrowser();
  bool BrowsingGameplay() const { return !m_gameplayOrder.empty(); }
  unsigned PreviewFrame(const std::string& path) const { return m_preview.FrameFor(path.empty() ? PreviewPath() : path); }
  bool DrawGamePreview(const std::string& path, const CRect& rect) { return m_preview.Draw(path.empty() ? PreviewPath() : path, rect); }
#endif
  virtual void OnItemInfo(int iItem);
protected:
  void OnItemLoaded(CFileItem* pItem) override {};
  bool Update(const std::string& strDirectory, bool updateFilterPath = true) override;
  bool OnPlayMedia(int iItem, const std::string& = "") override;
  void GetContextButtons(int itemNumber, CContextButtons &buttons) override;
  bool OnContextButton(int itemNumber, CONTEXT_BUTTON button) override;
  bool OnAddMediaSource() override;
  void OnPrepareFileItems(CFileItemList& items) override;
  std::string GetStartFolder(const std::string &dir) override;

  CGUIDialogProgress* m_dlgProgress;

  CProgramThumbLoader m_thumbLoader;

private:
#ifdef KODI_XODK_APPLICATION
  unsigned int m_listTriggerStart{}, m_listTriggerStep{};
  int m_listTriggerDirection{};
#endif
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  const std::string& PreviewPath() const;

  void StepGameplayBrowser(int direction);
  std::vector<CFileItemPtr> m_gameplayOrder;
  int m_gameplayPosition{};
  CGamePreview m_preview;
#endif
  using GameFilters = std::array<std::vector<std::string>, 11>;
  unsigned int m_libraryRevision{};
  std::unique_ptr<CFileItemList> m_confirmedMatches;
  GameFilters m_gameFilters{};
  GameFilters m_snesFilters{};
  std::vector<std::string> m_pickerCovers;
  void ReleasePickerCovers();
  void DoRender() override;
  void HoldVisibleWallCovers();
  void EditGameFilters();
  void FormatItemLabels(CFileItemList& items, const LABEL_MASKS& masks) override;
  bool GetFilteredItems(const std::string& filter, CFileItemList& items) override;
  struct GameOverview;
  std::shared_ptr<GameOverview> m_gameOverview;
  std::string m_overviewPath;
  std::chrono::steady_clock::time_point m_selectionChanged;
  bool m_overviewRequested{};
  std::vector<std::string> m_filterCoverPaths;
  size_t m_preparedFilterCovers{0};
  void FinishFilterCovers(bool showResults);
  bool m_focusAfterFilter{};
  std::string m_restoreSelection;

};
