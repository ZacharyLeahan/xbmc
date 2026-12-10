#include "RelayTraffic.h"

#include <chrono>
#include <cstring>
extern "C"
{
#include "nacl_box.h"
}

namespace kodi::tailscale
{
namespace
{

constexpr uint8_t magic[] = {'T', 'S', 0xf0, 0x9f, 0x92, 0xac};
bool ReceivePacket(Relay& relay,
                   Interface& net,
                   const Packet& frame,
                   const PublicKey& secret,
                   const PublicKey& disco)
{
  if (frame.size() < 36)
    return true;
  PublicKey source{};
  memcpy(source.data(), frame.data(), 32);
  auto peer = net.DiscoKey(source);
  if (!peer)
    return true;
  auto packet = std::span(frame).subspan(32);
  if (packet.size() < 6 || memcmp(packet.data(), magic, 6))
  {
    net.Receive(packet);
    return true;
  }
  if (packet.size() < 92 || packet.size() > 2048 || memcmp(peer->data(), packet.data() + 6, 32))
    return true;
  Packet plain(packet.size() - 62 - 16);
  if (nacl_box_open(plain.data(), packet.data() + 62, packet.size() - 62, packet.data() + 38,
                    peer->data(), secret.data()))
    return true;
  if (plain.size() < 14 || plain[0] != 1 || plain[1] != 0)
    return true;
  std::array<uint8_t, 32> pong{2, 0};
  memcpy(pong.data() + 2, plain.data() + 2, 12);
  pong[24] = pong[25] = 0xff;
  Packet reply(32 + 62 + 16 + pong.size());
  memcpy(reply.data(), source.data(), 32);
  memcpy(reply.data() + 32, magic, 6);
  memcpy(reply.data() + 38, disco.data(), 32);
  auto nonce = std::span(reply).subspan(70, 24);
  if (xodk::network::tls::GenerateRandom(std::as_writable_bytes(nonce)) !=
          xodk::network::tls::Result::SUCCESS ||
      nacl_box(reply.data() + 94, pong.data(), pong.size(), nonce.data(), peer->data(),
               secret.data()))
    return false;
  return relay.Write(4, reply);
}
} // namespace
bool ServeRelay(Relay& relay,
                Interface& net,
                const PublicKey& secret,
                const PublicKey& disco,
                const std::atomic_bool& stop,
                const std::atomic_bool& closing)
{
  auto nextTick = std::chrono::steady_clock::now();
  while (!stop && !closing)
  {
    Packet packet;
    for (int i = 0; i < 32 && net.Pop(packet); ++i)
      if (!relay.Write(4, packet))
        return false;
    auto now = std::chrono::steady_clock::now();
    if (now >= nextTick)
    {
      net.Tick();
      nextTick = now + std::chrono::milliseconds(400);
    }
    int ready = relay.Ready(10);
    if (ready < 0)
      return false;
    if (!ready)
      continue;
    uint8_t type;
    if (!relay.Read(type, packet))
      return false;
    if (type == 5 && !ReceivePacket(relay, net, packet, secret, disco))
      return false;
    if (type == 0x12 && packet.size() == 8 && !relay.Write(0x13, packet))
      return false;
    if (type == 0x15)
      return false;
  }
  return true;
}
} // namespace kodi::tailscale
