/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#include "GUILargeTextureManager.h"

#include "ServiceBroker.h"
#include "TextureCache.h"
#ifdef KODI_XODK_APPLICATION
#include "messaging/ApplicationMessenger.h"
#include "peripherals/Peripherals.h"
#endif
#include "URL.h"
#include "commons/ilog.h"
#include "guilib/GUIComponent.h"
#include "guilib/Texture.h"
#include "utils/JobManager.h"
#include "utils/MemUtils.h"
#include "utils/StringUtils.h"
#include "utils/TimeUtils.h"
#include "utils/URIUtils.h"
#include "utils/log.h"
#include "windowing/GraphicContext.h"
#include "windowing/WinSystem.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <exception>
#include <mutex>

namespace
{
enum class GamePoster { None, Small, Full, Wall };

GamePoster XboxPosterType(const std::string& path)
{
  if (StringUtils::StartsWith(path, "image://gamewall@")) return GamePoster::Wall;
  if (!URIUtils::IsDOSPath(path)) return GamePoster::None;
  const auto dir = URIUtils::GetDirectory(path);
  if (URIUtils::HasExtension(path, ".tbn") && StringUtils::EqualsNoCase(URIUtils::GetFileName(path), "default.tbn"))
    return GamePoster::Small;
  if (StringUtils::EndsWithNoCase(dir, "\\nes-wall\\")) return GamePoster::Small;
  if (!URIUtils::HasExtension(path, ".jpg|.jpeg|.png")) return GamePoster::None;
  if (StringUtils::EndsWithNoCase(URIUtils::GetParentPath(dir), "\\emulator-covers\\") ||
      StringUtils::EndsWithNoCase(dir, "\\marquees\\") ||
      StringUtils::EndsWithNoCase(dir, "\\nes-covers\\") ||
      StringUtils::EndsWithNoCase(dir, "\\Media\\Cbagys3DArt\\") ||
      StringUtils::EndsWithNoCase(dir, "\\matched-covers\\") ||
      StringUtils::EndsWithNoCase(dir, "\\boxart\\"))
    return GamePoster::Full;
  if (!StringUtils::EndsWithNoCase(dir, "\\_resources\\artwork\\")) return GamePoster::None;
  auto stem = URIUtils::GetFileName(path);
  URIUtils::RemoveExtension(stem);
  if (StringUtils::EqualsNoCase(stem, "poster"))
    return GamePoster::Full;
  if (StringUtils::EqualsNoCase(stem, "poster_small"))
    return GamePoster::Small;
  return GamePoster::None;
}
}

CImageLoader::CImageLoader(const std::string& path, const bool useCache)
  : m_path(path), m_texture(nullptr)
{
  m_use_cache = useCache;
}

CImageLoader::~CImageLoader() = default;

bool CImageLoader::DoWork()
{
  bool needsChecking = false;
  std::string loadPath;

  std::string texturePath = CServiceBroker::GetGUI()->GetTextureManager().GetTexturePath(m_path);
  if (texturePath.empty())
    return false;

  // Xbox installations can supply a ready-to-display thumbnail alongside
  // their original poster. Loading it locally avoids re-encoding an entire
  // visible wall and writing duplicate thumbnails and database rows.
  const auto poster = XboxPosterType(texturePath);
  const bool smallGamePoster = poster == GamePoster::Small;
  const bool fullGamePoster = poster == GamePoster::Full;
  const bool nativeIcon = URIUtils::IsDOSPath(texturePath) && URIUtils::HasExtension(texturePath, ".xbe|.xbx");
  if (poster == GamePoster::Wall)
    loadPath = CURL(texturePath).GetHostName();
  else if (m_use_cache && !smallGamePoster && !fullGamePoster && !nativeIcon)
    loadPath = CServiceBroker::GetTextureCache()->CheckCachedImage(texturePath, needsChecking);
  else
    loadPath = texturePath;

  if (!loadPath.empty())
  {
    // direct route - load the image
    auto start = std::chrono::steady_clock::now();
    unsigned int width = CServiceBroker::GetWinSystem()->GetGfxContext().GetWidth();
    unsigned int height = CServiceBroker::GetWinSystem()->GetGfxContext().GetHeight();
    if (poster == GamePoster::Wall)
    {
      width = 128;
      height = 128;
    }
    else if (fullGamePoster)
    {
      width = 256;
      height = 384;
    }
    else if (smallGamePoster)
    {
      KODI::MEMORY::MemoryStatus memory{};
      KODI::MEMORY::GetMemoryStatus(&memory);
      if (memory.totalPhys && memory.totalPhys <= 64 * 1024 * 1024)
      {
        // A wall holds several rows in memory. libjpeg rounds its decode up
        // to a supported scale, and the Xbox renderer pads to powers of two.
        width = 80;
        height = 112;
      }
    }
    m_texture = CTexture::LoadFromFile(loadPath, width, height);

    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    if (duration.count() > 100)
      CLog::Log(LOGDEBUG, "{} - took {} ms to load {}", __FUNCTION__, duration.count(), loadPath);

    if (m_texture)
    {
      if (needsChecking)
        CServiceBroker::GetTextureCache()->BackgroundCacheImage(texturePath);

      return true;
    }

    // Fallthrough on failure:
    CLog::Log(LOGERROR, "{} - Direct texture file loading failed for {}", __FUNCTION__, loadPath);
  }

  if (!m_use_cache)
    return false; // We're done

  // not in our texture cache or it failed to load from it, so try and load directly and then cache the result
  CServiceBroker::GetTextureCache()->CacheImage(texturePath, &m_texture);
  return (m_texture != NULL);
}

