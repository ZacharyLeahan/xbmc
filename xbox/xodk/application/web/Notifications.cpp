// SPDX-License-Identifier: GPL-2.0-or-later
#include "Notifications.h"
#include "ServiceBroker.h"
#include "interfaces/AnnouncementManager.h"
#include "utils/Base64.h"
#include "utils/StringUtils.h"
#include "utils/JSONVariantWriter.h"
#include "utils/Variant.h"
#include <windows.h>
#include "runtime/kernel/kernel.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <sys/socket.h>
#include <unistd.h>

namespace kodi::web
{
namespace
{
std::string Frame(unsigned char opcode, const std::string& payload)
{
  std::string frame(1, static_cast<char>(0x80 | opcode));
  if (payload.size() < 126)
    frame += static_cast<char>(payload.size());
  else
  {
    frame += static_cast<char>(126);
    frame += static_cast<char>(payload.size() >> 8);
    frame += static_cast<char>(payload.size());
  }
  return frame + payload;
}

bool WouldBlock()
{
  return errno == EWOULDBLOCK || errno == EAGAIN;
}
}

// Commands go over authenticated HTTP. The WebSocket is a server-to-client
// notification subscription, with the RFC 6455 ping, pong and close controls.
struct Notifications::Peer
{
  int fd;
  std::thread thread;
  std::atomic<bool> closed{false};
  std::string queued;
};

Notifications::Notifications() : m_manager(CServiceBroker::GetAnnouncementManager())
{
  m_manager->AddAnnouncer(this);
}

Notifications::~Notifications()
{
  m_manager->RemoveAnnouncer(this);
  m_stop = true;
  for (const auto& peer : m_peers)
    peer->thread.join();
}

bool Notifications::HasRoom()
{
  std::lock_guard lock(m_mutex);
  for (auto it = m_peers.begin(); it != m_peers.end();)
  {
    if ((*it)->closed)
    {
      (*it)->thread.join();
      it = m_peers.erase(it);
    }
    else
      ++it;
  }
  return m_peers.size() < 4;
}

// Bind the browser subscription to this authenticated server instance. WebKit
// does not consistently reuse HTTP Basic credentials for a WebSocket upgrade.
std::string Notifications::SessionCookie(const std::string& credentials)
{
  auto nonce = StringUtils::CreateUUID() + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  unsigned char digest[20];
  auto key = credentials;
  XcHMAC(reinterpret_cast<unsigned char*>(key.data()), key.size(),
         reinterpret_cast<unsigned char*>(nonce.data()), nonce.size(), nullptr, 0, digest);
  return "chorus_events=" + Base64::Encode(reinterpret_cast<const char*>(digest), sizeof(digest));
}

std::string Notifications::AcceptKey(const std::string& key)
{
  auto input = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
  alignas(4) unsigned char context[116], digest[20];
  XcSHAInit(context);
  XcSHAUpdate(context, reinterpret_cast<unsigned char*>(input.data()), input.size());
  XcSHAFinal(context, digest);
  return Base64::Encode(reinterpret_cast<const char*>(digest), sizeof(digest));
}

void Notifications::Adopt(int fd)
{
  auto peer = std::make_unique<Peer>();
  peer->fd = fd;
  std::lock_guard lock(m_mutex);
  m_peers.push_back(std::move(peer));
  auto& slot = m_peers.back();
  try
  {
    slot->thread = std::thread([this,p=slot.get()] { Run(*p); });
  }
  catch (...)
  {
    m_peers.pop_back();
    throw;
  }
}

void Notifications::Announce(ANNOUNCEMENT::AnnouncementFlag flag, const std::string& sender,
                             const std::string& message, const CVariant& data)
{
  if (flag != ANNOUNCEMENT::Player && flag != ANNOUNCEMENT::Input)
    return;
  std::lock_guard lock(m_mutex);
  if (m_peers.empty())
    return;
  CVariant notice;
  notice["jsonrpc"] = "2.0";
  notice["method"] = std::string(ANNOUNCEMENT::AnnouncementFlagToString(flag)) + "." + message;
  notice["params"]["sender"] = sender;
  notice["params"]["data"] = data;
  if (flag == ANNOUNCEMENT::Input && message == "OnInputRequested")
  {
    if (data["type"].asString() == "password")
      return;
    notice["params"]["data"]["value"] = "";
  }
  std::string text;
  if (!CJSONVariantWriter::Write(notice,text,true) || text.size() > 8192)
    return;
  auto frame = Frame(1,text);
  for (auto& peer : m_peers)
    if (!peer->closed && peer->queued.size() <= 16384)
      peer->queued += frame;
}

void Notifications::Run(Peer& peer)
{
  std::string incoming, outgoing;
  bool closing = false;
  auto lastProgress = std::chrono::steady_clock::now();
  while (!m_stop)
  {
    if (!closing && outgoing.empty())
    {
      std::lock_guard lock(m_mutex);
      if (peer.queued.size() > 16384)
        break;
      peer.queued.swap(outgoing);
      lastProgress = std::chrono::steady_clock::now();
    }
    if (!outgoing.empty())
    {
      int n = send(peer.fd,outgoing.data(),outgoing.size(),0);
      if (n > 0)
      {
        outgoing.erase(0,n);
        lastProgress = std::chrono::steady_clock::now();
      }
      else if (!WouldBlock() || std::chrono::steady_clock::now()-lastProgress > std::chrono::seconds(4))
        break;
    }
    if (closing && outgoing.empty())
      break;
    char buf[256];
    int n = closing ? -1 : recv(peer.fd,buf,sizeof(buf),0);
    if (!closing && (n == 0 || (n < 0 && !WouldBlock())))
      break;
    if (n > 0)
      incoming.append(buf,n);
    while (!closing && incoming.size() >= 2)
    {
      unsigned char first = incoming[0], second = incoming[1];
      size_t length = second & 127;
      if ((first != 0x88 && first != 0x89 && first != 0x8a) || !(second & 128) ||
          length > 125 || (first == 0x88 && length == 1))
      {
        outgoing += Frame(8,std::string("\x03\xea",2));
        closing = true;
        break;
      }
      if (incoming.size() < 6 + length)
        break;
      auto payload = incoming.substr(6,length);
      for (size_t i=0; i<length; ++i)
        payload[i] ^= incoming[2+i%4];
      if (first == 0x89 || first == 0x88)
        outgoing += Frame(first == 0x89 ? 10 : 8,payload);
      closing = first == 0x88;
      incoming.erase(0,6+length);
    }
    if (outgoing.size() > 16384)
      break;
    std::this_thread::sleep_for(std::chrono::milliseconds(25));
  }
  close(peer.fd);
  peer.closed = true;
}
}
