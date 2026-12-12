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
#include "guilib/GUIBaseContainer.h"
#include "guilib/guiinfo/GUIInfoLabels.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/LocalizeStrings.h"
#include "input/actions/ActionIDs.h"
#include "media/MediaLockState.h"
#include "settings/MediaSourceSettings.h"
#include "utils/StringUtils.h"
#include <atomic>
#ifdef _XBOX
#include "GUILargeTextureManager.h"
#include "dialogs/GUIDialogSelect.h"
#include "guilib/GUIKeyboardFactory.h"
#include <set>
#include <map>
#include "filesystem/Directory.h"
#include "filesystem/MultiPathDirectory.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "utils/URIUtils.h"
#include "utils/JobManager.h"
#include "utils/MemUtils.h"
#include <windows.h>
#include "utils/log.h"
#include "platform/xbox/XBOXUtil.h"
#include "platform/xbox/filesystem/SnesLibrary.h"
#include "filesystem/File.h"
#include "utils/XBMCTinyXML.h"
#ifdef KODI_XODK_APPLICATION
#include "NativePorts.h"
#include "input/keyboard/KeyIDs.h"
#include "dialogs/GUIDialogYesNo.h"
#include <nlohmann/json.hpp>
#include "peripherals/Peripherals.h"
#include "programs/GameTriggerScroll.h"
#ifdef KODI_XBOX_FFMPEG
#include "application/ApplicationComponents.h"
#include "application/ApplicationPowerHandling.h"
#include "programs/GamePreviewRepair.h"
#include <random>
#endif
#include "input/actions/Action.h"
#include "utils/TimeUtils.h"
#include <xodk/title/title.hpp>
#endif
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
#ifdef KODI_XODK_APPLICATION
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  if (memory.totalPhys > 64 * 1024 * 1024) SetLoadType(LOAD_ON_GUI_INIT);
#endif
  m_thumbLoader.SetObserver(this);
  m_dlgProgress = NULL;
  m_rootDir.AllowNonLocalSources(false); // no nonlocal shares for this window please
}


CGUIWindowPrograms::~CGUIWindowPrograms(void) = default;

#ifdef KODI_XODK_APPLICATION
bool CGUIWindowPrograms::OnAction(const CAction& action)
{
#ifdef KODI_XBOX_FFMPEG
  if (!m_gameplayOrder.empty())
  {
    const auto selected = m_gameplayOrder[m_gameplayPosition];
    switch (action.GetID())
    {
      case ACTION_MOVE_LEFT:
      case ACTION_MOVE_RIGHT:
        StepGameplayBrowser(action.GetID() == ACTION_MOVE_LEFT ? -1 : 1);
        break;
      case ACTION_SELECT_ITEM:
        StopGameplayBrowser();
        m_viewControl.SetSelectedItem(selected->GetPath());
        LaunchLibraryGame(selected, true);
        break;
      case ACTION_QUEUE_ITEM:
      case ACTION_SHOW_FULLSCREEN:
      case ACTION_SHOW_INFO:
        StopGameplayBrowser();
        m_viewControl.SetSelectedItem(selected->GetPath());
        break;
      case ACTION_NAV_BACK:
      case ACTION_PARENT_DIR:
      case ACTION_PREVIOUS_MENU:
        StopGameplayBrowser();
        break;
    }
    return true;
  }
#endif
  if (action.GetButtonCode() == KEY_BUTTON_X && GetFocusedControlID() == m_viewControl.GetCurrentControl())
  {
    const int i = m_viewControl.GetSelectedItem();
    if (i >= 0 && i < m_vecItems->Size() && m_vecItems->Get(i)->HasProperty("native.secondary"))
    {
      LaunchLibraryGame(m_vecItems->Get(i), true, true);
      return true;
    }
  }
  const auto& pad = CServiceBroker::GetPeripherals();
  if (GetFocusedControlID() == 50 && m_vecItems->GetContent() == "games" &&
      pad.IsTriggerDown() && (action.GetID() == ACTION_SCROLL_UP || action.GetID() == ACTION_SCROLL_DOWN))
  {
    const int direction = action.GetID() == ACTION_SCROLL_UP ? -1 : 1;
    const auto now = CTimeUtils::GetFrameTime();
    const auto start = pad.GetTriggerStart();
    const unsigned held = now - start;
    const bool first = start != m_listTriggerStart || direction != m_listTriggerDirection;
    const int step = KODI::GAME::GameTriggerRows(action.GetAmount(), held, now - m_listTriggerStep, first);
    if (step > 0)
    {
      m_listTriggerStart = start;
      m_listTriggerStep = now;
      m_listTriggerDirection = direction;
      if (!m_vecItems->IsEmpty())
        m_viewControl.SetSelectedItem(std::clamp(m_viewControl.GetSelectedItem() + direction * step,
                                                 0, m_vecItems->Size() - 1));
    }
    return true;
  }
  return CGUIMediaWindow::OnAction(action);
}
#endif

#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
const std::string& CGUIWindowPrograms::PreviewPath() const
{
  return m_gameplayOrder.empty() ? m_overviewPath :
         m_gameplayOrder[m_gameplayPosition]->GetPath();
}

bool CGUIWindowPrograms::StartGameplayBrowser(bool idle)
{
  m_gameplayOrder.clear();
  if (!IsGameCollection(m_vecItems->GetPath()))
    return false;
  for (int i = 0; i < m_vecItems->Size(); ++i)
    if (!m_vecItems->Get(i)->m_bIsFolder)
      m_gameplayOrder.push_back(m_vecItems->Get(i));
  if (m_gameplayOrder.empty())
  {
    if (!idle)
      KODI::MESSAGING::HELPERS::ShowOKDialogText(39467, 39469);
    return false;
  }
  std::mt19937 random(CTimeUtils::GetFrameTime());
  std::shuffle(m_gameplayOrder.begin(), m_gameplayOrder.end(), random);
  m_gameplayPosition = 0;
  m_preview.Clear();
  m_viewControl.SetFocused();
  SetProperty("BrowseGameplay", true);
  return true;
}

void CGUIWindowPrograms::StopGameplayBrowser()
{
  m_gameplayOrder.clear();
  SetProperty("BrowseGameplay", {});
  SetProperty("BrowseGameplayTitle", {});
  m_preview.Clear();
}

void CGUIWindowPrograms::StepGameplayBrowser(int direction)
{
  const int count = static_cast<int>(m_gameplayOrder.size());
  m_gameplayPosition = (m_gameplayPosition + direction + count) % count;
  m_preview.Clear();
}
#endif

struct CGUIWindowPrograms::GameOverview
{
  std::string path;
  std::string text;
  std::atomic<bool> ready{false};
};

