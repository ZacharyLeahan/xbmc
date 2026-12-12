// SPDX-License-Identifier: GPL-2.0-or-later
#include "NativePorts.h"

#include "../ftp/ftp_server.hpp"
#include "../web/QRCode.h"
#include "BundledCatalog.h"
#include "Catalog.h"
#include "FileItem.h"
#include "ServiceBroker.h"
#include "URL.h"
#include "dialogs/GUIDialogFileBrowser.h"
#include "dialogs/GUIDialogProgress.h"
#include "dialogs/GUIDialogTextViewer.h"
#include "dialogs/GUIDialogYesNo.h"
#include "filesystem/Directory.h"
#include "filesystem/File.h"
#include "filesystem/SpecialProtocol.h"
#include "guilib/GUIComponent.h"
#include "guilib/GUIWindowManager.h"
#include "messaging/helpers/DialogOKHelper.h"
#include "runtime/kernel/kernel.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "storage/MediaManager.h"
#include "utils/MemUtils.h"
#include "utils/StringUtils.h"
#include "utils/URIUtils.h"

#include "platform/xbox/XodkTitle.h"
#include "platform/xbox/filesystem/XboxGameLibrary.h"

#include <atomic>
#include <future>
#include <mutex>
#include <optional>

#include <nlohmann/json.hpp>
#include <windows.h>
#include <xodk/console/storage.hpp>
#include <xodk/network/tls.hpp>
#include <xodk/runtime/files/zip.hpp>

