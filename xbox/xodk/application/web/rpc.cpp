// SPDX-License-Identifier: GPL-2.0-or-later
#include "FileItem.h"
#include "McpDepth.h"
#include "guilib/JpegIO.h"
#include "guilib/TextureFormats.h"
#include "utils/Base64.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"
#include <xodk/graphics/gpu.hpp>
#include "programs/GUIWindowPrograms.h"
#include "PlayListPlayer.h"
#include "ServiceBroker.h"
#include "TextureCache.h"
#include "addons/AddonManager.h"
#include "addons/AddonVersion.h"
#include "addons/IAddon.h"
#include "addons/addoninfo/AddonInfo.h"
#include "application/Application.h"
#include "application/ApplicationPlayer.h"
#include "application/ApplicationVolumeHandling.h"
#include "application/ApplicationPowerHandling.h"
#include "guilib/GUIAudioManager.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindow.h"
#include "guilib/GUIComponent.h"
#include "input/WindowTranslator.h"
#include "utils/MemUtils.h"
#include "input/actions/Action.h"
#include "input/actions/ActionIDs.h"
#include "messaging/ApplicationMessenger.h"
#include "guilib/GUIWindowManager.h"
#include "playlists/PlayList.h"
#include "server.h"
#include "../ftp/ftp_server.hpp"
#include "runtime/kernel/kernel.h"
#include "utils/JSONVariantWriter.h"
#include "utils/Variant.h"
#include "video/VideoDatabase.h"
#include "video/VideoInfoTag.h"

#include <nlohmann/json.hpp>