void CGUIWindowPrograms::FrameMove()
{
  CGUIMediaWindow::FrameMove();
  if (!m_restoreSelection.empty() && m_viewControl.GetCurrentControl() > 0)
  {
    m_viewControl.SetSelectedItem(m_restoreSelection);
    m_restoreSelection.clear();
  }
  if (m_preparedFilterCovers < m_filterCoverPaths.size())
  {
    CTextureArray image;
    const auto& path = m_filterCoverPaths[m_preparedFilterCovers++];
    CServiceBroker::GetGUI()->GetLargeTextureManager().GetImage(path, image, true, false);
  }
  if (m_focusAfterFilter)
  {
    const auto& manager = CServiceBroker::GetGUI()->GetWindowManager();
    if (manager.GetActiveWindow() == WINDOW_PROGRAMS && !manager.HasModalDialog(false))
    {
      m_viewControl.SetFocused();
      m_focusAfterFilter = GetFocusedControlID() != m_viewControl.GetCurrentControl();
    }
  }
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  const auto& wm = CServiceBroker::GetGUI()->GetWindowManager();
  if (!m_gameplayOrder.empty())
  {
    const auto& item = m_gameplayOrder[m_gameplayPosition];
    m_preview.Focus(item.get(), true);
    if (m_preview.Finished())
    {
      if (m_preview.Played())
        StepGameplayBrowser(1);
      else
      {
        m_gameplayOrder.erase(m_gameplayOrder.begin() + m_gameplayPosition);
        if (m_gameplayOrder.empty())
        {
          StopGameplayBrowser();
          const auto power = CServiceBroker::GetAppComponents().GetComponent<CApplicationPowerHandling>();
          if (power->IsInScreenSaver())
          {
            power->WakeUpScreenSaverAndDPMS();
            return;
          }
          KODI::MESSAGING::HELPERS::ShowOKDialogText(39467, 39469);
        }
        else
        {
          m_gameplayPosition %= static_cast<int>(m_gameplayOrder.size());
          m_preview.Clear();
        }
      }
    }
    else if (GetProperty("BrowseGameplayTitle").asString() != item->GetLabel())
      SetProperty("BrowseGameplayTitle", item->GetLabel());
    return;
  }
  const int focused = m_viewControl.GetSelectedItem();
  const int control = m_viewControl.GetCurrentControl();
  const bool previewFocused = (control == 500 || control == 50 || control == 55 || control == 560) && GetFocusedControlID() == control &&
                      !CServiceBroker::GetPeripherals().IsTriggerDown() &&
                      IsGameCollection(m_vecItems->GetPath()) && wm.GetActiveWindow() == WINDOW_PROGRAMS &&
                      !wm.HasModalDialog(false) && focused >= 0 && focused < m_vecItems->Size();
  m_preview.Focus(previewFocused ? (*m_vecItems)[focused].get() : nullptr);
#endif
  const int view = m_viewControl.GetCurrentControl();
  const int selection = (view == 50 || view == 55 || view == 560) ? m_viewControl.GetSelectedItem() : -1;
  const bool show = m_vecItems->GetContent() == "games" && selection >= 0 &&
                    selection < m_vecItems->Size() && !(*m_vecItems)[selection]->m_bIsFolder;
  if (!show)
  {
    if (!m_overviewPath.empty())
    {
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
      m_preview.Clear();
#endif
      m_overviewPath.clear();
      m_gameOverview.reset();
      SetProperty("XboxGameOverview", {});
    }
    return;
  }
  const auto& path = (*m_vecItems)[selection]->GetPath();
  if (path != m_overviewPath)
  {
    CLog::Log(LOGNOTICE, "Games detail: {} in {} (view {}, focus {})", path, m_vecItems->GetPath(), view, GetFocusedControlID());
    m_overviewPath = path;
    m_selectionChanged = std::chrono::steady_clock::now();
    m_overviewRequested = false;
    SetProperty("XboxGameOverview", {});
  }
#ifdef KODI_XODK_APPLICATION
  if (CServiceBroker::GetPeripherals().IsTriggerDown())
  {
    m_selectionChanged = std::chrono::steady_clock::now();
    return;
  }
#endif
  if (!m_overviewRequested && !m_gameOverview && std::chrono::steady_clock::now() - m_selectionChanged >=
                                  std::chrono::milliseconds(180))
  {
    m_overviewRequested = true;
    m_gameOverview = std::make_shared<GameOverview>();
    m_gameOverview->path = path;
    // Keep only one disk lookup in flight while the selection changes.
    const auto synopsis = (*m_vecItems)[selection]->GetProperty("snes.synopsis").asString();
    const auto platform = (*m_vecItems)[selection]->GetProperty("game.platform").asString();
    const auto title = (*m_vecItems)[selection]->GetLabel();
    CServiceBroker::GetJobManager()->Submit([path, synopsis, platform, title, result = m_gameOverview] {
      if (!synopsis.empty()) result->text = ReadSnesOverview(synopsis);
      if (result->text.empty() && URIUtils::HasExtension(path, ".xbe"))
        result->text = GetXboxGameOverview(path);
      if (result->text.empty() && !platform.empty())
        result->text = GetRomOverview(platform, title);
      result->ready.store(true, std::memory_order_release);
    });
  }
  if (m_gameOverview && m_gameOverview->ready.load(std::memory_order_acquire))
  {
    if (m_gameOverview->path == path)
      SetProperty("XboxGameOverview", m_gameOverview->text.empty() ? g_localizeStrings.Get(19055) :
                                                                    m_gameOverview->text);
    m_gameOverview.reset();
  }
}