namespace KODI::Xbox::NativePorts
{
namespace
{
using XFILE::CFile;
namespace tls = xodk::network::tls;
namespace hash = xodk::crypto::hash;
using namespace std::chrono_literals;
using KODI::MESSAGING::HELPERS::ShowOKDialogText;

std::string LocalPath(const std::string& indexed)
{
  auto path = CSpecialProtocol::TranslatePath(indexed);
  if (URIUtils::IsProtocol(path, "file"))
  {
    CURL url(path);
    auto host = url.GetHostName();
    path = host.empty() ? url.GetFileName()
                        : host + (host.size() == 1 ? ":/" : "/") + url.GetFileName();
    if (path.size() > 3 && path[0] == '/' && path[2] == ':')
      path.erase(0, 1);
  }
  StringUtils::Replace(path, '/', '\\');
  if (path.size() < 4 || path.size() >= MAX_PATH || path[1] != ':' || path[2] != '\\' ||
      path.find_first_of("\r\n") != std::string::npos)
    return {};
  if (strchr("CcEeFfGg", path[0]))
    return path;
  // Q: and D: may refer to Kodi's install directory only during this title.
  auto device = xodk::console::storage::GetDriveTarget(path[0]);
  if (device.empty())
    return {};
  device = URIUtils::AddFileToFolder(device, path.substr(3));
  StringUtils::Replace(device, '/', '\\');
  for (char drive : {'C', 'E', 'F', 'G'})
  {
    auto root = xodk::console::storage::GetDriveTarget(drive);
    if (root.empty())
      continue;
    if (root.back() != '\\')
      root += '\\';
    if (StringUtils::StartsWithNoCase(device, root))
      return std::string(1, drive) + ":\\" + device.substr(root.size());
  }
  return {};
}

bool RomMatches(const Release& r, const std::string& path, bool fresh)
{
  struct __stat64 st{};
  if (path.empty() || !URIUtils::HasExtension(path, r.romExtension) || CFile::Stat(path, &st) ||
      st.st_size != r.romSize)
    return false;
  CFile input;
  uint8_t header[64];
  if (!input.Open(path) || input.Read(header, sizeof(header)) != sizeof(header) ||
      memcmp(header, "\x80\x37\x12\x40", 4) != 0 ||
      StringUtils::ToHexadecimal(std::string(reinterpret_cast<char*>(header + 16), 4)) !=
          r.cartridgeCrc)
    return false;
  const auto stamp = fmt::format("{}|{}|{}|{}", path, st.st_size, st.st_mtime, r.romSha1);
  const auto key = hash::FormatDigestHex(hash::HashBytesSHA256(stamp));
  const auto cache = "special://temp/port-" + key.substr(0, 32);
  char hit;
  CFile cached;
  if (!fresh && st.st_mtime && cached.Open(cache) && cached.Read(&hit, 1) == 1)
    return hit == '1';
  cached.Close();
  alignas(4) uint8_t state[116], digest[20];
  XcSHAInit(state);
  XcSHAUpdate(state, header, sizeof(header));
  std::vector<uint8_t> buffer(64 * 1024);
  int64_t total = sizeof(header);
  ssize_t n;
  while ((n = input.Read(buffer.data(), buffer.size())) > 0)
  {
    XcSHAUpdate(state, buffer.data(), n);
    total += n;
  }
  if (n < 0 || total != st.st_size)
    return false;
  XcSHAFinal(state, digest);
  const bool ok = StringUtils::ToHexadecimal(
                      std::string(reinterpret_cast<char*>(digest), sizeof(digest))) == r.romSha1;
  if (st.st_mtime && cached.OpenForWrite(cache, true))
    cached.Write(ok ? "1" : "0", 1);
  return ok;
}

constexpr size_t catalogLimit = 32 * 1024;
constexpr char catalogCache[] = "special://profile/native-releases.json";
constexpr char catalogUrl[] =
    "https://raw.githubusercontent.com/ZacharyLeahan/xbmc-nxdk/"
    "refs/heads/codex/omega-original-xbox/xbox/xodk/application/nativeports/releases.json";
struct Catalog
{
  int revision;
  std::vector<Release> games;
};
Catalog ParseCatalog(const std::string& body)
{
  const auto doc = nlohmann::json::parse(body);
  Catalog out{doc.at("revision").get<int>(), {}};
  if (doc.at("schema") != 1 || out.revision < 1)
    throw std::runtime_error("Unsupported game catalog.");
  for (auto r : catalogV1)
  {
    const auto& release = doc.at("releases").at(r.id);
    r.tag = release.at("tag").get<std::string>();
    r.asset = release.at("asset").get<std::string>();
    r.zipSha256 = release.at("sha256").get<std::string>();
    r.launcherSha256 = release.at("xbe_sha256").get<std::string>();
    auto size = release.at("bytes").get<int64_t>();
    auto safe = [](const std::string& value)
    {
      return !value.empty() && value.size() <= 128 && value.front() != '.' &&
             value.find_first_not_of(
                 "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-") ==
                 std::string::npos;
    };
    auto digest = [](const std::string& value)
    {
      return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string::npos;
    };
    if (!safe(r.tag) || !safe(r.asset) || !digest(r.zipSha256) || !digest(r.launcherSha256) ||
        size <= 0 || size > 512 * 1024 * 1024)
      throw std::runtime_error("Invalid release in game catalog.");
    r.notes = release.value("notes", std::string{});
    if (r.packageRoot)
    {
      r.archiveRoot = release.value("archive_root", std::string(r.packageRoot));
      if (!safe(r.archiveRoot) || r.archiveRoot.size() > 42)
        throw std::runtime_error("Invalid package directory in game catalog.");
    }
    r.zipSize = static_cast<unsigned>(size);
    out.games.push_back(std::move(r));
  }
  return out;
}
std::string ReadSmall(const std::string& path, size_t limit)
{
  CFile f;
  if (!f.Open(path) || f.GetLength() <= 0 || f.GetLength() > static_cast<int64_t>(limit))
    return {};
  std::string data(static_cast<size_t>(f.GetLength()), '\0');
  return f.Read(data.data(), data.size()) == static_cast<ssize_t>(data.size()) ? data
                                                                               : std::string{};
}
std::mutex catalogMutex;
std::string loadedFrom;
Catalog current;
Catalog Releases()
{
  std::lock_guard<std::mutex> guard(catalogMutex);
  auto path = CSpecialProtocol::TranslatePath(catalogCache);
  if (path != loadedFrom || current.games.empty())
  {
    current = ParseCatalog(bundledCatalog);
    auto stored = ReadSmall(path, catalogLimit);
    if (!stored.empty())
      try
      {
        auto cached = ParseCatalog(stored);
        if (cached.revision >= current.revision)
          current = std::move(cached);
      }
      catch (const std::exception&)
      { /* Fall back to the bundled catalog. */
      }
    loadedFrom = path;
  }
  return current;
}
// Keep an existing installation on its volume. For a first install prefer an
// expansion partition with room for both the verified archive and its files.
void SelectVolume(Release& r)
{
  if (!r.packageRoot)
    return;
  const auto suffix = r.installDir.substr(1);
  std::string best;
  uint64_t most = 0;
  for (char letter : {'F', 'G', 'E'})
  {
    auto root = std::string(1, letter) + ":\\";
    auto folder = letter + suffix;
    if (CFile::Exists(folder + "\\active.sha"))
    {
      r.installDir = folder;
      return;
    }
    auto space = xodk::console::storage::GetDriveSpace(root.c_str());
    if (space && space->freeBytes > most)
    {
      best = folder;
      most = space->freeBytes;
    }
  }
  if (!best.empty())
    r.installDir = best;
}
std::optional<Release> Selected(const CFileItem& tile)
{
  if (tile.HasProperty("native.title"))
    for (auto& r : Releases().games)
      if (r.title == tile.GetProperty("native.title").asString())
      {
        SelectVolume(r);
        return r;
      }
  return {};
}
std::string InstalledFile(const Release& r, const char* name)
{
  return URIUtils::AddFileToFolder(r.installDir, name);
}
bool LauncherMatches(const Release& r, const std::string& path)
{
  hash::SHA256Digest digest;
  return hash::HashFileSHA256(path.c_str(), &digest) == hash::Result::SUCCESS &&
         hash::FormatDigestHex(digest) == r.launcherSha256;
}
bool IsXbe(const std::string& path)
{
  CFile f;
  char magic[4];
  return f.Open(path) && f.GetLength() >= 0x178 && f.Read(magic, 4) == 4 &&
         !memcmp(magic, "XBEH", 4);
}
// The SDK's C rename removes an existing destination first. Request FATX replacement
// in one kernel call so the old file survives failure and readers see complete data.
bool Replace(const std::string& staged, const std::string& destination)
{
  HANDLE file =
      CreateFileA(staged.c_str(), DELETE | SYNCHRONIZE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return false;
  FILE_RENAME_INFORMATION info{};
  info.ReplaceIfExists = TRUE;
  info.RootDirectory = ObDosDevicesDirectory();
  RtlInitAnsiString(&info.FileName, destination.c_str());
  IO_STATUS_BLOCK status{};
  bool ok =
      NT_SUCCESS(NtSetInformationFile(file, &status, &info, sizeof(info), FileRenameInformation));
  CloseHandle(file);
  return ok;
}
struct Temporary
{
  std::string path;
  ~Temporary() { CFile::Delete(path); }
};
std::string ActiveHash(const Release& r)
{
  auto digest = ReadSmall(InstalledFile(r, "active.sha"), 64);
  return digest.size() == 64 && digest.find_first_not_of("0123456789abcdef") == std::string::npos
             ? digest
             : "";
}
std::string VersionFolder(const Release& r, const std::string& digest)
{
  return InstalledFile(r, ("v-" + digest.substr(0, 32)).c_str());
}
std::string ManagedLauncher(const Release& r, const std::string& digest)
{
  if (!r.packageRoot)
    return InstalledFile(r, r.launcher);
  if (digest.empty())
    return {};
  return VersionFolder(r, digest) + "\\" + r.packageRoot + "\\" + r.launcher;
}
bool WriteAtomic(const std::string& dest, const std::string& data)
{
  Temporary temp{dest + ".tmp"};
  FILE* f = fopen(temp.path.c_str(), "wb");
  if (!f)
    return false;
  const bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
  return fclose(f) == 0 && ok && Replace(temp.path, dest);
}
std::string Playable(const Release& r, const CFileItem& tile)
{
  auto managed = ManagedLauncher(r, r.packageRoot ? ActiveHash(r) : "");
  if (!managed.empty() && IsXbe(managed))
    return managed;
  const auto external = tile.GetProperty("native.external").asString();
  return !external.empty() && IsXbe(external) ? external : std::string{};
}
bool Compatible(const Release& r)
{
  if (!r.minimumMiB)
    return true;
  KODI::MEMORY::MemoryStatus memory{};
  KODI::MEMORY::GetMemoryStatus(&memory);
  return memory.totalPhys >= r.minimumMiB * 1024ull * 1024;
}
bool NeedsUpdate(const Release& r, const CFileItem& tile)
{
  auto active = ActiveHash(r);
  if (!active.empty())
    return active != r.zipSha256;
  return !r.packageRoot && IsXbe(InstalledFile(r, r.launcher)) &&
         !LauncherMatches(r, InstalledFile(r, r.launcher));
}
// Neverball stores settings and player progress beside its shipped data. Copy
// these into the new slot before changing the active receipt.
void CarryPlayerFiles(const Release& r, const std::string& previous, const std::string& next)
{
  if (previous.empty() || (r.userFiles.empty() && r.userDirectories.empty()))
    return;
  const auto source = URIUtils::AddFileToFolder(URIUtils::GetDirectory(previous), r.dataFolder);
  const auto target = URIUtils::AddFileToFolder(next, r.dataFolder);
  auto copy = [&](const std::string& relative)
  {
    const auto from = URIUtils::AddFileToFolder(source, relative);
    const auto to = URIUtils::AddFileToFolder(target, relative);
    if (!CFile::Copy(from, to))
      throw std::runtime_error("Could not carry your game data into the update.");
  };
  for (const auto& file : r.userFiles)
    if (CFile::Exists(URIUtils::AddFileToFolder(source, file)))
      copy(file);
  for (const auto& directory : r.userDirectories)
  {
    const auto from = URIUtils::AddFileToFolder(source, directory);
    if (!XFILE::CDirectory::Exists(from))
      continue;
    CFileItemList files;
    const auto to = URIUtils::AddFileToFolder(target, directory);
    if (!XFILE::CDirectory::GetDirectory(from, files, "", XFILE::DIR_FLAG_NO_FILE_DIRS) ||
        (!XFILE::CDirectory::Exists(to) && !XFILE::CDirectory::Create(to)))
      throw std::runtime_error("Could not read or prepare your game data.");
    for (const auto& file : files)
      if (!file->m_bIsFolder)
        copy(URIUtils::AddFileToFolder(directory, URIUtils::GetFileName(file->GetPath())));
  }
}
bool Install(const Release& r, const std::string& previous)
{
  auto space = xodk::console::storage::GetDriveSpace(r.installDir.substr(0, 3).c_str());
  if (!space || space->freeBytes < r.zipSize)
    throw std::runtime_error(fmt::format("There is too little free space on {} for the download.",
                                         r.installDir.substr(0, 2)));
  if (!XFILE::CDirectory::Create(r.installDir) && !XFILE::CDirectory::Exists(r.installDir))
    throw std::runtime_error("Could not create the native port folder.");
  Temporary zip{InstalledFile(r, "release.zip")}, staged{InstalledFile(r, "launcher.tmp")};
  const auto url =
      fmt::format("https://github.com/{}/releases/download/{}/{}", r.repository, r.tag, r.asset);
  std::atomic<bool> cancel{false};
  std::atomic<unsigned> percent{0};
  auto worker = std::async(
      std::launch::async,
      [&]
      {
        tls::CertificateAuthorities ca;
        auto result = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
        if (result == tls::Result::FILE_UNREADABLE)
          result = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
        if (result != tls::Result::SUCCESS)
          return result;
        tls::ClientSettings settings;
        settings.authorities = &ca;
        settings.timeout = 15s;
        hash::SHA256Digest expected;
        if (!hash::ParseDigestHex(r.zipSha256, &expected))
          return tls::Result::CHECKSUM_MISMATCH;
        tls::DownloadSettings download{};
        download.expectedSHA256 = &expected;
        download.reportProgress = [&](uint64_t count, uint64_t)
        {
          percent = static_cast<unsigned>(count * 100 / r.zipSize);
          return !cancel && count <= r.zipSize;
        };
        return tls::DownloadFileOverHttps(url.c_str(), settings, download, zip.path.c_str());
      });
  auto* progress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
      WINDOW_DIALOG_PROGRESS);
  if (progress)
  {
    progress->SetHeading(r.title);
    progress->ShowProgressBar(true);
    progress->SetText("Downloading and verifying the release");
    progress->SetCanCancel(true);
    progress->Open();
  }
  while (worker.wait_for(16ms) != std::future_status::ready)
    if (progress)
    {
      progress->SetPercentage(percent);
      progress->Progress();
      if (progress->IsCanceled())
        cancel = true;
    }
  if (progress)
  {
    if (progress->IsCanceled())
      cancel = true;
    progress->Close();
  }
  auto result = worker.get();
  if (cancel)
    return false;
  if (result != tls::Result::SUCCESS)
    throw std::runtime_error(tls::DescribeResult(result));
  struct __stat64 st{};
  namespace archive = xodk::runtime::files::zip;
  archive::Reader reader;
  if (CFile::Stat(zip.path, &st) || st.st_size != r.zipSize ||
      archive::Reader::OpenFile(zip.path.c_str(), &reader) != archive::Result::SUCCESS)
    throw std::runtime_error("The verified download could not be opened as a ZIP.");
  const auto& entries = reader.ListEntries();
  if (r.packageRoot)
  {
    const std::string root = r.archiveRoot + "/";
    uint64_t required = 0;
    for (const auto& entry : entries)
      required += entry.size;
    auto free = xodk::console::storage::GetDriveSpace(r.installDir.c_str());
    if (!free || free->freeBytes < required)
      throw std::runtime_error("There is too little free space to unpack the game.");
    bool executable = false, assets = false;
    for (const auto& entry : entries)
      if (entry.path == root + r.launcher && !entry.isFolder)
        executable = true;
      else if (StringUtils::StartsWith(entry.path, root + r.dataFolder + "/"))
        assets |= !entry.isFolder;
      else if (r.includesDocumentation && (StringUtils::StartsWith(entry.path, root + "licenses/") ||
                                StringUtils::StartsWith(entry.path, root + "docs/") ||
                                entry.path == root + "README.md" || entry.path == root + "INSTALL.txt"))
        continue;
      else if (!(entry.isFolder && entry.path == root))
        throw std::runtime_error("Unexpected file in the game package.");
    if (!executable || !assets)
      throw std::runtime_error("Game package is incomplete.");
    const auto version = VersionFolder(r, r.zipSha256);
    const auto folder = InstalledFile(r, "unpacking");
    if (XFILE::CDirectory::Exists(folder) && !xodk::console::storage::DeleteTree(folder.c_str()))
      throw std::runtime_error("Could not clear the interrupted extraction.");
    if (XFILE::CDirectory::Exists(version))
    {
      if (!LauncherMatches(r, ManagedLauncher(r, r.zipSha256)) ||
          ReadSmall(version + "\\verified.sha", 64) != r.zipSha256)
        throw std::runtime_error("An existing game folder could not be verified. The active "
                                 "installation has been preserved.");
      CarryPlayerFiles(r, previous, URIUtils::AddFileToFolder(version, r.packageRoot));
      if (!WriteAtomic(InstalledFile(r, "active.sha"), r.zipSha256))
        throw std::runtime_error("Could not activate the game.");
      return true;
    }

    auto extracting =
        std::async(std::launch::async,
                   [&]
                   {
                     archive::ExtractReport report;
                     return reader.ExtractAll(
                         folder.c_str(), &report,
                         [&](const archive::Progress& p)
                         {
                           percent = p.bytesTotal
                                         ? static_cast<unsigned>(100 * p.bytesDone / p.bytesTotal)
                                         : 0;
                           return !cancel;
                         });
                   });
    if (progress)
    {
      progress->SetHeading(r.title);
      progress->SetText("Installing game files");
      progress->SetPercentage(0);
      progress->Open();
    }
    while (extracting.wait_for(16ms) != std::future_status::ready)
      if (progress)
      {
        progress->SetPercentage(percent);
        progress->Progress();
        if (progress->IsCanceled())
          cancel = true;
      }
    if (progress)
      progress->Close();
    auto result = extracting.get();
    if (!cancel && result == archive::Result::SUCCESS && r.archiveRoot != r.packageRoot &&
        !MoveFileA((folder + "\\" + r.archiveRoot).c_str(), (folder + "\\" + r.packageRoot).c_str()))
      throw std::runtime_error("Could not prepare the verified game folder.");
    if (cancel || result != archive::Result::SUCCESS ||
        !LauncherMatches(r, folder + "\\" + r.packageRoot + "\\" + r.launcher))
    {
      (void)xodk::console::storage::DeleteTree(folder.c_str());
      if (cancel)
        return false;
      throw std::runtime_error(result == archive::Result::SUCCESS
                                   ? "Game executable failed verification."
                                   : archive::DescribeResult(result));
    }
    CarryPlayerFiles(r, previous, URIUtils::AddFileToFolder(folder, r.packageRoot));
    if (!WriteAtomic(folder + "\\verified.sha", r.zipSha256) ||
        !MoveFileA(folder.c_str(), version.c_str()))
      throw std::runtime_error("Could not finish the verified installation.");
    if (!WriteAtomic(InstalledFile(r, "active.sha"), r.zipSha256))
      throw std::runtime_error("Could not activate the verified game.");
    return true;
  }
  if (entries.size() != 1 || entries.front().isFolder || entries.front().path != r.launcher)
    throw std::runtime_error("The ZIP must contain only the catalog launcher.");
  auto extraction = reader.ExtractEntry(r.launcher, staged.path.c_str());
  if (extraction != archive::Result::SUCCESS)
    throw std::runtime_error(archive::DescribeResult(extraction));
  if (!LauncherMatches(r, staged.path))
    throw std::runtime_error("The extracted launcher failed verification.");
  if (!Replace(staged.path, InstalledFile(r, r.launcher)))
    throw std::runtime_error("Could not move the verified launcher into place.");
  if (!WriteAtomic(InstalledFile(r, "active.sha"), r.zipSha256))
    throw std::runtime_error("Launcher installed but version could not be recorded.");
  return true;
}
} // namespace

void Discover(CFileItem& tile, const CFileItem& rom, const std::string& platform)
{
  for (const auto& r : catalogV1)
  {
    if (!r.romSha1 || platform != r.platform || tile.HasProperty("native.available"))
      continue;
    bool match = RomMatches(r, LocalPath(rom.GetPath()), false);
    auto title = StringUtils::ToLower(rom.GetLabel());
    const auto base =
        StringUtils::ToLower(std::string(r.title).substr(0, std::string(r.title).find(" (")));
    if (match || title == base || StringUtils::StartsWith(title, base + " (") ||
        StringUtils::EqualsNoCase(rom.GetProperty("n64.crc").asString(), r.cartridgeCrc))
    {
      tile.SetProperty("native.title", r.title);
      tile.SetProperty("native.rom", rom.GetPath());
      tile.SetProperty("native.secondary", "Port requirements");
      tile.SetProperty("native.versionlabel", r.versionLabel);
      if (match)
      {
        tile.SetProperty("native.available", true);
        RefreshStatus(tile);
      }
    }
  }
}

void RefreshStatus(CFileItem& tile)
{
  auto r = Selected(tile);
  if (!r || (r->romSha1 && !tile.HasProperty("native.available")))
    return;
  auto playable = Playable(*r, tile);
  std::string badge, availability;
  if (playable.empty())
  {
    badge = r->romSha1 ? "Xbox port available" : "Available to install";
    availability = "Available to install";
  }
  else if (NeedsUpdate(*r, tile))
    badge = availability = "Update available";
  else if (r->companion && !IsXbe(InstalledFile(*r, r->companion)))
    badge = availability = "Game build required";
  else
    availability = "Installed";
  if (r->romSha1)
  {
    const bool ready =
        !playable.empty() && (!r->companion || IsXbe(InstalledFile(*r, r->companion)));
    tile.SetProperty("native.ready", ready);
    tile.SetProperty("native.secondary", ready ? "Change version" : "Set up port");
  }
  else
  {
    tile.SetProperty("native.primary", playable.empty() ? "Install and play" : "Play");
    if (availability == "Update available" && Compatible(*r))
      tile.SetProperty("native.secondary", "Update");
    else
      tile.ClearProperty("native.secondary");
  }
  if (tile.GetProperty("native.discovery").asBoolean())
  {
    if (badge.empty()) badge = availability;
    tile.SetSpecialSort(availability == "Installed" || !Compatible(*r) ? SortSpecialOnBottom : SortSpecialNone);
  }
  if (!Compatible(*r))
  {
    badge = fmt::format("Requires {} MB Xbox", r->minimumMiB);
    tile.SetProperty("native.primary", "Requirements");
  }
  tile.SetProperty("native.unmanaged",
                   r->packageRoot && !playable.empty() && ActiveHash(*r).empty());
  tile.SetProperty("native.availability", availability);
  tile.SetProperty("native.catalogonly", r->packageRoot && playable.empty());
  tile.SetProperty("native.badge", badge);
  tile.SetLabel2(badge);
}

void AddStandalone(CFileItemList& rows, const CFileItemList& installed)
{
  for (auto& r : Releases().games)
  {
    if (!r.packageRoot)
      continue;
    // Managed slots change across volumes and upgrades. History and focus use the catalog ID.
    auto item = std::make_shared<CFileItem>(fmt::format("nativeports://games/{}", r.id), false);
    for (const auto& candidate : installed)
    {
      if (!StringUtils::EqualsNoCase(candidate->GetLabel(), r.title) &&
          !StringUtils::EqualsNoCase(candidate->GetLabel(), r.packageRoot))
        continue;
      if (ReadXboxGameTitleId(candidate->GetPath()) != r.titleId)
        continue;
      candidate->SetProperty("native.standalone", true);
      if (!item->HasProperty("native.external"))
      {
        item = std::make_shared<CFileItem>(*candidate);
        item->SetProperty("native.external", candidate->GetPath());
      }
    }
    if (!item->HasArt("icon"))
      item->SetArt("icon", "DefaultAddonGame.png");
    item->SetLabel(r.title);
    item->SetLabelPreformatted(true);
    item->SetProperty("native.title", r.title);
    item->SetProperty("native.standalone", true);
    RefreshStatus(*item);
    rows.Add(item);
  }
}

bool CheckForUpdates()
{
  try
  {
    auto request =
        std::async(std::launch::async,
                   []
                   {
                     tls::CertificateAuthorities ca;
                     auto result = tls::LoadCertificateAuthorities(ca, "Q:\\ca_bundle.pem");
                     if (result == tls::Result::FILE_UNREADABLE)
                       result = tls::LoadCertificateAuthorities(ca, tls::DISC_CA_BUNDLE_PATH);
                     if (result != tls::Result::SUCCESS)
                       throw std::runtime_error(tls::DescribeResult(result));
                     tls::ClientSettings settings;
                     settings.authorities = &ca;
                     settings.timeout = 15s;
                     tls::HttpResponse response{};
                     result = tls::HttpsGet(catalogUrl, settings, &response, catalogLimit);
                     if (result != tls::Result::SUCCESS)
                       throw std::runtime_error(tls::DescribeResult(result));
                     if (response.status != 200)
                       throw std::runtime_error(
                           fmt::format("Game catalog returned HTTP {}.", response.status));
                     return response.body;
                   });
    auto* progress = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogProgress>(
        WINDOW_DIALOG_PROGRESS);
    if (progress)
    {
      progress->SetHeading("Check for game updates");
      progress->SetText("Checking the release catalog");
      progress->SetCanCancel(false);
      progress->Open();
    }
    while (request.wait_for(16ms) != std::future_status::ready)
      if (progress)
        progress->Progress();
    if (progress)
      progress->Close();
    auto body = request.get();
    auto incoming = ParseCatalog(body);
    if (incoming.revision < Releases().revision)
      throw std::runtime_error("The published catalog is older than the installed catalog.");
    auto path = CSpecialProtocol::TranslatePath(catalogCache);
    std::lock_guard<std::mutex> guard(catalogMutex);
    if (!WriteAtomic(path, body))
      throw std::runtime_error("Could not save the game catalog.");
    current = std::move(incoming);
    loadedFrom = path;
    return true;
  }
  catch (const std::exception& e)
  {
    ShowOKDialogText("Check for game updates", std::string(e.what()));
    return false;
  }
}
// Store the choice against the catalog title, independently of ROM filenames
// and emulator-core preferences. Existing profiles default to the emulator.
bool PrefersPort(const CFileItem& tile)
{
  auto r = Selected(tile);
  return r && ReadSmall(fmt::format("special://profile/{}-version.txt", r->id), 16) == "port";
}
bool RememberVersion(const CFileItem& tile, bool port)
{
  auto r = Selected(tile);
  return r && WriteAtomic(CSpecialProtocol::TranslatePath(
                              fmt::format("special://profile/{}-version.txt", r->id)),
                          port ? "port" : "emulator");
}

std::string Activate(const CFileItem& tile, bool update)
{
  const auto r = Selected(tile);
  if (!r)
    return {};
  try
  {
    if (!Compatible(*r))
      throw std::runtime_error(fmt::format("{} requires an Xbox with {} MB RAM.", r->title, r->minimumMiB));
    const auto path = LocalPath(tile.GetProperty("native.rom").asString());
    if (r->romSha1 && !RomMatches(*r, path, true))
      throw std::runtime_error(fmt::format("Native play needs an accessible local, uncompressed, "
                                           "big-endian {} ROM for {}. Emulator play is available.",
                                           r->romExtension, r->title));
    auto launcher = Playable(*r, tile);
    bool installing = launcher.empty() || update;
    if (!installing && ActiveHash(*r) == r->zipSha256 && !LauncherMatches(*r, launcher))
      throw std::runtime_error("The installed executable failed verification.");
    std::string source;
    if (!update && r->companion && !IsXbe(InstalledFile(*r, r->companion)))
    {
      const auto dest = InstalledFile(*r, r->companion);
      for (;;)
      {
        const auto answer = CGUIDialogYesNo::ShowAndGetInput(
            "Set up port",
            fmt::format("{} Your ROM is ready. Choose your privately built {} to continue.",
                        r->description, r->companion),
            "Back", "Choose game file", "How to build it", 0, CONTROL_YES_BUTTON);
        if (answer == CGUIDialogYesNo::DIALOG_RESULT_CUSTOM)
        {
          auto* help = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogTextViewer>(
              WINDOW_DIALOG_TEXT_VIEWER);
          if (!help)
            return {};
          help->SetHeading("How to build it");
          const auto qr =
              WriteQRCode(r->instructions, fmt::format("special://temp/{}-build.png", r->id));
          const auto steps = fmt::format("{}[CR][CR]You can also copy your build directly to {}.",
                                         r->buildHelp, dest);
          help->SetText(fmt::format("{}[CR][CR]{}", steps, r->instructions));
          help->SetProperty("XboxGameCover", qr);
          help->SetProperty("XboxGameDescription", "Scan for the build guide.[CR][CR]" + steps);
          help->Open();
          help->SetProperty("XboxGameCover", "");
          help->SetProperty("XboxGameDescription", "");
          continue;
        }
        if (answer != CGUIDialogYesNo::DIALOG_RESULT_YES)
          return {};
        VECSOURCES drives;
        CServiceBroker::GetMediaManager().GetLocalDrives(drives, false);
        if (!CGUIDialogFileBrowser::ShowAndGetFile(drives, ".xbe", "Choose game file", source))
          return {};
        if (!StringUtils::EqualsNoCase(URIUtils::GetFileName(source), r->companion) ||
            !IsXbe(source))
          throw std::runtime_error(fmt::format("Choose your locally built {}.", r->companion));
        break;
      }
    }
    if (installing)
    {
      const auto message = fmt::format("Download {} ({}, {} bytes) from {}?", r->asset, r->tag,
                                       r->zipSize, r->repository);
      for (;;)
      {
        const auto answer = CGUIDialogYesNo::ShowAndGetInput(
            update ? "Update game" : (r->packageRoot ? "Install and play" : "Set up port"),
            message, "Back", "Download", "Release notes", 0, CONTROL_YES_BUTTON);
        if (answer == CGUIDialogYesNo::DIALOG_RESULT_CUSTOM)
        {
          auto* viewer = CServiceBroker::GetGUI()->GetWindowManager().GetWindow<CGUIDialogTextViewer>(WINDOW_DIALOG_TEXT_VIEWER);
          if (!viewer) return {};
          viewer->SetHeading(fmt::format("{} · {}", r->title, r->tag));
          viewer->SetText(r->notes + "\n\n" + fmt::format("https://github.com/{}/releases/tag/{}", r->repository, r->tag));
          viewer->Open();
          continue;
        }
        if (answer != CGUIDialogYesNo::DIALOG_RESULT_YES || !Install(*r, launcher))
          return {};
        break;
      }
      launcher = ManagedLauncher(*r, r->zipSha256);
      if (update)
      {
        ShowOKDialogText(r->title, "Update installed.");
        return {};
      }
    }
    if (!source.empty())
    {
      Temporary staged{InstalledFile(*r, "companion.tmp")};
      if (!CFile::Copy(source, staged.path) || !IsXbe(staged.path) ||
          !Replace(staged.path, InstalledFile(*r, r->companion)))
        throw std::runtime_error("Could not install the selected private game build.");
    }
    if ((installing || !source.empty()) && !r->packageRoot)
    {
      bool canceled = false;
      if (!CGUIDialogYesNo::ShowAndGetInput(r->title, "Your port is ready.", canceled, "Back",
                                            "Start game", 0, CONTROL_YES_BUTTON))
        return {};
    }
    if (r->romSetting)
    {
      XFILE::CDirectory::Create(URIUtils::GetDirectory(r->romSetting));
      Temporary staged{std::string(r->romSetting) + ".tmp"};
      FILE* out = fopen(staged.path.c_str(), "wb");
      if (!out)
        throw std::runtime_error("Could not create the ROM setting.");
      bool ok = fwrite(path.data(), 1, path.size(), out) == path.size();
      if (fclose(out) || !ok || !Replace(staged.path, r->romSetting))
        throw std::runtime_error("Could not save the indexed ROM path.");
    }
    return launcher;
  }
  catch (const std::exception& e)
  {
    ShowOKDialogText(r->title, std::string(e.what()));
  }
  return {};
}
// The firmware handoff ends Kodi. Drain disk transfers first, but a remote
// tunnel negotiating sign-in must not hold a local title launch on its join.
void Launch(const std::string& launcher, const std::string& indexedPath)
{
  kodi::ftp::Stop(true);
  RememberXboxGameLaunch(indexedPath);
  (void)KODI::Xbox::LaunchTitle(launcher);
  // Only a failed handoff returns. Restore the profile's FTP service.
  const auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  if (settings->GetBool("services.ftp"))
    kodi::ftp::Start(settings->GetString("services.ftpusername"),
                     settings->GetString("services.ftppassword"));
}
} // namespace KODI::Xbox::NativePorts