namespace kodi::web
{
namespace
{
using Json = nlohmann::json;
// Xbox kernel interrupt time is monotonic and measured in 100 ns ticks.
const auto kodiStartTicks = KeQueryInterruptTime();
constexpr uint64_t ticksPerSecond = 10'000'000;
const Json empty = Json::object();

Json Screenshot()
{
  namespace gpu = xodk::graphics::gpu;
  const auto* pixels = gpu::GetFrontBuffer();
  const auto width = gpu::GetFramebufferWidth();
  const auto height = gpu::GetFramebufferHeight();
  const auto pitch = gpu::GetFramebufferPitch();
  if (!pixels || !width || !height || width > 1920 || height > 1080 ||
      pitch < width * sizeof(*pixels) || pitch % sizeof(*pixels))
    throw std::runtime_error("Kodi has no readable display frame.");

  // Snapshot the displayed frame on the GUI thread before compressing it.
  // SD scanout uses rectangular pixels. JPEG viewers assume square pixels.
  const auto mode = CServiceBroker::GetWinSystem()->GetGfxContext().GetResInfo();
  const unsigned h = height;
  const bool wide = mode.dwFlags & D3DPRESENTFLAG_WIDESCREEN;
  const unsigned w = height <= 576 ? (wide ? (height * 16 + 4) / 9 : (height * 4 + 1) / 3) : width;
  std::vector<unsigned char> rgb(w * h * 3);
  auto* dst = rgb.data();
  for (unsigned y = 0; y < h; ++y)
  {
    const auto* row = pixels + y * (pitch / sizeof(*pixels));
    for (unsigned x = 0; x < w; ++x)
    {
      if (w == width)
      {
        const auto color = row[x];
        *dst++ = static_cast<unsigned char>(color >> 16);
        *dst++ = static_cast<unsigned char>(color >> 8);
        *dst++ = static_cast<unsigned char>(color);
        continue;
      }
      const int source = std::clamp(static_cast<int>((2 * x + 1) * width * 128 / w) - 128,
                                    0, static_cast<int>((width - 1) * 256));
      const unsigned index = source >> 8;
      const unsigned fraction = source & 255;
      const auto left = row[index];
      const auto right = fraction ? row[index + 1] : left;
      for (const unsigned shift : {16u, 8u, 0u})
        *dst++ = (((left >> shift) & 255) * (256 - fraction) +
                  ((right >> shift) & 255) * fraction + 128) >> 8;
    }
  }
  CJpegIO encoder;
  unsigned char* data = nullptr;
  unsigned size = 0;
  if (!encoder.CreateThumbnailFromSurface(rgb.data(), w, h, XB_FMT_RGB8, w * 3, "", data, size))
    throw std::runtime_error("Kodi could not encode the screenshot.");
  return {{"type", "image"}, {"mimeType", "image/jpeg"},
          {"data", Base64::Encode(reinterpret_cast<const char*>(data), size)}};
}

Json Arg(const Json& args, const char* key, size_t pos, Json fallback = nullptr)
{
  if (args.is_object() && args.contains(key))
    return args.at(key);
  if (args.is_array() && pos < args.size())
    return args.at(pos);
  return fallback;
}

Json Clock(int64_t ms)
{
  return {{"hours", ms / 3600000},
          {"minutes", ms / 60000 % 60},
          {"seconds", ms / 1000 % 60},
          {"milliseconds", ms % 1000}};
}

Json Movie(const CVideoInfoTag& tag, CVideoDatabase* db = nullptr)
{
  CVariant fields;
  tag.Serialize(fields);
  std::string encoded;
  CJSONVariantWriter::Write(fields, encoded, true);
  auto item = Json::parse(encoded);
  item["movieid"] = item["id"] = tag.m_iDbId;
  item["type"] = "movie";
  item["label"] = tag.m_strTitle;
  item["file"] = tag.m_strFileNameAndPath;
  item["fanart"] = item["thumbnail"] = "";
  item["art"] = Json::object();
  if (db)
  {
    std::map<std::string, std::string> art;
    db->GetArtForItem(tag.m_iDbId, "movie", art);
    for (const auto* kind : {"poster", "thumb", "fanart"})
      if (!art[kind].empty())
      {
        const auto key = std::string(kind) == "fanart" ? "fanart" : "thumbnail";
        item["art"][kind] = std::to_string(tag.m_iDbId) + "-" + kind;
        if (item[key] == "")
          item[key] = std::to_string(tag.m_iDbId) + "-" + kind;
      }
  }
  return item;
}

// Adapted from Team Kodi's Omega InputOperations.cpp.
Json Input(const std::string& method, const Json& args)
{
  auto& windows = CServiceBroker::GetGUI()->GetWindowManager();
  if (method == "Input.SendText")
  {
    std::string text = Arg(args, "text", 0);
    bool done = Arg(args, "done", 1, true);
    if (!CGUIKeyboardFactory::SendTextToActiveKeyboard(text, done))
    {
      auto* window = windows.GetWindow(windows.GetActiveWindowOrDialog());
      if (window)
      {
        CGUIMessage msg(GUI_MSG_SET_TEXT, 0, window->GetFocusedControlID());
        msg.SetLabel(text);
        msg.SetParam1(done);
        CServiceBroker::GetAppMessenger()->SendGUIMessage(msg, window->GetID());
      }
    }
    return "OK";
  }
  static const std::map<std::string,int> actions = {
    {"Input.Left", ACTION_MOVE_LEFT}, {"Input.Right", ACTION_MOVE_RIGHT},
    {"Input.Up", ACTION_MOVE_UP}, {"Input.Down", ACTION_MOVE_DOWN},
    {"Input.Select", ACTION_SELECT_ITEM}, {"Input.Back", ACTION_NAV_BACK},
    {"Input.ContextMenu", ACTION_CONTEXT_MENU}, {"Input.Info", ACTION_SHOW_INFO},
    {"Input.ShowOSD", ACTION_SHOW_OSD}};
  auto action = actions.find(method);
  const bool osd = method == "Input.ExecuteAction" && Arg(args,"action",0) == "osd";
  if (action == actions.end() && !osd && method != "Input.Home")
    throw -32601;
  auto power = CServiceBroker::GetAppComponents().GetComponent<CApplicationPowerHandling>();
  power->ResetScreenSaver();
  if (!power->WakeUpScreenSaverAndDPMS())
  {
    power->ResetSystemIdleTimer();
    if (method == "Input.Home")
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_GUI_ACTIVATE_WINDOW, WINDOW_HOME, 0);
    else
    {
      int id = osd ? ACTION_SHOW_OSD : action->second;
      CServiceBroker::GetGUI()->GetAudioManager().PlayActionSound(id);
      CServiceBroker::GetAppMessenger()->PostMsg(TMSG_GUI_ACTION, WINDOW_INVALID, -1, new CAction(id));
    }
  }
  return "OK";
}

Json Methods(const std::string& method, const Json& args)
{
  auto player = CServiceBroker::GetAppComponents().GetComponent<CApplicationPlayer>();
  auto& playlists = CServiceBroker::GetPlaylistPlayer();
  if (method.rfind("Input.", 0) == 0)
    return Input(method, args);
  if (method == "Xbox.Games")
  {
    auto* window = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIWindowPrograms>(WINDOW_PROGRAMS);
    if (!window) throw -32603;
    return window->QueryGames(args);
  }
  if (method == "Xbox.GetDashboardStatus")
  {
    const auto ticks = KeQueryInterruptTime();
    const auto ftp = kodi::ftp::GetStatus();
    KODI::MEMORY::MemoryStatus memory{};
    KODI::MEMORY::GetMemoryStatus(&memory);
    const int window = CServiceBroker::GetGUI()->GetWindowManager().GetActiveWindow();
    return {{"windowid", window},
            {"window_name", CWindowTranslator::TranslateWindow(window)},
            {"memory", {{"total_bytes", memory.totalPhys}, {"available_bytes", memory.availPhys}}},
            {"application", Methods("Application.GetProperties", empty)},
            {"players", Methods("Player.GetActivePlayers", empty)},
            {"kodi_uptime_seconds", (ticks - kodiStartTicks) / ticksPerSecond},
            {"xbox_uptime_seconds", ticks / ticksPerSecond},
            {"ftp", {{"listening", ftp.listening}, {"connections", ftp.connections},
                     {"uploads", ftp.uploads}, {"downloads", ftp.downloads}}}};
  }
  if (method == "JSONRPC.Ping")
    return "pong";
  if (method == "Addons.GetAddons")
  {
    auto& manager = CServiceBroker::GetAddonMgr();
    ADDON::VECADDONS installed;
    manager.GetInstalledAddons(installed);
    Json addons = Json::array();
    auto filter = Arg(args, "enabled", 2, "all");
    auto type = Arg(args, "type", 0, "unknown");
    for (const auto& addon : installed)
    {
      auto name = ADDON::CAddonInfo::TranslateType(addon->MainType());
      bool enabled = !manager.IsAddonDisabled(addon->ID());
      if ((type == "unknown" || type == name) && (filter == "all" || filter == enabled))
        addons.push_back({{"addonid", addon->ID()},
                          {"type", name},
                          {"name", addon->Name()},
                          {"version", addon->Version().asString()},
                          {"enabled", enabled},
                          {"summary", addon->Summary()},
                          {"description", addon->Description()},
                          {"author", addon->Author()},
                          {"dependencies", Json::array()}});
    }
    return {{"addons", addons},
            {"limits", {{"start", 0}, {"end", addons.size()}, {"total", addons.size()}}}};
  }
  if (method == "GUI.SetFullscreen")
  {
    if (Arg(args, "fullscreen", 0) != true)
      throw -32602;
    CServiceBroker::GetGUI()->GetWindowManager().SwitchToFullScreen();
    return g_application.IsFullScreen();
  }
  if (method == "Application.GetProperties")
  {
    auto volume = CServiceBroker::GetAppComponents().GetComponent<CApplicationVolumeHandling>();
    return {{"name", "Kodi"},
            {"volume", int(volume->GetVolumePercent())},
            {"muted", volume->IsMuted()},
            {"version", {{"major", 21}, {"minor", 3}, {"tag", "stable"}}}};
  }
  if (method == "Player.GetActivePlayers")
  {
    Json active = Json::array();
    if (player->IsPlayingVideo())
      active.push_back({{"playerid", 1}, {"type", "video"}, {"playertype", "internal"}});
    return active;
  }
  if (method == "VideoLibrary.GetMovies" || method == "VideoLibrary.GetMovieDetails" ||
      method == "VideoLibrary.GetRecentlyAddedMovies")
  {
    CVideoDatabase db;
    if (!db.Open())
      throw -32603;
    if (method == "VideoLibrary.GetMovieDetails")
    {
      CVideoInfoTag tag;
      int id = Arg(args, "movieid", 0);
      if (id < 0 || !db.GetMovieInfo("", tag, id))
        throw -32602;
      return {{"moviedetails", Movie(tag, &db)}};
    }
    CFileItemList list;
    SortDescription sort;
    auto order = Arg(args, "sort", 2, empty);
    sort.sortBy = method == "VideoLibrary.GetRecentlyAddedMovies" ? SortByDateAdded : SortByTitle;
    sort.sortOrder = order.value("order", std::string{}) == "descending" ||
                             method == "VideoLibrary.GetRecentlyAddedMovies"
                         ? SortOrderDescending
                         : SortOrderAscending;
    db.GetMoviesNav("videodb://movies/titles/", list, -1, -1, -1, -1, -1, -1, -1, -1, sort);
    auto limits = Arg(args, "limits", 1, empty);
    int start = std::clamp(limits.value("start", 0), 0, list.Size());
    int end = limits.value("end", 0);
    end = end <= 0 ? list.Size() : std::clamp(end, start, list.Size());
    Json items = Json::array();
    for (int i = start; i < end; ++i)
      if (list[i]->HasVideoInfoTag())
        items.push_back(Movie(*list[i]->GetVideoInfoTag(), &db));
    return {{"movies", items},
            {"limits", {{"start", start}, {"end", end}, {"total", list.Size()}}}};
  }
  if (method == "Playlist.GetItems" || method == "Playlist.Clear" || method == "Playlist.Insert")
  {
    int id = Arg(args, "playlistid", 0);
    if (id != 1 && !(id == 0 && method == "Playlist.GetItems"))
      throw -32602;
    auto listId = id == 1 ? PLAYLIST::TYPE_VIDEO : PLAYLIST::TYPE_MUSIC;
    auto& list = playlists.GetPlaylist(listId);
    if (method == "Playlist.GetItems")
    {
      Json items = Json::array();
      for (int i = 0; i < list.size(); ++i)
        if (list[i]->HasVideoInfoTag())
          items.push_back(Movie(*list[i]->GetVideoInfoTag()));
        else
          items.push_back({{"label", list[i]->GetLabel()}, {"type", "unknown"}});
      return {{"items", items},
              {"limits", {{"start", 0}, {"end", list.size()}, {"total", list.size()}}}};
    }
    if (method == "Playlist.Clear")
      playlists.ClearPlaylist(listId);
    else
    {
      CVideoDatabase db;
      CVideoInfoTag tag;
      int idMovie = Arg(args, "item", 2).at("movieid");
      int position = Arg(args, "position", 1);
      if (idMovie < 0 || position < 0 || position > list.size() || !db.Open() ||
          !db.GetMovieInfo("", tag, idMovie))
        throw -32602;
      playlists.Insert(listId, std::make_shared<CFileItem>(tag), position);
    }
    return "OK";
  }
  if (method == "Player.Open")
  {
    auto item = Arg(args, "item", 0);
    int position = item.at("position");
    if (item.at("playlistid") != 1 || position < 0 ||
        position >= playlists.GetPlaylist(PLAYLIST::TYPE_VIDEO).size())
      throw -32602;
    playlists.SetCurrentPlaylist(PLAYLIST::TYPE_VIDEO);
    if (!playlists.Play(position, ""))
      throw -32603;
    return "OK";
  }
  if (method == "Player.PlayPause" || method == "Player.GetItem" ||
      method == "Player.GetProperties")
  {
    if (Arg(args, "playerid", 0) != 1 || !player->IsPlayingVideo())
      throw -32602;
    if (method == "Player.PlayPause")
    {
      auto play = Arg(args, "play", 1, "toggle");
      if (play == "toggle" || (play.is_boolean() && play.get<bool>() == player->IsPaused()))
        player->Pause();
      else if (!play.is_boolean())
        throw -32602;
      return {{"speed", player->IsPaused() ? 0 : 1}};
    }
    if (method == "Player.GetItem")
    {
      const auto& item = g_application.CurrentFileItem();
      if (item.HasVideoInfoTag())
        return {{"item", Movie(*item.GetVideoInfoTag())}};
      return {{"item", {{"type", "file"}, {"label", item.GetLabel()}}}};
    }
    auto now = player->GetTime(), total = player->GetTotalTime();
    return {{"playlistid", 1},
            {"speed", player->IsPaused() ? 0 : 1},
            {"position", playlists.GetCurrentItemIdx()},
            {"time", Clock(now)},
            {"totaltime", Clock(total)},
            {"percentage", total ? 100.0 * now / total : 0.0},
            {"repeat", "off"},
            {"shuffled", false},
            {"partymode", false},
            {"canseek", player->CanSeek()}};
  }
  throw -32601;
}

Json Call(const Json& request)
{
  Json reply = {{"jsonrpc", "2.0"}, {"id", nullptr}};
  try
  {
    if (!request.is_object() || request.value("jsonrpc", "") != "2.0" ||
        !request.contains("method") || !request.at("method").is_string())
      throw -32600;
    reply["id"] = request.value("id", Json(nullptr));
    reply["result"] = Methods(request.at("method"), request.value("params", empty));
  }
  catch (int code)
  {
    reply["error"] = {{"code", code},
                      {"message", code == -32601   ? "Method not found"
                                  : code == -32602 ? "Invalid params"
                                  : code == -32600 ? "Invalid request"
                                                   : "Internal error"}};
  }
  catch (const std::exception&)
  {
    reply["error"] = {{"code", -32602}, {"message", "Invalid params"}};
  }
  return reply;
}
} // namespace

