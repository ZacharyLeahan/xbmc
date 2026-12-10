#include "Interface.h"
extern "C"
{
#include "cJSON.h"
#include "lwip/ip.h"
#include "lwip/tcpip.h"
#include "ml_filter.h"
#include "wireguardif.h"
  bool xbox_tailnet_allows_http(const uint8_t*, uint16_t);
  void wireguardif_network_rx(void*, struct udp_pcb*, struct pbuf*, const ip_addr_t*, u16_t);
}
#include <algorithm>
#include <cstring>
#include <memory>
#include <set>
namespace kodi::tailscale
{
namespace
{
struct Core
{
  Core() { LOCK_TCPIP_CORE(); }
  ~Core() { UNLOCK_TCPIP_CORE(); }
};
bool Decode(std::string_view value, std::string_view prefix, PublicKey& key)
{
  if (!value.starts_with(prefix) || value.size() != prefix.size() + 64)
    return false;
  value.remove_prefix(prefix.size());
  constexpr std::string_view hex = "0123456789abcdef";
  for (size_t i = 0; i < 32; ++i)
  {
    auto a = hex.find(value[2 * i]), b = hex.find(value[2 * i + 1]);
    if (a >= 16 || b >= 16)
      return false;
    key[i] = uint8_t(a * 16 + b);
  }
  return true;
}
} // namespace
std::string KeyBase64(const uint8_t*, size_t);

bool Interface::Start(const std::string& address,
                      const std::string& privateBase64,
                      std::string_view map,
                      unsigned port)
{
  if (!port || port > 65535 || m_ready)
    return false;
  ip4_addr_t local{}, mask{}, gateway{};
  if (!ip4addr_aton(address.c_str(), &local))
    return false;
  IP4_ADDR(&mask, 255, 192, 0, 0);
  {
    Core core;
    ml_filter_reset();
    ml_filter_init(ML_FILTER_MODE_ENFORCE);
    ml_filter_set_local(lwip_ntohl(local.addr), nullptr, 0);

    wireguardif_init_data init{};
    init.private_key = privateBase64.c_str();
    init.listen_port = 41641;
    init.bind_netif = netif_default;
    wireguardif_disable_socket_bind();
    if (!netif_add(&m_net, &local, &mask, &gateway, &init, wireguardif_init, ip_input))
      return false;
    m_ready = true;
    m_port = port;
    wireguardif_set_ip_filter(&m_net, Allow, nullptr, this);
    wireguardif_set_derp_output(&m_net, Output, this);
    netif_set_up(&m_net);
  }
  return Update(map);
}

bool Interface::Update(std::string_view map)
{
  using namespace xodk::runtime::files::json;
  Document doc;
  if (Document::ParseText(map, {}, &doc, nullptr) != Result::SUCCESS)
    return false;
  auto root = doc.GetRoot();
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> rules(
      cJSON_ParseWithLength(map.data(), map.size()), cJSON_Delete);
  if (!rules)
    return false;
  Core core;
  ml_filter_update_from_map(rules.get());
  auto remove = [&](int64_t id)
  {
    auto it = m_peers.find(id);
    if (it != m_peers.end())
    {
      wireguardif_remove_peer(&m_net, it->second.index);
      m_peers.erase(it);
    }
  };
  auto removed = root.GetMember("PeersRemoved");
  for (size_t n = 0; n < removed.CountItems(); ++n)
    remove(removed.GetElement(n).GetIntegerValue(0));
  auto all = root.GetMember("Peers");
  if (all.GetType() == ValueType::ARRAY)
  {
    std::set<int64_t> retained;
    for (size_t i = 0; i < all.CountItems(); ++i)
      retained.insert(all.GetElement(i).GetMember("ID").GetIntegerValue(0));
    for (auto it = m_peers.begin(); it != m_peers.end();)
    {
      auto id = (it++)->first;
      if (!retained.count(id))
        remove(id);
    }
  }
  for (auto list : {all, root.GetMember("PeersChanged")})
  {
    for (size_t i = 0; i < list.CountItems(); ++i)
    {
      auto peer = list.GetElement(i);
      auto id = peer.GetMember("ID").GetIntegerValue(0);
      if (!id)
        return false;
      if (peer.GetMember("Expired").GetBoolValue(false))
      {
        remove(id);
        continue;
      }
      Peer entry{};
      if (!Decode(peer.GetMember("Key").GetStringValue(""), "nodekey:", entry.key))
      {
        remove(id);
        continue;
      }
      Decode(peer.GetMember("DiscoKey").GetStringValue(""), "discokey:", entry.disco);
      auto addresses = peer.GetMember("Addresses");
      bool installed = false;
      for (size_t j = 0; j < addresses.CountItems(); ++j)
      {
        auto ip = addresses.GetElement(j).GetStringValue("");
        if (!ip.ends_with("/32"))
          continue;
        ip.resize(ip.size() - 3);
        wireguardif_peer p{};
        wireguardif_peer_init(&p);
        if (!ipaddr_aton(ip.c_str(), &p.allowed_ip) || !IP_IS_V4(&p.allowed_ip))
          continue;
        entry.address = ip4_addr_get_u32(ip_2_ip4(&p.allowed_ip));
        auto existing = m_peers.find(id);
        if (existing != m_peers.end() && existing->second.key == entry.key &&
            existing->second.address == entry.address)
        {
          existing->second.disco = entry.disco;
          installed = true;
          break;
        }
        remove(id);
        IP_ADDR4(&p.allowed_mask, 255, 255, 255, 255);
        const auto key = KeyBase64(entry.key.data(), entry.key.size());
        p.public_key = key.c_str();
        p.keep_alive = 0;
        if (wireguardif_add_peer(&m_net, &p, &entry.index) != ERR_OK)
          return false;
        m_peers.emplace(id, entry);
        installed = true;
        break;
      }
      if (!installed)
        remove(id);
    }
  }
  auto patches = root.GetMember("PeersChangedPatch");
  for (size_t i = 0; i < patches.CountItems(); ++i)
  {
    auto patch = patches.GetElement(i);
    auto it = m_peers.find(patch.GetMember("NodeID").GetIntegerValue(0));
    if (it == m_peers.end())
      continue;
    if (patch.GetMember("Key").GetType() != ValueType::MISSING ||
        patch.GetMember("KeyExpiry").GetType() != ValueType::MISSING)
      return false;
    if (patch.GetMember("DiscoKey").GetType() != ValueType::MISSING &&
        !Decode(patch.GetMember("DiscoKey").GetStringValue(""), "discokey:", it->second.disco))
      return false;
  }
  return true;
}
Interface::~Interface()
{
  Core core;
  if (m_ready)
  {
    wireguardif_detach_outputs(&m_net);
    wireguardif_shutdown(&m_net);
    netif_set_down(&m_net);
    netif_remove(&m_net);
    wireguardif_free(&m_net);
  }
  ml_filter_reset();
}
bool Interface::Allow(void* context, const uint8_t* pkt, size_t n)
{
  auto& self = *static_cast<Interface*>(context);
  if (n < 20 || (pkt[0] >> 4) != 4 || (pkt[6] & 0x3f) || pkt[7])
    return false;
  const size_t header = (pkt[0] & 15) * 4;
  const size_t bytes = (pkt[2] << 8) | pkt[3];
  if (header < 20 || header > bytes || bytes > n || !xbox_tailnet_allows_http(pkt, self.m_port))
    return false;
  const uint8_t* payload = pkt + header;
  size_t length = bytes - header;
  if (pkt[9] == 6)
    return length >= 20 && (payload[2] * 256 + payload[3]) == self.m_port;
  if (pkt[9] == 1)
    return length >= 8 && payload[0] == 8 && payload[1] == 0;
  // Tailscale Message Protocol echo. The eight-byte challenge identifies the
  // ping. A zero PeerAPI port means this host offers no PeerAPI service.
  if (pkt[9] == 99 && length >= 9 && payload[0] == 'p')
  {
    std::array<uint8_t, 11> pong{'o'};
    std::copy_n(payload + 1, 8, pong.begin() + 1);
    ip4_addr_t peer;
    std::memcpy(&peer.addr, pkt + 12, 4);
    pbuf* response = pbuf_alloc(PBUF_IP, pong.size(), PBUF_RAM);
    if (response)
    {
      if (pbuf_take(response, pong.data(), pong.size()) == ERR_OK)
        ip4_output_if(response, netif_ip4_addr(&self.m_net), &peer, 64, 0, 99, &self.m_net);
      pbuf_free(response);
    }
  }
  return false;
}
err_t Interface::Output(const uint8_t* peer, const uint8_t* data, size_t n, void* context)
{
  auto& self = *static_cast<Interface*>(context);
  std::lock_guard guard(self.m_lock);
  if (self.m_out.size() >= 128 || n > 2048)
    return ERR_MEM;
  Packet frame(peer, peer + 32);
  frame.insert(frame.end(), data, data + n);
  self.m_out.push_back(std::move(frame));
  return ERR_OK;
}
bool Interface::Pop(Packet& packet)
{
  std::lock_guard guard(m_lock);
  if (m_out.empty())
    return false;
  packet = std::move(m_out.front());
  m_out.pop_front();
  return true;
}
std::optional<PublicKey> Interface::DiscoKey(const PublicKey& key) const
{
  Core core;
  for (const auto& entry : m_peers)
    if (entry.second.key == key)
      return entry.second.disco;
  return std::nullopt;
}
void Interface::Receive(std::span<const uint8_t> frame)
{
  if (frame.size() < 4 || frame.size() > 2048)
    return;
  Core core;
  pbuf* b = pbuf_alloc(PBUF_RAW, frame.size(), PBUF_RAM);
  if (!b)
    return;
  if (pbuf_take(b, frame.data(), frame.size()) != ERR_OK)
  {
    pbuf_free(b);
    return;
  }
  wireguardif_network_rx(m_net.state, nullptr, b, IP4_ADDR_ANY, 0);
}
void Interface::Tick()
{
  Core core;
  wireguardif_periodic(&m_net);
}
} // namespace kodi::tailscale
