// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "interfaces/IAnnouncer.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace ANNOUNCEMENT { class CAnnouncementManager; }

namespace kodi::web
{
// The HTTP listener owns this object and transfers upgraded sockets to it.
class Notifications : public ANNOUNCEMENT::IAnnouncer
{
public:
  Notifications();
  ~Notifications() override;
  bool HasRoom();
  static std::string SessionCookie(const std::string& credentials);
  static std::string AcceptKey(const std::string& key);
  void Adopt(int fd);
  void Announce(ANNOUNCEMENT::AnnouncementFlag flag, const std::string& sender,
                const std::string& message, const CVariant& data) override;
private:
  struct Peer;
  void Run(Peer& peer);
  std::shared_ptr<ANNOUNCEMENT::CAnnouncementManager> m_manager;
  std::mutex m_mutex;
  std::vector<std::unique_ptr<Peer>> m_peers;
  std::atomic<bool> m_stop{false};
};
}