// Stateless Streamable HTTP, MCP revision used by issue #29.
std::string DispatchMcp(const std::string& body)
{
  if (!WithinMcpDepthLimit(body))
    return R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"JSON exceeds nesting limit"}})";
  const auto request = Json::parse(body, nullptr, false);
  Json reply = {{"jsonrpc", "2.0"}, {"id", nullptr}};
  auto error = [&](int code, const char* message) {
    reply["error"] = {{"code", code}, {"message", message}};
    return reply.dump();
  };
  if (request.is_discarded())
    return error(-32700, "Parse error");
  if (!request.is_object() || !request.contains("method") || !request["method"].is_string() ||
      !request.contains("jsonrpc") || request["jsonrpc"] != "2.0")
    return error(-32600, "Invalid request");
  if (!request.contains("id"))
    return {};
  if (!request["id"].is_string() && !request["id"].is_number_integer())
    return error(-32600, "Invalid request ID");
  reply["id"] = request["id"];
  const auto params = request.value("params", empty);
  if (!params.is_object())
    return error(-32602, "Expected object parameters");
  const auto& method = request["method"];
  if (method == "initialize")
  {
    if (!params.contains("protocolVersion") || !params["protocolVersion"].is_string() ||
        !params.contains("clientInfo") || !params["clientInfo"].is_object() ||
        !params.contains("capabilities") || !params["capabilities"].is_object())
      return error(-32602, "Invalid initialize parameters");
    reply["result"] = {{"protocolVersion", "2025-11-25"}, {"capabilities", {{"tools", empty}}},
                       {"serverInfo", {{"name", "kodi-xbox"}, {"version", "0.1"}}}};
  }
  else if (method == "ping")
    reply["result"] = empty;
  else if (method == "tools/list")
  {
    Json tool = {{"name", "dashboard_status"},
                 {"description", "Read Kodi window, player and volume state, Kodi and Xbox uptime, physical memory and live FTP activity."},
                 {"inputSchema", {{"type", "object"}, {"properties", empty}, {"additionalProperties", false}}},
                 {"annotations", {{"readOnlyHint", true}}}};
    tool["name"] = "dashboard";
    Json action = {{"type", "string"}, {"enum", {"status"}}};
    tool["inputSchema"]["properties"]["action"] = action;
    tool["inputSchema"]["required"] = {"action"};
    action["enum"] = {"filters", "filter_values", "search", "details", "show_results", "focus"};
    Json properties = {{"action", action},
      {"filters", {{"type", "object"}, {"description", "Field names from filters; each value is an array of alternatives. Use null for unknown metadata."},
                   {"additionalProperties", {{"type", "array"}, {"items", {{"type", {"string", "null"}}}}}}}},
      {"field", {{"type", "string"}, {"description", "Field for filter_values; counts predict toggling each choice."}}},
      {"game_id", {{"type", "string"}, {"description", "ID from search for details or focus. Focus selects a cover on the current results wall."}}},
      {"sort", {{"type", "string"}, {"enum", {"play_count", "last_played"}},
                {"description", "Search only. Most launches or most recently launched first."}}},
      {"offset", {{"type", "integer"}, {"minimum", 0}}},
      {"limit", {{"type", "integer"}, {"minimum", 1}, {"maximum", 50}}}};
    Json games = {{"name", "games"}, {"description", "Search the Xbox Games library, refine filters, show results on the TV or focus a cover."},
      {"inputSchema", {{"type", "object"}, {"properties", properties}, {"required", {"action"}}, {"additionalProperties", false}}}};
    Json screenshot = {{"name", "screenshot"}, {"description", "Capture the current Kodi screen on the Xbox and return it as a JPEG image."},
      {"inputSchema", {{"type", "object"}, {"properties", empty}, {"additionalProperties", false}}},
      {"annotations", {{"readOnlyHint", true}}}};
    reply["result"] = {{"tools", Json::array({games, tool, screenshot})}};
  }
  else if (method == "tools/call")
  {
    auto args = params.value("arguments", empty);
    auto name = params.value("name", std::string{});
    Json status;
    try
    {
      if (!args.is_object()) throw -32602;
      if (name == "screenshot" && args.empty())
      {
        reply["result"] = {{"content", Json::array({Screenshot()})}};
        return reply.dump();
      }
      if (name == "games") status = Methods("Xbox.Games", args);
      else if ((name == "dashboard_status" && args.empty()) ||
               (name == "dashboard" && args == Json{{"action", "status"}}))
        status = Methods("Xbox.GetDashboardStatus", empty);
      else throw -32602;
    }
    catch (int) { return error(-32602, "Unknown tool or invalid arguments"); }
    catch (const Json::exception&) { return error(-32602, "Invalid tool arguments"); }
    catch (const std::runtime_error& e)
    {
      reply["result"] = {{"isError", true}, {"content", Json::array({{{"type", "text"}, {"text", e.what()}}})}};
      return reply.dump();
    }
    reply["result"] = {{"structuredContent", status},
                       {"content", Json::array({{{"type", "text"}, {"text", status.dump()}}})}};
  }
  else
    return error(-32601, "Method not found");
  return reply.dump();
}

std::string Dispatch(const std::string& body)
{
  auto request = Json::parse(body, nullptr, false);
  if (request.is_discarded())
    return R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"Parse error"}})";
  if (!request.is_array() || request.empty())
    return Call(request).dump();
  Json replies = Json::array();
  for (const auto& call : request)
    replies.push_back(Call(call));
  return replies.dump();
}

std::string Artwork(const std::string& token)
{
  auto split = token.find('-');
  if (split == 0 || split > 9 ||
      token.substr(0, split).find_first_not_of("0123456789") != token.npos)
    return {};
  auto kind = token.substr(split + 1);
  if (kind != "poster" && kind != "thumb" && kind != "fanart")
    return {};
  CVideoDatabase db;
  if (!db.Open())
    return {};
  auto image = db.GetArtForItem(std::stoi(token.substr(0, split)), "movie", kind);
  if (image.empty())
    return {};
  bool needsRecaching;
  auto cached = CServiceBroker::GetTextureCache()->CheckCachedImage(image, needsRecaching);
  return cached.empty() ? CServiceBroker::GetTextureCache()->CacheImage(image) : cached;
}
} // namespace kodi::web
