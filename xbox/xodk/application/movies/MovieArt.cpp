// SPDX-License-Identifier: GPL-2.0-or-later
#include "FileItem.h"
#include "GUIInfoManager.h"
#include "GUIUserMessages.h"
#include "ServiceBroker.h"
#include "TextureCache.h"
#include "URL.h"
#include "Util.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogOK.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogSelect.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIKeyboardFactory.h"
#include "guilib/GUIWindowManager.h"
#include "guilib/JpegIO.h"
#include "guilib/TextureFormats.h"
#include "guilib/guiinfo/GUIInfoProviders.h"
#include "guilib/guiinfo/LibraryGUIInfo.h"
#include "settings/MediaSourceSettings.h"
#include "storage/MediaManager.h"
#include "threads/Event.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"
#include "video/VideoDatabase.h"
#include "video/VideoInfoTag.h"

#include <src/webp/decode.h>

#include <future>
#include <optional>

#include <nlohmann/json.hpp>
#include <xodk/network/tls.hpp>

namespace
{
using namespace XFILE;
namespace tls = xodk::network::tls;
using Json = nlohmann::json;
constexpr char heading[] = "Find movie artwork";
constexpr char provider[] = "https://v3-cinemeta.strem.io";
constexpr char posterDir[] = "special://profile/MoviePosters/";
struct Movie
{
  int id;
  std::string path, title, year, imdb;
};
struct Cancelled
{
};
struct Candidate
{
  std::string id, title, year;
};
bool ImdbId(const std::string& id)
{
  return id.starts_with("tt") && id.size() >= 9 && id.size() <= 14 &&
         id.find_first_not_of("0123456789", 2) == std::string::npos;
}
template<class F>
auto Busy(const std::string& label, F work)
{
  CEvent done;
  auto future = std::async(std::launch::async,
                           [&]
                           {
                             struct Signal
                             {
                               CEvent& event;
                               ~Signal() { event.Set(); }
                             } signal{done};
                             return work();
                           });
  auto* progress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
      WINDOW_DIALOG_PROGRESS);
  if (progress && !done.Wait(std::chrono::milliseconds(150)))
  {
    progress->SetHeading(heading);
    progress->SetText(label);
    progress->SetCanCancel(true);
    progress->Open();
    while (!done.Wait(std::chrono::milliseconds(16)) && !progress->IsCanceled())
      progress->Progress();
    const bool cancelled = progress->IsCanceled();
    progress->Close();
    if (cancelled)
      throw Cancelled{};
  }
  return future.get();
}
int Choose(const std::string& title, const std::vector<std::string>& labels)
{
  auto* dialog = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogSelect>(
      WINDOW_DIALOG_SELECT);
  if (!dialog)
    throw Cancelled{};
  dialog->Reset();
  dialog->SetHeading(title);
  for (const auto& label : labels)
    dialog->Add(label);
  dialog->Open();
  if (dialog->GetSelectedItem() < 0)
    throw Cancelled{};
  return dialog->GetSelectedItem();
}
class Catalog
{
public:
  Catalog()
  {
    auto rc = tls::LoadCertificateAuthorities(authorities, "Q:\\ca_bundle.pem");
    if (rc == tls::Result::FILE_UNREADABLE)
      rc = tls::LoadCertificateAuthorities(authorities, tls::DISC_CA_BUNDLE_PATH);
    if (rc != tls::Result::SUCCESS)
      throw std::runtime_error("The Xbox installation is missing its trusted certificate bundle.");
  }
  std::string Get(const std::string& url, size_t limit, bool image = false)
  {
    tls::ClientSettings settings;
    settings.authorities = &authorities;
    settings.timeout = std::chrono::seconds(15);
    tls::HttpResponse response{};
    const tls::HttpHeader accept[] = {{"Accept", image ? "image/jpeg" : "application/json"}};
    tls::HttpRequestOptions options{};
    options.headers = accept;
    auto rc = tls::HttpsGet(url.c_str(), settings, options, &response, limit);
    if (rc != tls::Result::SUCCESS)
      throw std::runtime_error(tls::DescribeResult(rc));
    if (response.status != 200)
      throw std::runtime_error(fmt::format("The movie service returned HTTP {}.", response.status));
    return std::move(response.body);
  }
  std::vector<Candidate> Search(const std::string& title)
  {
    auto json = Json::parse(
        Get(std::string(provider) + "/catalog/movie/top/search=" + CURL::Encode(title) + ".json",
            512 * 1024));
    std::vector<Candidate> results;
    for (const auto& m : json.at("metas"))
      if (m.value("type", "") == "movie" && ImdbId(m.value("id", "")) && m.contains("name") &&
          m["name"].is_string())
        results.push_back({m["id"], m["name"],
                           (m.contains("releaseInfo") && m["releaseInfo"].is_string()
                                ? m["releaseInfo"].get<std::string>()
                                : "")});
    return results;
  }

private:
  tls::CertificateAuthorities authorities;
};