namespace
{
enum FilterField { TITLE, GENRE, PUBLISHER, DEVELOPER, YEAR, PLATFORM, METHOD, FROM_YEAR, TO_YEAR, FEATURE, AVAILABILITY, FIELD_COUNT };
constexpr int fieldLabels[] = {369, 515, 39333, 39334, 345, 0, 0, 39335, 39336, 39322, 0};
constexpr const char* fieldProperties[] = {"", "game.genre", "game.publisher", "game.developer",
                                           "game.year", "game.platform", "game.method", "game.year", "game.year", "game.features", "native.availability"};
// An empty string represents any value. This internal key represents missing metadata.
const std::string missing = "\x01";

bool IsYearRange(int field)
{
  return field == FROM_YEAR || field == TO_YEAR;
}

std::string GameFilterLabel(int field)
{
  if (field == PLATFORM) return "Original console";
  if (field == AVAILABILITY) return "Availability";
  if (field == METHOD) return "Version type";
  return g_localizeStrings.Get(fieldLabels[field]);
}

std::vector<std::string> Values(const CFileItem& item, int field)
{
  if (field == AVAILABILITY)
  {
    auto value = item.GetProperty("native.availability").asString();
    if (value.empty()) return {"Installed"};
    if (value == "Update available" || (item.HasProperty("native.rom") && value != "Installed"))
      return {"Installed", value};
    return {value};
  }
  if (field == TITLE)
    return {item.GetLabel()};
  auto raw = item.GetProperty(fieldProperties[field]).asString();
  if (field == GENRE || field == FEATURE)
    StringUtils::Replace(raw, " / ", ",");
  auto values = StringUtils::Split(raw, (field == GENRE || field == FEATURE) ? "," : " / ");
  for (auto& value : values)
    StringUtils::Trim(value);
  values.erase(std::remove(values.begin(), values.end(), std::string{}), values.end());
  if (values.empty())
    values.push_back(missing);
  return values;
}

using Selections = std::vector<std::string>;
using Filters = std::array<Selections, FIELD_COUNT>;

bool Accepts(const Selections& values, int field, const std::string& choice)
{
  for (const auto& value : values)
  {
    if (field == TITLE)
    {
      if (StringUtils::ToLower(value).find(StringUtils::ToLower(choice)) != std::string::npos)
        return true;
    }
    else if (IsYearRange(field) && choice != missing)
    {
      if (value != missing && (field == FROM_YEAR ? value >= choice : value <= choice))
        return true;
    }
    else if (StringUtils::EqualsNoCase(value, choice))
      return true;
  }
  return false;
}

bool Matches(const CFileItem& item, const Filters& filters, int skip = -1)
{
  if (skip != AVAILABILITY && filters[AVAILABILITY].empty() && item.GetProperty("native.catalogonly").asBoolean())
    return false;
  for (int field = TITLE; field < FIELD_COUNT; ++field)
  {
    if (field == skip || filters[field].empty())
      continue;
    const auto values = Values(item, field);
    if (std::none_of(filters[field].begin(), filters[field].end(),
                     [&](const auto& choice) { return Accepts(values, field, choice); }))
      return false;
  }
  return true;
}
std::string DisplayValue(const std::string& value)
{
  if (value.empty())
    return g_localizeStrings.Get(593);
  return value == missing ? g_localizeStrings.Get(1446) : value;
}
std::string Describe(const Selections& choices)
{
  Selections labels;
  for (const auto& choice : choices)
    labels.push_back(DisplayValue(choice));
  return labels.empty() ? DisplayValue("") : StringUtils::Join(labels, " / ");
}

// Each list holds installation indices, with at most one occurrence per game.
// Only games passing all the other fields enter this table.
void EditField(CGUIDialogSelect& dialog, int field, Filters& draft, const CFileItemList& games)
{
  std::map<std::string, std::vector<size_t>, sortstringbyname> members;
  auto selected = draft[field];
  std::vector<Selections> rows;
  size_t rowCount = 0, defaultCount = 0;
  for (const auto& item : games)
  {
    if (item->m_bIsFolder || !Matches(*item, draft, field))
      continue;
    auto values = Values(*item, field);
    if (field != TITLE)
      for (const auto& value : values)
      {
        auto& ids = members[value];
        if (ids.empty() || ids.back() != rowCount)
          ids.push_back(rowCount);
      }
    if (field == TITLE || IsYearRange(field))
      rows.push_back(std::move(values));
    if (field != AVAILABILITY || !item->GetProperty("native.catalogonly").asBoolean()) ++defaultCount;
    ++rowCount;
  }
  auto indexChoice = [&](const std::string& choice) {
    auto& ids = members[choice];
    ids.clear();
    for (size_t i = 0; i < rows.size(); ++i)
      if (Accepts(rows[i], field, choice))
        ids.push_back(i);
  };
  for (const auto& choice : selected)
    members.try_emplace(choice);
  if (IsYearRange(field) || field == TITLE)
    for (const auto& entry : members)
      indexChoice(entry.first);

  int focus = 0;
  for (;;)
  {
    std::vector<unsigned> hits(rowCount);
    for (const auto& choice : selected)
      for (const auto id : members.at(choice))
        ++hits[id];
    const auto total = std::count_if(hits.begin(), hits.end(), [](unsigned n) { return n > 0; });
    dialog.Reset();
    dialog.SetHeading(GameFilterLabel(field));
    dialog.Add(StringUtils::Format("{} ({})", g_localizeStrings.Get(186),
                                   selected.empty() ? defaultCount : total));
    dialog.Add(StringUtils::Format("{} ({})", DisplayValue(""), defaultCount));
    if (field == TITLE)
      dialog.Add(g_localizeStrings.Get(137));
    const int firstChoice = field == TITLE ? 3 : 2;
    Selections options;
    for (const auto& entry : members)
    {
      const auto& value = entry.first;
      const auto& ids = entry.second;
      const bool checked = std::any_of(selected.begin(), selected.end(), [&](const auto& v) {
        return StringUtils::EqualsNoCase(v, value);
      });
      if (ids.empty() && !checked)
        continue;
      size_t next = ids.size();
      if (checked)
        next = selected.size() == 1 ? defaultCount :
               total - std::count_if(ids.begin(), ids.end(), [&](size_t id) { return hits[id] == 1; });
      else if (!IsYearRange(field))
        next = total + std::count_if(ids.begin(), ids.end(), [&](size_t id) { return !hits[id]; });
      options.push_back(value);
      dialog.Add(StringUtils::Format("{}{} ({})", checked ? "[x] " : "", DisplayValue(value), next));
    }
    dialog.SetSelected(focus);
    dialog.Open();
    if (!dialog.IsConfirmed())
      return;
    focus = dialog.GetSelectedItem();
    if (focus == 0)
    {
      draft[field] = std::move(selected);
      return;
    }
    if (focus == 1)
    {
      selected.clear();
      continue;
    }
    if (field == TITLE && focus == 2)
    {
      std::string term;
      if (CGUIKeyboardFactory::ShowAndGetInput(term, g_localizeStrings.Get(369), false) &&
          !StringUtils::Trim(term).empty())
      {
        indexChoice(term);
        if (members.at(term).empty())
          KODI::MESSAGING::HELPERS::ShowOKDialogText(369, StringUtils::Format("{} (0)", term));
        else
          focus = firstChoice + std::count_if(members.begin(), members.find(term),
                                              [](const auto& entry) { return !entry.second.empty(); });
      }
      continue;
    }
    if (focus < firstChoice || static_cast<size_t>(focus - firstChoice) >= options.size())
      return;
    const auto& value = options[focus - firstChoice];
    auto it = std::find_if(selected.begin(), selected.end(), [&](const auto& v) {
      return StringUtils::EqualsNoCase(v, value);
    });
    if (it != selected.end())
      selected.erase(it);
    else if (IsYearRange(field))
      selected = {value};
    else
      selected.push_back(value);
  }
}
}

