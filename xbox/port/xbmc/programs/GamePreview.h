// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "utils/Geometry.h"
#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class CFileItem;
class CTexture;

// A muted preview has no application player, bookmarks, or playlist state.
class CGamePreview
{
public:
  CGamePreview();
  ~CGamePreview();
  void Focus(const CFileItem* item, bool immediate = false);
  bool Finished() const { return m_frames && m_frames->ended; }
  bool Played() const { return m_frames && m_frames->serial != 0; }
  bool Draw(const std::string& path, const CRect& bounds);
  unsigned FrameFor(const std::string& path) const
  {
    return m_frames && !m_frames->ended && path == m_path ? m_frames->serial.load() : 0;
  }
  void Clear();
  static std::vector<std::string> CandidatePaths(const CFileItem& item);
  static bool CanDecode(const std::string& path);

private:
  struct Frames
  {
    std::atomic<bool> cancel{false}, ended{false};
    std::mutex mutex;
    std::vector<uint8_t> pixels;
    float aspect{1};
    std::atomic<unsigned> serial{0};
  };
  static void Decode(const std::vector<std::string>& paths, const std::shared_ptr<Frames>& frames, bool probe = false);
  std::string m_path;
  std::chrono::steady_clock::time_point m_since;
  std::shared_ptr<Frames> m_frames;
  std::unique_ptr<CTexture> m_texture;
  std::future<void> m_worker;
  unsigned m_serial{};
  float m_aspect{1};
};