std::optional<Candidate> Match(Catalog& catalog, const Movie& m)
{
  if (ImdbId(m.imdb))
    return Candidate{m.imdb, m.title, m.year};
  std::string query = m.title;
  for (;;)
  {
    const auto found = Busy("Looking up " + query, [&] { return catalog.Search(query); });
    std::vector<Candidate> exact;
    for (const auto& c : found)
      if (StringUtils::EqualsNoCase(c.title, m.title) && (m.year.empty() || c.year == m.year))
        exact.push_back(c);
    if (exact.size() == 1)
      return exact.front();
    std::vector<std::string> labels;
    for (const auto& c : found)
      labels.push_back(c.title + (c.year.empty() ? "" : " (" + c.year + ")"));
    labels.push_back("Search with a different title");
    labels.push_back("Skip this movie");
    const unsigned i = Choose("Match " + m.title, labels);
    if (i < found.size())
      return found[i];
    if (i > found.size() ||
        !CGUIKeyboardFactory::ShowAndGetInput(query, CVariant("Movie title"), false))
      return {};
  }
}

std::string SavePoster(Catalog& catalog, const Candidate& c, const Json& meta)
{
  const auto file = URIUtils::AddFileToFolder(posterDir, c.id + ".jpg");
  if (CFile::Exists(file))
    return file;
  const auto url = meta.value("poster", "");
  if (!url.starts_with("https://"))
    return {};
  auto bytes = catalog.Get(url, 3 * 1024 * 1024, true);
  CDirectory::Create(posterDir);
  const auto temp = file + ".part";
  auto* data = reinterpret_cast<unsigned char*>(bytes.data());
  int width = 0, height = 0;
  bool saved = false;
  if (WebPGetInfo(data, bytes.size(), &width, &height))
  {
    if (width <= 0 || height <= 0 || width > 1536 || height > 2048)
      throw std::runtime_error("The movie poster is too large.");
    std::vector<unsigned char> rgb(width * height * 3);
    if (!WebPDecodeRGBInto(data, bytes.size(), rgb.data(), rgb.size(), width * 3))
      throw std::runtime_error("Could not decode the WebP poster.");
    saved = CJpegIO::CreateThumbnailFromSurface(rgb.data(), width, height, XB_FMT_RGB8, width * 3, temp);
  }
  else
  {
    CJpegIO jpeg;
    if (!jpeg.LoadImageFromMemory(data, bytes.size(), 500, 750) ||
        !jpeg.Width() || !jpeg.Height() || jpeg.Width() > 1536 || jpeg.Height() > 2048)
      throw std::runtime_error("The provider returned an unreadable poster.");
    std::vector<unsigned char> pixels(jpeg.Width() * jpeg.Height() * 4);
    if (!jpeg.Decode(pixels.data(), jpeg.Width(), jpeg.Height(), jpeg.Width() * 4, XB_FMT_A8R8G8B8))
      throw std::runtime_error("The poster could not be decoded.");
    CFile output;
    if (!output.OpenForWrite(temp, true))
      throw std::runtime_error("Could not open the poster folder.");
    saved = output.Write(bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size());
  }
  if (!saved || !CFile::Rename(temp, file))
  {
    CFile::Delete(temp);
    throw std::runtime_error("Could not save the poster on the Xbox.");
  }
  return file;
}