#ifdef KODI_XODK_APPLICATION
nlohmann::json CGUIWindowPrograms::QueryGames(const nlohmann::json& args)
{
  using Json = nlohmann::json;
  constexpr const char* allGames = "consoles://platforms/all/";
  static const std::array<std::string, FIELD_COUNT> keys = {"title", "genre", "publisher",
      "developer", "year", "platform", "version_type", "from_year", "to_year", "feature", "availability"};
  auto fieldIndex = [&](const std::string& name) -> int {
    const auto it = std::find(keys.begin(), keys.end(), name);
    if (it == keys.end()) throw -32602;
    return static_cast<int>(it - keys.begin());
  };
  const auto action = args.at("action").get<std::string>();
  const auto sort = args.value("sort", std::string{});
  if (args.contains("sort") && (action != "search" || (sort != "last_played" && sort != "play_count")))
    throw -32602;
  if (action == "filters")
    return {{"fields", keys}, {"unknown_value", nullptr}};
  Filters filters{};
  auto criteria = args.value("filters", Json::object());
  if (!criteria.is_object()) throw -32602;
  for (const auto& [key, choices] : criteria.items())
  {
    int field = fieldIndex(key);
    if (!choices.is_array() || choices.size() > 32 || (IsYearRange(field) && choices.size() > 1))
      throw -32602;
    for (const auto& choice : choices)
    {
      const auto value = choice.is_null() ? missing : choice.get<std::string>();
      if (value.empty()) throw -32602;
      filters[field].push_back(value);
    }
  }
  const int offset = args.value("offset", 0), limit = args.value("limit", 20);
  if (offset < 0 || limit < 1 || limit > 50) throw -32602;
  auto& manager = CServiceBroker::GetGUI()->GetWindowManager();
  auto onWall = [&] {
    return manager.GetActiveWindow() == WINDOW_PROGRAMS && m_vecItems->IsPath(allGames);
  };
  if (action == "focus")
  {
    const auto id = args.at("game_id").get<std::string>();
    if (!onWall()) throw std::runtime_error("Show results on the Games wall before focusing a game");
    for (int i = 0; i < m_vecItems->Size(); ++i)
    {
      const auto& item = (*m_vecItems)[i];
      if (!item->m_bIsFolder && item->GetPath() == id)
      {
        m_viewControl.SetFocused();
        m_viewControl.SetSelectedItem(i);
        return {{"game_id", id}, {"title", item->GetLabel()}};
      }
    }
    throw std::runtime_error("Game ID is not on the current wall");
  }
  if (action == "show_results")
  {
    if (manager.HasModalDialog(false)) throw std::runtime_error("Close the current dialog first");
    if (manager.GetActiveWindow() != WINDOW_PROGRAMS)
      manager.ActivateWindow(WINDOW_PROGRAMS, allGames);
    if (!onWall() && !Update(allGames)) throw std::runtime_error("Cannot open All games");
    m_gameFilters = filters;
    m_confirmedMatches.reset();
    OnFilterItems("");
    m_focusAfterFilter = true;
  }
  CFileItemList loaded;
  const CFileItemList* library;
  if (onWall())
    library = action == "show_results" ? m_vecItems : m_unfilteredItems;
  else
  {
    if (!XFILE::CConsoleDirectory().GetDirectory(CURL(allGames), loaded))
      throw std::runtime_error("Cannot read All games");
    library = &loaded;
  }
  if (action == "search_index")
  {
    // The phone filters this snapshot while typing. Only the final selection updates the TV.
    Json titles = Json::array();
    std::array<std::set<std::string, sortstringbyname>, FIELD_COUNT> choices;
    for (const auto& item : *library)
    {
      if (item->m_bIsFolder || !Matches(*item, filters)) continue;
      titles.push_back(item->GetLabel());
      for (const auto field : {PLATFORM, YEAR, PUBLISHER, DEVELOPER, GENRE})
        for (const auto& value : Values(*item, field))
          if (value != missing) choices[field].insert(value);
    }
    Json result = {{"title", std::move(titles)}};
    for (const auto field : {PLATFORM, YEAR, PUBLISHER, DEVELOPER, GENRE})
      result[keys[field]] = choices[field];
    return result;
  }
  if (action == "filter_values")
  {
    const int field = fieldIndex(args.at("field").get<std::string>());
    std::set<std::string, sortstringbyname> choices;
    std::vector<Selections> rows;
    for (const auto& item : *library)
      if (!item->m_bIsFolder && Matches(*item, filters, field))
      {
        rows.push_back(Values(*item, field));
        choices.insert(rows.back().begin(), rows.back().end());
      }
    choices.insert(filters[field].begin(), filters[field].end());
    Json values = Json::array();
    int index = 0;
    for (const auto& value : choices)
    {
      if (index++ < offset) continue;
      auto next = filters[field];
      auto it = std::find_if(next.begin(), next.end(), [&](const auto& s) { return StringUtils::EqualsNoCase(s, value); });
      bool selected = it != next.end();
      if (selected) next.erase(it);
      else if (IsYearRange(field)) next = {value};
      else next.push_back(value);
      const auto count = std::count_if(rows.begin(), rows.end(), [&](const auto& row) {
        return next.empty() || std::any_of(next.begin(), next.end(), [&](const auto& choice) {
          return Accepts(row, field, choice);
        });
      });
      values.push_back({{"value", value == missing ? Json(nullptr) : Json(value)}, {"selected", selected}, {"predicted_count", count}});
      if (values.size() == static_cast<size_t>(limit)) break;
    }
    return {{"values", values}, {"total_values", choices.size()}};
  }
  Json results = Json::array();
  int total = 0;
  const bool details = action == "details";
  const auto id = details ? args.at("game_id").get<std::string>() : std::string{};
  if (!details && action != "search" && action != "show_results") throw -32602;
  const auto history = ReadXboxPlayHistory();
  auto playsFor = [&](const CFileItem& item) {
    XboxPlayHistory result;
    auto add = [&](const std::string& path) {
      const auto it = history.find(StringUtils::ToLower(path));
      if (it != history.end())
      {
        result.playCount += it->second.playCount;
        result.lastPlayed = std::max(result.lastPlayed, it->second.lastPlayed);
      }
    };
    add(item.GetPath());
    const auto& variants = item.GetProperty("game.other");
    if (variants.isArray())
    {
      std::set<std::string> seen{StringUtils::ToLower(item.GetPath())};
      for (unsigned i = 0; i < variants.size(); ++i)
      {
        const auto path = variants[i]["path"].asString();
        if (seen.insert(StringUtils::ToLower(path)).second) add(path);
      }
    }
    return result;
  };
  auto row = [](const CFileItem& item, const XboxPlayHistory& plays) -> Json {
    return {{"game_id", item.GetPath()}, {"title", item.GetLabel()}, {"play_count", plays.playCount},
            {"last_played", plays.lastPlayed.empty() ? Json(nullptr) : Json(plays.lastPlayed)}};
  };
  struct RankedGame { const CFileItem* item; XboxPlayHistory plays; };
  std::vector<RankedGame> ranked;
  for (const auto& item : *library)
  {
    if (item->m_bIsFolder) continue;
    if (details)
    {
      if (item->GetPath() != id) continue;
      Json attributes = Json::object();
      for (int i = GENRE; i < FIELD_COUNT; ++i)
      {
        if (IsYearRange(i)) continue;
        auto values = Values(*item, i);
        if (values.size() != 1 || values.front() != missing) attributes[keys[i]] = values;
      }
      Json versions = Json::array({item->GetPath()});
      const auto& variants = item->GetProperty("game.other");
      for (unsigned i = 0; variants.isArray() && i < variants.size(); ++i)
        versions.push_back(variants[i]["path"].asString());
      auto result = row(*item, playsFor(*item));
      result["attributes"] = std::move(attributes);
      result["version_paths"] = std::move(versions);
      return result;
    }
    if (action != "show_results" && !Matches(*item, filters)) continue;
    if (!sort.empty())
      ranked.push_back({item.get(), playsFor(*item)});
    else if (total >= offset && results.size() < static_cast<size_t>(limit))
    {
      auto result = row(*item, playsFor(*item));
      if (action == "show_results") result["icon"] = item->GetArt("icon");
      results.push_back(std::move(result));
    }
    ++total;
  }
  if (!ranked.empty())
  {
    std::sort(ranked.begin(), ranked.end(), [&](const RankedGame& a, const RankedGame& b) {
      if (sort == "play_count" && a.plays.playCount != b.plays.playCount)
        return a.plays.playCount > b.plays.playCount;
      if (a.plays.lastPlayed != b.plays.lastPlayed)
        return a.plays.lastPlayed > b.plays.lastPlayed;
      return a.item->GetPath() < b.item->GetPath();
    });
    for (size_t i = offset; i < ranked.size() && results.size() < static_cast<size_t>(limit); ++i)
      results.push_back(row(*ranked[i].item, ranked[i].plays));
  }
  if (details) throw std::runtime_error("Game ID not found");
  return {{"total", total}, {"offset", offset}, {"games", results}};
}
#endif

void CGUIWindowPrograms::FormatItemLabels(CFileItemList& items, const LABEL_MASKS& masks)
{
  // These labels already include their display formatting. Keeping the sort state
  // lets a reopened, ordered collection reuse its order for the same sort request.
  if (IsGameCollection(items.GetPath()) &&
      std::all_of(items.begin(), items.end(),
                  [](const auto& item) { return item->IsLabelPreformatted(); }))
    return;
  CGUIMediaWindow::FormatItemLabels(items, masks);
}