CGUILargeTextureManager::CLargeTexture::CLargeTexture(const std::string &path):
  m_path(path)
{
  m_refCount = 1;
  m_timeToDelete = 0;
}

CGUILargeTextureManager::CLargeTexture::~CLargeTexture()
{
  assert(m_refCount == 0);
  m_texture.Free();
}

void CGUILargeTextureManager::CLargeTexture::AddRef()
{
  m_refCount++;
}

bool CGUILargeTextureManager::CLargeTexture::DecrRef(bool deleteImmediately)
{
  assert(m_refCount);
  m_refCount--;
  if (m_refCount == 0)
  {
    if (deleteImmediately)
      delete this;
    else
      m_timeToDelete = CTimeUtils::GetFrameTime() + TIME_TO_DELETE;
    return true;
  }
  return false;
}

bool CGUILargeTextureManager::CLargeTexture::DeleteIfRequired(bool deleteImmediately)
{
  if (m_refCount == 0 && (deleteImmediately || m_timeToDelete < CTimeUtils::GetFrameTime()))
  {
    delete this;
    return true;
  }
  return false;
}

void CGUILargeTextureManager::CLargeTexture::SetTexture(std::unique_ptr<CTexture> texture)
{
  assert(!m_texture.size());
  if (texture)
  {
    const auto width = texture->GetWidth();
    const auto height = texture->GetHeight();
    m_texture.Set(std::move(texture), width, height);
  }
}

CGUILargeTextureManager::CGUILargeTextureManager() = default;

CGUILargeTextureManager::~CGUILargeTextureManager() = default;

void CGUILargeTextureManager::CleanupUnusedImages(bool immediately)
{
  std::unique_lock<CCriticalSection> lock(m_listSection);
  // check for items to remove from allocated list, and remove
  listIterator it = m_allocated.begin();
  while (it != m_allocated.end())
  {
    CLargeTexture *image = *it;
    if (image->DeleteIfRequired(immediately))
      it = m_allocated.erase(it);
    else
      ++it;
  }
}

