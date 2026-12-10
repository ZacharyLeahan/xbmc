#pragma once

#include "lwip/netif.h"

#include <array>
#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <xodk/runtime/files/json.hpp>

namespace kodi::tailscale
{
using PublicKey = std::array<uint8_t, 32>;
using Packet = std::vector<uint8_t>;
class Interface
{
public:
  bool Start(const std::string& address,
             const std::string& privateBase64,
             std::string_view map,
             unsigned port);
  ~Interface();
  Interface(const Interface&) = delete;
  Interface() = default;
  void Receive(std::span<const uint8_t> frame);
  bool Pop(Packet& packet);
  void Tick();
  bool Update(std::string_view map);
  std::optional<PublicKey> DiscoKey(const PublicKey& peer) const;

private:
  static bool Allow(void* context, const uint8_t* pkt, size_t size);
  static err_t Output(const uint8_t* peer, const uint8_t* data, size_t size, void* context);
  netif m_net{};
  bool m_ready{};
  uint16_t m_port{};
  struct Peer
  {
    PublicKey key{}, disco{};
    uint8_t index{};
    uint32_t address{};
  };
  std::map<int64_t, Peer> m_peers;
  std::mutex m_lock;
  std::deque<Packet> m_out;
};
} // namespace kodi::tailscale