bool CGUIWindowPrograms::GetFilteredItems(const std::string& filter, CFileItemList& items)
{
  const auto& filters = items.IsPath("consoles://library/snes/") ? m_snesFilters : m_gameFilters;
  const bool baseFiltered = CGUIMediaWindow::GetFilteredItems(filter, items);
  if (items.IsPath("consoles://platforms/get/"))
  {
    CFileItemList available;
    for (const auto& item : items)
      if (item->GetProperty("native.availability").asString() == "Available to install")
        available.Add(item);
    items.ClearItems();
    items.Append(available);
    return true;
  }
  const bool custom = !items.IsPath(GameSystemsPath) &&
      (items.IsPath("xboxgames://installed/") || URIUtils::IsProtocol(items.GetPath(), "consoles")) &&
      (std::any_of(filters.begin(), filters.end(), [](const auto& field) { return !field.empty(); }) ||
       std::any_of(items.begin(), items.end(), [](const auto& item) { return item->GetProperty("native.catalogonly").asBoolean(); }));
  if (custom && m_confirmedMatches && !baseFiltered && filter.empty())
  {
    CFileItemList result;
    for (const auto& item : items)
      if (item->IsParentFolder()) result.Add(item);
    result.Append(*m_confirmedMatches);
    items.ClearItems();
    items.Append(result);
  }
  else if (custom)
  {
    CFileItemList matches;
    for (const auto& item : items)
      if (item->IsParentFolder() || Matches(*item, filters)) matches.Add(item);
    items.ClearItems();
    items.Append(matches);
  }
  if (items.IsPath("consoles://platforms/all/") && items.IsEmpty() && filter.empty() &&
      std::all_of(filters.begin(), filters.end(), [](const auto& field) { return field.empty(); }))
  {
    auto get = std::make_shared<CFileItem>("consoles://platforms/get/", true);
    get->SetLabel("Get games");
    get->SetArt("icon", "DefaultAddonGame.png");
    items.Add(get);
  }
  std::string first;
  bool mixed = false;
  for (const auto& item : items)
  {
    if (item->m_bIsFolder) continue;
    const auto platform = item->GetProperty("game.platform").asString();
    if (first.empty()) first = platform;
    else if (first != platform) { mixed = true; break; }
  }
  m_vecItems->SetProperty("XboxMixedPlatforms", mixed ? "true" : "false");
  return baseFiltered || custom;
}

void CGUIWindowPrograms::EditGameFilters()
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
  if (!dialog)
    return;
  auto& filters = m_vecItems->IsPath("consoles://library/snes/") ? m_snesFilters : m_gameFilters;
  auto draft = filters;
  int focus = TITLE;
  for (;;)
  {
    const auto revision = m_libraryRevision;
    CFileItemList matches;
    int count = 0;
    const bool prepareCovers = draft != filters && m_guiState && m_viewControl.GetCurrentControl() == 500;
    for (const auto& item : *m_unfilteredItems)
      if (!item->m_bIsFolder && Matches(*item, draft))
      {
        ++count;
        if (prepareCovers) matches.Add(item);
      }
    if (prepareCovers)
    {
      auto order = m_guiState->GetSortMethod();
      order.sortOrder = m_guiState->GetSortOrder();
      matches.Sort(order);
      // The modal loop gives the GUI one cover per frame. Keep texture
      // acquisition and release on the same thread as the Games wall.
      for (int i = 0; i < std::min(15, count); ++i)
      {
        auto path = matches[i]->GetArt(matches[i]->HasArt("wall") ? "wall" : "icon");
        if (!path.empty())
          m_filterCoverPaths.push_back(std::move(path));
      }
    }
    dialog->Reset();
    dialog->SetHeading(39332);
    for (int i = TITLE; i < FIELD_COUNT; ++i)
      dialog->Add(GameFilterLabel(i) + "   " + Describe(draft[i]));
    dialog->Add(StringUtils::Format(g_localizeStrings.Get(39337), count));
    dialog->Add(g_localizeStrings.Get(13007));
    dialog->SetSelected(focus);
    dialog->Open();
    FinishFilterCovers(dialog->IsConfirmed() && dialog->GetSelectedItem() == FIELD_COUNT &&
                       revision == m_libraryRevision);
    if (!dialog->IsConfirmed())
      return;
    focus = dialog->GetSelectedItem();
    if (focus == FIELD_COUNT)
    {
      filters = draft;
      if (prepareCovers && revision == m_libraryRevision)
      {
        m_confirmedMatches = std::make_unique<CFileItemList>();
        m_confirmedMatches->Assign(matches);
      }
      OnFilterItems("");
      m_confirmedMatches = nullptr;
      m_focusAfterFilter = true;
      return;
    }
    if (focus == FIELD_COUNT + 1)
    {
      draft = {};
      focus = TITLE;
      continue;
    }
    if (focus < TITLE || focus >= FIELD_COUNT)
      return;
    EditField(*dialog, focus, draft, *m_unfilteredItems);
  }
}

