// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 xbmc-nxdk contributors
#include "lwip/inet_chksum.h"
#include "lwip/ip4.h"
#include "lwip/tcpip.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <string>

#include <xodk/network/network.hpp>
#include <xodk/network/sockets.hpp>

namespace
{
using namespace std::chrono_literals;
namespace network = xodk::network;
constexpr unsigned port = 18469;
bool echoed = false;

// One normal IPv4 echo on the isolated 192.0.2.0/30 test link.
using Frame = std::array<unsigned char, 32>;
constexpr Frame request{0x45, 0, 0, 32, 0, 1, 0, 0, 64, 1, 0, 0, 192, 0,   2,   2,
                        192,  0, 2, 1,  8, 0, 0, 0, 0,  9, 0, 1, 'X', 'O', 'D', 'K'};
err_t Output(netif*, pbuf* p, const ip4_addr_t*)
{
  Frame reply{};
  if (p->tot_len == reply.size() &&
      pbuf_copy_partial(p, reply.data(), reply.size(), 0) == reply.size())
    echoed = reply[9] == 1 && reply[20] == 0 && reply[21] == 0 &&
             std::memcmp(reply.data() + 12, request.data() + 16, 4) == 0 &&
             std::memcmp(reply.data() + 16, request.data() + 12, 4) == 0 &&
             std::memcmp(reply.data() + 24, request.data() + 24, 8) == 0 &&
             inet_chksum(reply.data() + 20, 12) == 0;
  return ERR_OK;
}
err_t Init(netif* n)
{
  n->name[0] = 'q';
  n->name[1] = 'a';
  n->mtu = 1280;
  n->output = Output;
  return ERR_OK;
}
bool Inject(netif& n)
{
  Frame data = request;
  const auto ip = inet_chksum(data.data(), 20);
  const auto icmp = inet_chksum(data.data() + 20, 12);
  std::memcpy(data.data() + 10, &ip, 2);
  std::memcpy(data.data() + 22, &icmp, 2);
  pbuf* p = pbuf_alloc(PBUF_LINK, data.size(), PBUF_RAM);
  if (!p)
    return false;
  if (pbuf_take(p, data.data(), data.size()) != ERR_OK)
  {
    pbuf_free(p);
    return false;
  }
  return ip4_input(p, &n) == ERR_OK && echoed;
}
bool Serve(network::TcpListener& listener, std::string phase)
{
  network::TcpConnection c;
  if (network::Accept(listener, c, nullptr, 45s) != network::Result::SUCCESS)
    return false;
  std::array<std::byte, 512> bytes{};
  size_t count = 0;
  bool ok = network::Receive(c, bytes, &count, 5s) == network::Result::SUCCESS;
  std::string_view line(reinterpret_cast<const char*>(bytes.data()), count);
  ok = ok && line.starts_with("GET /" + phase + " ") &&
       network::Send(c, "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " +
                            std::to_string(phase.size()) + "\r\n\r\n" + phase) ==
           network::Result::SUCCESS;
  network::Close(c);
  return ok;
}
} // namespace
int main()
{
  if (network::Initialize(nullptr) != network::InitializeResult::SUCCESS)
    return 1;
  network::TcpListener listener;
  if (network::Listen(listener, port) != network::Result::SUCCESS || !Serve(listener, "before"))
    return 2;
  ip4_addr_t local{}, mask{}, gateway{};
  IP4_ADDR(&local, 192, 0, 2, 1);
  IP4_ADDR(&mask, 255, 255, 255, 252);
  netif n{};
  LOCK_TCPIP_CORE();
  auto* wired = netif_default;
  bool attached = netif_add(&n, &local, &mask, &gateway, nullptr, Init, ip4_input) != nullptr;
  bool reply = false;
  if (attached)
  {
    netif_set_up(&n);
    netif_set_link_up(&n);
    reply = Inject(n);
  }
  UNLOCK_TCPIP_CORE();
  bool during = attached && Serve(listener, "during");
  LOCK_TCPIP_CORE();
  if (attached)
  {
    netif_set_down(&n);
    netif_remove(&n);
  }
  bool detached = netif_default == wired && wired != nullptr;
  for (auto* it = netif_list; it; it = it->next)
    detached &= it != &n;
  UNLOCK_TCPIP_CORE();
  bool after = Serve(listener, "after");
  network::Close(listener);
  if (auto* f = std::fopen("D:\\net-result.txt", "w"))
  {
    std::fprintf(f, "before=1 attach=%d echo_reply=%d during=%d detached=%d after=%d\n", attached,
                 reply, during, detached, after);
    std::fclose(f);
  }
  return attached && reply && during && detached && after ? 0 : 3;
}