void CollectFolder(const std::string& folder, std::vector<Movie>& movies)
{
  std::vector<std::string> pending{folder};
  while (!pending.empty())
  {
    auto path = pending.back();
    pending.pop_back();
    CFileItemList list;
    if (!CDirectory::GetDirectory(path, list, ".avi|.mp4|.mpg|.mpeg|.strm", DIR_FLAG_NO_FILE_DIRS))
      throw std::runtime_error("Could not read the selected movie folder.");
    for (const auto& item : list)
    {
      if (item->IsParentFolder())
        continue;
      if (item->m_bIsFolder)
      {
        pending.push_back(item->GetPath());
        continue;
      }
      std::string title, titleYear, year, type, identifier;
      auto filename = URIUtils::GetFileName(item->GetPath());
      CUtil::CleanString(filename, title, titleYear, year, true);
      CUtil::GetFilenameIdentifier(filename, type, identifier);
      movies.push_back({-1, item->GetPath(), title, year, type == "imdb" ? identifier : ""});
    }
  }
}
std::string LocalPoster(const std::string& path)
{
  CFileItem item(path, false);
  for (const auto* name : {"poster.jpg", "poster.png"})
  {
    auto poster = item.FindLocalArt(name, false);
    if (!poster.empty())
      return poster;
  }
  // A short-name poster can only be confidently attributed in a single-movie folder.
  for (const auto* name : {"poster.jpg", "poster.png"})
  {
    auto poster = item.FindLocalArt(name, true);
    if (poster.empty())
      continue;
    CFileItemList siblings;
    if (CDirectory::GetDirectory(URIUtils::GetDirectory(path), siblings,
                                 ".avi|.mp4|.mpg|.mpeg|.strm", DIR_FLAG_NO_FILE_DIRS) &&
        std::count_if(siblings.begin(), siblings.end(),
                      [](const auto& f) { return !f->m_bIsFolder; }) == 1)
      return poster;
  }
  return {};
}
bool HasPoster(CVideoDatabase& db, int id)
{
  const auto art = db.GetArtForItem(id, MediaTypeMovie, "poster");
  if (art.empty())
    return false;
  bool needsRecaching = false;
  const auto cached = CServiceBroker::GetTextureCache()->CheckCachedImage(art, needsRecaching);
  if (!cached.empty() && CFile::Exists(cached))
    return true;
  const CURL url(art);
  return !url.IsProtocol("http") && !url.IsProtocol("https") && CFile::Exists(art);
}

void Refresh()
{
  CUtil::DeleteVideoDatabaseDirectoryCache();
  auto* gui = CServiceBroker::GetGUI();
  gui->GetInfoManager().GetInfoProviders().GetLibraryInfoProvider().ResetLibraryBools();
  CGUIMessage update(GUI_MSG_NOTIFY_ALL, 0, 0, GUI_MSG_UPDATE, 0);
  gui->GetWindowManager().SendThreadMessage(update);
}
} // namespace