bool CGUIWindowPrograms::OnMessage(CGUIMessage& message)
{
#ifdef KODI_XODK_APPLICATION
  if (message.GetMessage() == WebPlayGame && message.GetItem())
  {
    LaunchLibraryGame(std::static_pointer_cast<CFileItem>(message.GetItem()), false, message.GetParam1() != 0);
    return true;
  }
#endif
  switch ( message.GetMessage() )
  {
  case GUI_MSG_WINDOW_DEINIT:
    {
      FinishFilterCovers(false);
      ReleasePickerCovers();
#ifdef KODI_XODK_APPLICATION
      // PreviousWindow can omit the destination. The manager checks the actual
      // window on its next frame and drops the collection outside Home or Games.
      LeaveGameCollection(message.GetParam1() == WINDOW_HOME || message.GetParam1() == 0);
#else
      ClearGameCollectionSnapshot();
#endif
      m_focusAfterFilter = false;
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
      StopGameplayBrowser();
#endif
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

      if (IsGameCollection(message.GetStringParam(0)) || message.GetStringParam(0) == GameSystemsPath)
        m_vecItems->SetPath(message.GetStringParam(0));
      // is this the first time accessing this window?
      if (m_vecItems->GetPath() == "?" && message.GetStringParam().empty())
        message.SetStringParam(CMediaSourceSettings::GetInstance().GetDefaultSource("programs"));

      return CGUIMediaWindow::OnMessage(message);
    }
  break;

  case GUI_MSG_CLICKED:
    {
#ifdef _XBOX
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
      if (message.GetSenderId() == 636 && IsGameCollection(m_vecItems->GetPath()))
      {
        StartGameplayBrowser();
        return true;
      }
      if (message.GetSenderId() == 635 && IsGameCollection(m_vecItems->GetPath()))
      {
        m_preview.Clear();
        AuditGameMedia(*m_vecItems);
        return true;
      }
#endif
      if (message.GetSenderId() == 19 && (m_vecItems->IsPath("xboxgames://installed/") || URIUtils::IsProtocol(m_vecItems->GetPath(), "consoles")))
      {
        EditGameFilters();
        return true;
      }
      if (message.GetSenderId() == 634 && m_viewControl.GetCurrentControl() == 500 &&
          (URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::IsProtocol(m_vecItems->GetPath(), "consoles")))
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
#ifdef KODI_XODK_APPLICATION
      if (message.GetSenderId() == 638)
      {
        const int i = m_viewControl.GetSelectedItem();
        if (i >= 0 && i < m_vecItems->Size() && m_vecItems->Get(i)->HasProperty("native.secondary"))
          LaunchLibraryGame(m_vecItems->Get(i), true, true);
        return true;
      }
      if (message.GetSenderId() == 637 && IsGameCollection(m_vecItems->GetPath()))
      {
        if (KODI::Xbox::NativePorts::CheckForUpdates())
        {
          int count = 0;
          for (const auto& item : *m_unfilteredItems)
          {
            KODI::Xbox::NativePorts::RefreshStatus(*item);
            if (item->GetProperty("native.availability").asString() == "Update available") ++count;
          }
          if (count && CGUIDialogYesNo::ShowAndGetInput("Game updates", fmt::format("{} available in this collection. Show updated games?", count)))
          {
            if (m_vecItems->IsPath("consoles://platforms/get/"))
              Update("consoles://platforms/all/");
            m_gameFilters = {};
            m_gameFilters[AVAILABILITY] = {"Update available"};
          }
          if (!count) KODI::MESSAGING::HELPERS::ShowOKDialogText("Game updates", "No catalog updates found in this collection.");
          OnFilterItems("");
        }
        return true;
      }
#endif
      if (message.GetSenderId() == 629 && m_vecItems->IsPath("consoles://library/snes/"))
      {
        m_vecItems->RemoveDiscCache(WINDOW_PROGRAMS);
        m_vecItems->RemoveDiscCache(SnesIndexCache);
        Update("consoles://library/snes/");
        return true;
      }
      if (message.GetSenderId() == 629 && m_dlgProgress &&
          (m_vecItems->IsPath("xboxgames://installed/") || IsGameCollection(m_vecItems->GetPath())))
      {
        const auto scan = ScanXboxGameMetadata(*m_dlgProgress);
        if (scan == XboxGameScanResult::Completed)
        {
          XFILE::CXboxGamesDirectory::InvalidateCache();
          CFileItemList snes("consoles://library/snes/");
          snes.RemoveDiscCache(SnesIndexCache);
          CFileItemList nes("consoles://library/nes/");
          nes.RemoveDiscCache(NesIndexCache);
          CFileItemList n64("consoles://library/n64/");
          n64.RemoveDiscCache(N64IndexCache);
          Update(std::string(m_vecItems->GetPath()));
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
        if (URIUtils::IsProtocol(m_vecItems->GetPath(), "consoles") &&
            (iAction == ACTION_SELECT_ITEM || iAction == ACTION_MOUSE_LEFT_CLICK) &&
            iItem >= 0 && iItem < m_vecItems->Size() && !(*m_vecItems)[iItem]->m_bIsFolder)
        {
          OnPlayMedia(iItem);
          return true;
        }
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
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
    if (IsGameCollection(m_vecItems->GetPath()) && !item->m_bIsFolder)
    {
      if (item->HasProperty("native.secondary"))
        buttons.Add(CONTEXT_BUTTON_PLAY_OTHER, item->GetProperty("native.secondary").asString());
      if (item->GetProperty("native.availability").asString() == "Update available")
        buttons.Add(CONTEXT_BUTTON_ACTIVATE, "Install game update");
      else if (item->GetProperty("native.unmanaged").asBoolean())
        buttons.Add(CONTEXT_BUTTON_ACTIVATE, "Install catalog version");
      buttons.Add(CONTEXT_BUTTON_SET_ART, 39443);
      buttons.Add(CONTEXT_BUTTON_REFRESH_THUMBS, 39444);
    }
#endif
#ifdef _XBOX
    if ((URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::HasExtension(item->GetPath(), ".xbe")) && !item->m_bIsFolder)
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
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  if (button == CONTEXT_BUTTON_PLAY_OTHER && item && item->HasProperty("native.secondary"))
  {
    LaunchLibraryGame(item, true, true);
    return true;
  }
  if (button == CONTEXT_BUTTON_ACTIVATE && item && (item->GetProperty("native.availability").asString() == "Update available" || item->GetProperty("native.unmanaged").asBoolean()))
  {
    KODI::Xbox::NativePorts::Activate(*item, true);
    KODI::Xbox::NativePorts::RefreshStatus(*item);
    OnFilterItems("");
    return true;
  }
  if (item && !item->m_bIsFolder && IsGameCollection(m_vecItems->GetPath()) &&
      (button == CONTEXT_BUTTON_SET_ART || button == CONTEXT_BUTTON_REFRESH_THUMBS))
  {
    m_preview.Clear();
    RepairGamePreviews(*item, *m_vecItems, button == CONTEXT_BUTTON_REFRESH_THUMBS);
    m_preview.Clear();
    return true;
  }
#endif
  if (button == CONTEXT_BUTTON_NAVIGATE && item && !item->m_bIsFolder &&
      (URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::HasExtension(item->GetPath(), ".xbe")))
  {
    ShowXboxGameSaves(*item);
    return true;
  }
  if (button == CONTEXT_BUTTON_INFO && item && (URIUtils::IsProtocol(m_vecItems->GetPath(), "xboxgames") || URIUtils::HasExtension(item->GetPath(), ".xbe")))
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
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  items.SetProperty("XboxMediaAudit", IsGameCollection(items.GetPath()) && !items.IsPath("consoles://platforms/get/"));
#endif
  if ((IsGameCollection(items.GetPath()) || items.IsPath(GameSystemsPath)) && items.Size() && items[0]->IsParentFolder())
    items.Remove(0);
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

void CGUIWindowPrograms::FinishFilterCovers(bool showResults)
{
  for (size_t i = 0; i < m_preparedFilterCovers; ++i)
  {
    if (showResults)
      m_pickerCovers.push_back(std::move(m_filterCoverPaths[i]));
    else
      CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(m_filterCoverPaths[i]);
  }
  m_filterCoverPaths.clear();
  m_preparedFilterCovers = 0;
}

void CGUIWindowPrograms::ReleasePickerCovers()
{
  for (const auto& path : m_pickerCovers)
    CServiceBroker::GetGUI()->GetLargeTextureManager().ReleaseImage(path);
  m_pickerCovers.clear();
}

void CGUIWindowPrograms::DoRender()
{
  CGUIMediaWindow::DoRender();
  // Wall textures are deleted when their last user releases them. Let the new
  // wall acquire its references before releasing the picker's references.
  if (!m_pickerCovers.empty() && !m_vecItems->IsPath(GameSystemsPath))
    ReleasePickerCovers();
}

void CGUIWindowPrograms::HoldVisibleWallCovers()
{
  if (m_viewControl.GetCurrentControl() != 500)
    return;
  auto* wall = dynamic_cast<CGUIBaseContainer*>(GetControl(500));
  if (!wall)
    return;

  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  if (memory.availPhys < 16 * 1024 * 1024)
    return;

  auto& textures = CServiceBroker::GetGUI()->GetLargeTextureManager();
  // The five-column wall also prepares the row just beyond the visible tiles.
  for (int i = 0; i < 20; ++i)
  {
    const auto item = wall->GetListItem(i, INFOFLAG_LISTITEM_POSITION);
    if (!item)
      break;
    const auto path = item->GetArt(item->HasArt("wall") ? "wall" : "icon");
    CTextureArray texture;
    // Hold only small covers that are already resident while the picker is open.
    if (!path.empty() && textures.GetImage(path, texture, false, false) &&
        texture.size() == 1 && texture.m_texWidth <= 256 && texture.m_texHeight <= 256)
    {
      textures.GetImage(path, texture, true, false);
      m_pickerCovers.push_back(path);
    }
  }
}

bool CGUIWindowPrograms::Update(const std::string &strDirectory, bool updateFilterPath /* = true */)
{
  if (m_thumbLoader.IsLoading())
    m_thumbLoader.StopThread();

#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  if (!m_gameplayOrder.empty())
    StopGameplayBrowser();
#endif
  ++m_libraryRevision;
  m_confirmedMatches.reset();
  if (!m_vecItems->IsPath(GameSystemsPath) || !IsGameCollection(strDirectory))
    ReleasePickerCovers();
  if (strDirectory == GameSystemsPath && IsGameCollection(m_vecItems->GetPath()))
  {
    HoldVisibleWallCovers();
    RememberGameCollectionOrder(*m_vecItems);
  }
  if (m_vecItems->IsPath(GameSystemsPath) && IsGameCollection(strDirectory))
    m_gameFilters = {};
  std::string restore;
  if (URIUtils::IsProtocol(strDirectory, "consoles"))
  {
#ifdef KODI_XODK_APPLICATION
    if (!IsGameCollection(strDirectory))
#endif
    {
      CFileItemList transient(strDirectory);
      transient.RemoveDiscCache(WINDOW_PROGRAMS);
    }
    CXBMCTinyXML doc;
    if (doc.LoadFile(SnesReturnFile) && doc.RootElement())
    {
      const auto* root = doc.RootElement();
      if (const char* rom = root->Attribute("rom"))
        restore = rom;
      auto& savedFilters = strDirectory == "consoles://library/snes/" ? m_snesFilters : m_gameFilters;
      savedFilters = {};
      for (auto* choice = root->FirstChildElement("choice"); choice; choice = choice->NextSiblingElement("choice"))
      {
        int field = -1;
        if (choice->QueryIntAttribute("field", &field) == TIXML_SUCCESS && field >= 0 &&
            field < FIELD_COUNT && choice->GetText())
          savedFilters[field].push_back(choice->GetText());
      }
    }
  }
  const auto start = std::chrono::steady_clock::now();
  if (!CGUIMediaWindow::Update(strDirectory, updateFilterPath))
    return false;

  if (URIUtils::IsProtocol(strDirectory, "xboxgames") || IsGameCollection(strDirectory))
  {
    MM_STATISTICS memory{};
    memory.Length = sizeof(memory);
    if (MmQueryStatistics(&memory) == STATUS_SUCCESS)
    {
      const auto pageKiB = PAGE_SIZE / 1024;
      CLog::Log(LOGNOTICE, "Xbox Games view ready in {} ms: {} entries, {} KiB available",
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count(),
                m_vecItems->Size(), memory.AvailablePages * pageKiB);
    }
  }

  if (!restore.empty())
  {
    m_restoreSelection = restore;
    m_viewControl.SetSelectedItem(restore);
    XFILE::CFile::Delete(SnesReturnFile);
  }
  m_overviewPath.clear();
  m_gameOverview.reset();
  SetProperty("XboxGameOverview", {});
#ifdef _XBOX
  // The native game list supplies its own covers. Let the view load visible
  // artwork instead of caching every installed game's image on entry.
  if (!URIUtils::IsProtocol(strDirectory, "xboxgames") && !URIUtils::IsProtocol(strDirectory, "consoles"))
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
#if defined(KODI_XODK_APPLICATION) && defined(KODI_XBOX_FFMPEG)
  m_preview.Clear();
#endif

#ifdef _XBOX
  return LaunchLibraryGame(pItem, true);
#else
  return false;
#endif
}

bool CGUIWindowPrograms::LaunchLibraryGame(const CFileItemPtr& pItem, bool fromWall, bool changeVersion)
{
#ifdef _XBOX
  auto path = pItem->GetPath();
#ifdef KODI_XODK_APPLICATION
  auto emulator = pItem->GetProperty("snes.emulator").asString();
  auto launchMode = pItem->GetProperty("game.launchmode").asString();
  auto crc = pItem->GetProperty("n64.crc").asString();
  const auto& variants = pItem->GetProperty("game.other");
  auto saveReturn = [&] {
    CXBMCTinyXML doc;
    auto* root = new TiXmlElement("snes");
    doc.LinkEndChild(root);
    root->SetAttribute("rom", pItem->GetPath().c_str());
    if (fromWall && IsGameCollection(m_vecItems->GetPath()))
      root->SetAttribute("collection", m_vecItems->IsPath("consoles://platforms/get/") ? "consoles://platforms/all/" : m_vecItems->GetPath().c_str());
    for (int field = 0; !m_vecItems->IsPath("consoles://platforms/get/") && field < FIELD_COUNT; ++field)
      for (const auto& value : m_gameFilters[field])
      {
        if (field == AVAILABILITY && pItem->GetProperty("native.catalogonly").asBoolean()) continue;
        auto* choice = new TiXmlElement("choice");
        choice->SetAttribute("field", field);
        choice->LinkEndChild(new TiXmlText(value.c_str()));
        root->LinkEndChild(choice);
      }
    return doc.SaveFile(SnesReturnFile);
  };
  if (changeVersion && pItem->GetProperty("native.standalone").asBoolean() &&
      pItem->GetProperty("native.availability").asString() == "Update available")
  {
    KODI::Xbox::NativePorts::Activate(*pItem, true);
    KODI::Xbox::NativePorts::RefreshStatus(*pItem);
    OnFilterItems("");
    return true;
  }
  if (!changeVersion && fromWall && pItem->GetProperty("native.availability").asString() == "Update available" &&
      m_gameFilters[AVAILABILITY] == Selections{"Update available"})
  {
    auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
    if (!dialog) return false;
    dialog->Reset();
    dialog->SetHeading(pItem->GetLabel());
    dialog->Add("Install game update");
    dialog->Add("Play installed version");
    dialog->Open();
    if (!dialog->IsConfirmed()) return false;
    if (dialog->GetSelectedItem() == 0)
    {
      KODI::Xbox::NativePorts::Activate(*pItem, true);
      KODI::Xbox::NativePorts::RefreshStatus(*pItem);
      OnFilterItems("");
      return true;
    }
  }
  if (pItem->GetProperty("native.standalone").asBoolean())
  {
    const auto launcher = KODI::Xbox::NativePorts::Activate(*pItem);
    if (launcher.empty()) return false;
    if (saveReturn())
    {
      KODI::Xbox::NativePorts::Launch(launcher, path);
      XFILE::CFile::Delete(SnesReturnFile);
      KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not launch the game.");
    }
    else KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not save the return location in Play.");
    return false;
  }
  namespace Ports = KODI::Xbox::NativePorts;
  const bool portGame = pItem->HasProperty("native.rom");
  const bool preferredPort = portGame && Ports::PrefersPort(*pItem);
  if (portGame)
  {
    Ports::RefreshStatus(*pItem);
    const bool ready = pItem->GetProperty("native.ready").asBoolean();
    bool usePort = ready && preferredPort;
    if (changeVersion && ready)
    {
      auto* versions = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
      if (!versions) return false;
      versions->Reset();
      versions->SetHeading("Change version");
      versions->Add("Emulator");
      versions->Add(pItem->GetProperty("native.versionlabel").asString());
      versions->SetSelected(preferredPort ? 1 : 0);
      versions->Open();
      if (!versions->IsConfirmed()) return false;
      usePort = versions->GetSelectedItem() == 1;
    }
    else if (changeVersion)
      usePort = true;

    if (usePort)
    {
      const auto launcher = Ports::Activate(*pItem);
      Ports::RefreshStatus(*pItem);
      if (launcher.empty())
      {
        if (fromWall) OnFilterItems("");
        return false;
      }
      if (!saveReturn())
      {
        KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not save the return location in Play.");
        return false;
      }
      if (!preferredPort && !Ports::RememberVersion(*pItem, true))
        CLog::Log(LOGERROR, "Could not save the Xbox port preference for {}", path);
      Ports::Launch(launcher, pItem->GetProperty("native.rom").asString());
      if (!preferredPort) Ports::RememberVersion(*pItem, false);
      XFILE::CFile::Delete(SnesReturnFile);
      KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not launch the Xbox port.");
      return false;
    }
  }
  if (variants.isArray() && variants.size())
  {
    auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(WINDOW_DIALOG_SELECT);
    if (!dialog) return false;
    dialog->Reset();
    dialog->SetHeading(pItem->GetLabel());
    std::vector<int> options;
    auto add = [&](int index, const std::string& method, const std::string& file) {
      if (portGame && method != "Emulated") return;
      if (!portGame && fromWall && !m_gameFilters[METHOD].empty() &&
          !Accepts(m_gameFilters[METHOD], METHOD, method)) return;
      options.push_back(index);
      const auto launcherName = index < 0 ? pItem->GetProperty("game.launchername").asString()
                                          : variants[index]["launcherName"].asString();
      if (!launcherName.empty())
        dialog->Add(launcherName + "  (" + file + ")");
      else if (method == "Native port" && variants.size() == 1)
        dialog->Add("Native Xbox port");
      else if (method == "Emulated" && pItem->GetProperty("game.platform").asString() == "Nintendo 64" &&
               variants.size() == 1 && pItem->GetProperty("game.method").asString().find("Native port") != std::string::npos)
        dialog->Add("Nintendo 64 (Surreal64)");
      else
        dialog->Add(method + "  (" + file + ")");
    };
    add(-1, pItem->GetProperty("game.primarymethod").asString(), path);
    for (unsigned i = 0; i < variants.size(); ++i)
      add(i, variants[i]["method"].asString(), variants[i]["path"].asString());
    if (options.empty()) return false;
    int selected = options.front();
    if (options.size() > 1)
    {
      const char* preference = "special://profile/game-launchers.xml";
      auto choicePath = [&](int i) { return i < 0 ? path : variants[i]["path"].asString(); };
      auto choiceCore = [&](int i) { return i < 0 ? emulator : variants[i]["emulator"].asString(); };
      CXBMCTinyXML saved;
      saved.LoadFile(preference);
      auto* root = saved.RootElement();
      if (!root)
      {
        root = new TiXmlElement("launchers");
        saved.LinkEndChild(root);
      }
      auto* entry = root->FirstChildElement("game");
      for (; entry; entry = entry->NextSiblingElement("game"))
        if (entry->Attribute("primary") && path == entry->Attribute("primary")) break;
      if (entry)
      {
        const char* file = entry->Attribute("file");
        const char* core = entry->Attribute("core");
        for (size_t i = 0; file && core && i < options.size(); ++i)
          if (choicePath(options[i]) == file && choiceCore(options[i]) == core)
          {
            selected = options[i];
            dialog->SetSelected(static_cast<int>(i));
            break;
          }
      }
      if (!portGame)
      {
        dialog->Open();
        if (!dialog->IsConfirmed()) return false;
        selected = options.at(dialog->GetSelectedItem());
        if (!entry)
        {
          entry = new TiXmlElement("game");
          root->LinkEndChild(entry);
          entry->SetAttribute("primary", path.c_str());
        }
        entry->SetAttribute("file", choicePath(selected).c_str());
        entry->SetAttribute("core", choiceCore(selected).c_str());
        if (!saved.SaveFile(preference))
          CLog::Log(LOGERROR, "Could not save Xbox game launcher preference for {}", path);
      }
    }
    if (selected >= 0)
    {
      path = variants[selected]["path"].asString();
      emulator = variants[selected]["emulator"].asString();
      launchMode = variants[selected]["launchMode"].asString();
      crc = variants[selected]["crc"].asString();
    }
  }
  if (!emulator.empty())
  {
    struct LaunchData
    {
      uint32_t magic = 0xEE456777;
      char rom[300]{}, returnTitle[100]{}, returnDirectory[350]{};
      uint8_t options[3]{}, reserved[2315]{};
    } data;
    static_assert(sizeof(data) == xodk::title::LAUNCH_DATA_BYTES);
    char image[512]{};
    const bool n64 = launchMode == "surreal64" ||
                     (launchMode.empty() && pItem->GetProperty("game.platform").asString() == "Nintendo 64");
    const bool nes = launchMode.empty() && pItem->GetProperty("game.platform").asString() == "Nintendo (NES)";
    const auto dir = URIUtils::GetDirectory(emulator);
    std::array<uint32_t, xodk::title::LAUNCH_DATA_BYTES / sizeof(uint32_t)> mame{};
    const bool useMame = StringUtils::StartsWith(launchMode, "mame2026:");
    if (useMame)
    {
      const auto value = launchMode.substr(9);
      if (!StringUtils::IsNaturalNumber(value) || value.size() > 4) return false;
      const auto index = static_cast<unsigned>(std::stoul(value));
      XFILE::CFile core;
      if (index >= 5397 || !core.Open(emulator) || core.GetLength() != 44048384) return false;
      mame[0] = 2; // MAMEoX LAUNCH_RUN_GAME
      mame[1] = 5397;
      mame[2] = index;
    }
    const bool externalRom = launchMode == "pointer";
    const bool absoluteRom = launchMode == "absolute" || launchMode == "surreal64";
    if (!externalRom && !absoluteRom && !StringUtils::StartsWithNoCase(path, dir)) return false;
    auto rom = (externalRom || absoluteRom) ? path : "D:\\" + path.substr(dir.size());
    if (launchMode == "id")
    {
      rom = URIUtils::GetFileName(path);
      URIUtils::RemoveExtension(rom);
    }
    if (n64 && !crc.empty())
    {
      auto* history = fopen("E:\\TDATA\\64ce64ce\\Tmp.ini", "wb");
      if (!history) return false;
      const auto bytes = fprintf(history, "[History]\r\nromname=Emustation Loader\r\nromCRC=%s\r\n",
                                 StringUtils::ToLower(std::as_const(crc)).c_str());
      const auto closed = fclose(history);
      if (bytes < 0 || closed != 0) return false;
    }
    if (!xodk::title::GetImagePath(image, sizeof(image)))
      return false;
    const std::string current(image);
    const auto split = current.find_last_of("\\/;");
    if (split == std::string::npos || split >= sizeof(data.returnDirectory) ||
        current.size() - split - 1 >= sizeof(data.returnTitle) || rom.size() >= sizeof(data.rom))
      return false;
    memcpy(data.returnDirectory, image, split);
    strcpy(data.returnTitle, image + split + 1);
    strcpy(data.rom, rom.c_str());

    if (saveReturn())
    {
      if (nes || externalRom)
      {
        // Both installed CoinOPS NES cores read the selected ROM from game.txt.
        const auto pointer = URIUtils::AddFileToFolder(dir, "game.txt");
        FILE* file = rom.size() < 99 && XFILE::CFile::Exists(path) ? fopen(pointer.c_str(), "wb") : nullptr;
        if (file)
        {
          const bool written = fwrite(rom.data(), 1, rom.size(), file) == rom.size();
          if (fclose(file) == 0 && written)
            CXBOXUtil::LaunchExecutable(emulator, nullptr, path);
        }
      }
      else
      {
        if (preferredPort && !Ports::RememberVersion(*pItem, false))
          CLog::Log(LOGERROR, "Could not save the emulator preference for {}", path);
        CXBOXUtil::LaunchExecutable(emulator, useMame ? static_cast<const void*>(mame.data()) : &data, path);
        if (preferredPort) Ports::RememberVersion(*pItem, true);
      }
    }
    XFILE::CFile::Delete(SnesReturnFile);
    KODI::MESSAGING::HELPERS::ShowOKDialogText(257, "Could not launch the game.");
    return false;
  }
#endif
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
    return GameSystemsPath;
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
  if (URIUtils::HasExtension(item->GetPath(), ".xbe") && !item->m_bIsFolder)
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