// if available, increment reference count, and return the image.
// else, add to the queue list if appropriate.
bool CGUILargeTextureManager::GetImage(const std::string &path, CTextureArray &texture, bool firstRequest, const bool useCache)
{
  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (listIterator it = m_allocated.begin(); it != m_allocated.end(); ++it)
  {
    CLargeTexture *image = *it;
    if (image->GetPath() == path)
    {
      if (firstRequest)
        image->AddRef();
      texture = image->GetTexture();
      return texture.size() > 0;
    }
  }

  // A page of small local box covers must be ready on the frame that reveals
  // it. The general artwork worker runs at the lowest scheduling priority.
  if (XboxPosterType(path) != GamePoster::None)
  {
#ifdef KODI_XODK_APPLICATION
    const bool gui = CServiceBroker::GetAppMessenger()->IsProcessThread();
    if (gui && CServiceBroker::GetPeripherals().IsTriggerDown())
    {
      if (firstRequest)
        QueueImage(path, false);
      return true;
    }
    // Promote a visible request once the pad is released. There can be a
    // backlog of decodes for pages already passed on the way here.
    const auto pendingCover = [&] {
      return std::find_if(m_queued.begin(), m_queued.end(), [&](const auto& entry) {
        return entry.second->GetPath() == path;
      });
    };
    auto pending = pendingCover();
    const bool registered = pending != m_queued.end();
    if (registered)
    {
      if (firstRequest)
        pending->second->AddRef();
      if (!gui)
        return true;
    }
#else
    constexpr bool registered = false;
#endif
    if (!firstRequest && !registered)
      return true;
    lock.unlock();
    CImageLoader loader(path, false);
    loader.DoWork();
    lock.lock();
    for (auto* cached : m_allocated)
    {
      if (cached->GetPath() == path)
      {
        if (!registered)
          cached->AddRef();
        texture = cached->GetTexture();
        return texture.size() > 0;
      }
    }
#ifdef KODI_XODK_APPLICATION
    pending = pendingCover();
    if (pending != m_queued.end())
    {
      // Keep existing references, including a request queued during decode.
      auto* cover = pending->second;
      if (!registered)
        cover->AddRef();
      cover->SetTexture(std::move(loader.m_texture));
      texture = cover->GetTexture();
      const auto id = pending->first;
      m_allocated.push_back(cover);
      m_queued.erase(pending);
      lock.unlock();
      CServiceBroker::GetJobManager()->CancelJob(id);
      return texture.size() > 0;
    }
#endif
    auto* cover = new CLargeTexture(path);
    cover->SetTexture(std::move(loader.m_texture));
    m_allocated.push_back(cover);
    texture = cover->GetTexture();
    return texture.size() > 0;
  }

  if (firstRequest)
    QueueImage(path, useCache);

  return true;
}

void CGUILargeTextureManager::ReleaseImage(const std::string &path, bool immediately)
{
  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (listIterator it = m_allocated.begin(); it != m_allocated.end(); ++it)
  {
    CLargeTexture *image = *it;
    if (image->GetPath() == path)
    {
      immediately |= XboxPosterType(path) == GamePoster::Wall;
      if (image->DecrRef(immediately) && immediately)
        m_allocated.erase(it);
      return;
    }
  }
  for (queueIterator it = m_queued.begin(); it != m_queued.end(); ++it)
  {
    unsigned int id = it->first;
    CLargeTexture *image = it->second;
    if (image->GetPath() == path && image->DecrRef(true))
    {
      // cancel this job
      CServiceBroker::GetJobManager()->CancelJob(id);
      m_queued.erase(it);
      return;
    }
  }
}

// queue the image, and start the background loader if necessary
void CGUILargeTextureManager::QueueImage(const std::string &path, bool useCache)
{
  if (path.empty())
    return;

  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (queueIterator it = m_queued.begin(); it != m_queued.end(); ++it)
  {
    CLargeTexture *image = it->second;
    if (image->GetPath() == path)
    {
      image->AddRef();
      return; // already queued
    }
  }

  // queue the item
  CLargeTexture *image = new CLargeTexture(path);
  unsigned int jobID = CServiceBroker::GetJobManager()->AddJob(new CImageLoader(path, useCache),
                                                               this, CJob::PRIORITY_NORMAL);
  m_queued.emplace_back(jobID, image);
}

void CGUILargeTextureManager::OnJobComplete(unsigned int jobID, bool success, CJob *job)
{
  // see if we still have this job id
  std::unique_lock<CCriticalSection> lock(m_listSection);
  for (queueIterator it = m_queued.begin(); it != m_queued.end(); ++it)
  {
    if (it->first == jobID)
    { // found our job
      CImageLoader *loader = static_cast<CImageLoader*>(job);
      CLargeTexture *image = it->second;
      image->SetTexture(std::move(loader->m_texture));
      loader->m_texture = NULL; // we want to keep the texture, and jobs are auto-deleted.
      m_queued.erase(it);
      m_allocated.push_back(image);
      return;
    }
  }
}