int ScanXboxMovieArt(const std::vector<std::string>&)
{
  unsigned saved = 0, skipped = 0;
  std::string message;
  try
  {
    CVideoDatabase db;
    if (!db.Open())
      throw std::runtime_error("Could not open the movie library.");
    std::vector<Movie> movies;
    CFileItemList list;
    if (!db.GetMoviesByWhere("videodb://movies/titles/", {}, list))
      throw std::runtime_error("Could not read the movie library.");
    for (const auto& item : list)
    {
      const auto* tag = item->GetVideoInfoTag();
      if (!tag || HasPoster(db, tag->m_iDbId))
        continue;
      std::string title, both, year;
      CUtil::CleanString(tag->m_strTitle, title, both, year, false);
      if (tag->GetYear() > 0)
        year = std::to_string(tag->GetYear());
      movies.push_back({tag->m_iDbId, tag->m_strFileNameAndPath, title.empty() ? tag->m_strTitle : title, year,
                        tag->GetUniqueID("imdb")});
    }
    std::vector<std::string> options;
    if (!movies.empty())
      options.push_back(fmt::format("Find {} missing posters", movies.size()));
    options.push_back("Scan a movie folder");
    int option =
        list.IsEmpty()
            ? 0
            : Choose(movies.empty() ? "All library posters are present" : heading, options);
    if (movies.empty() || option == 1)
    {
      VECSOURCES shares;
      if (auto* sources = CMediaSourceSettings::GetInstance().GetSources("video"))
        shares = *sources;
      CServiceBroker::GetMediaManager().GetLocalDrives(shares, false);
      std::string folder;
      if (!CGUIDialogFileBrowser::ShowAndGetDirectory(shares, "Choose your movie folder", folder))
        return 0;
      movies = Busy("Reading movie files",
                    [&]
                    {
                      std::vector<Movie> found;
                      CollectFolder(folder, found);
                      return found;
                    });
    }
    std::unique_ptr<Catalog> catalog;
    for (const Movie& movie : movies)
    {
      CVideoInfoTag tag;
      bool exists = db.GetMovieInfo(movie.path, tag, movie.id);
      if (exists && HasPoster(db, tag.m_iDbId))
        continue;
      auto poster = LocalPoster(movie.path);
      if (!exists)
      {
        tag.m_strFileNameAndPath = movie.path;
        tag.m_strTitle = movie.title;
      }
      Movie lookup = movie;
      if (exists && ImdbId(tag.GetUniqueID("imdb")))
        lookup.imdb = tag.GetUniqueID("imdb");
      std::set<std::string> changed{"art.altered"};
      if (poster.empty())
      {
        if (!catalog)
          catalog = Busy("Connecting to Cinemeta", [] { return std::make_unique<Catalog>(); });
        auto match = Match(*catalog, lookup);
        if (!match)
        {
          ++skipped;
          continue;
        }
        Json meta;
        poster = Busy("Getting the poster for " + match->title,
                      [&]
                      {
                        meta = Json::parse(catalog->Get(std::string(provider) + "/meta/movie/" +
                                                            match->id + ".json",
                                                        1024 * 1024))
                                   .at("meta");
                        if (meta.value("id", "") != match->id)
                          throw std::runtime_error("The provider returned a different movie.");
                        return SavePoster(*catalog, *match, meta);
                      });
        if (poster.empty())
        {
          ++skipped;
          continue;
        }
        if (tag.m_strPlot.empty())
          tag.m_strPlot = meta.value("description", "");
        if (!exists)
          tag.m_strTitle = meta.value("name", movie.title);
        const auto year = meta.value("releaseInfo", match->year);
        if (tag.GetYear() <= 0 && year.size() == 4 && StringUtils::IsNaturalNumber(year))
          tag.SetYear(std::atoi(year.c_str()));
        if (tag.GetUniqueID("imdb").empty())
        {
          tag.SetUniqueID(match->id, "imdb", tag.GetUniqueIDs().empty());
          changed.insert("uniqueid");
        }
        if (tag.m_genre.empty() && meta.contains("genres") && meta["genres"].is_array())
        {
          tag.m_genre = meta["genres"].get<std::vector<std::string>>();
          changed.insert("genre");
        }
      }
      if ((exists ? db.UpdateDetailsForMovie(tag.m_iDbId, tag, {{"poster", poster}}, changed)
                  : db.SetDetailsForMovie(tag, {{"poster", poster}})) < 0)
        throw std::runtime_error("Could not update the movie library.");
      ++saved;
    }
  }
  catch (const Cancelled&)
  {
    message = "Scan stopped. ";
  }
  catch (const std::exception& e)
  {
    message = std::string(e.what()) + "[CR]";
  }
  if (saved)
    Refresh();
  CGUIDialogOK::ShowAndGetInput(
      heading, message + fmt::format("{} posters added. {} movies skipped.", saved, skipped));
  auto& windows = CServiceBroker::GetGUI()->GetWindowManager();
  if (saved && windows.GetActiveWindow() == WINDOW_HOME)
  {
    windows.ActivateWindow(WINDOW_VIDEO_NAV, "videodb://movies/titles/");
    CGUIMessage wall(GUI_MSG_CHANGE_VIEW_MODE, WINDOW_VIDEO_NAV, 0, 500);
    windows.SendMessage(wall);
  }
  return 0;
}
