// Compile the pinned parser and use its rule evaluator for a server-only interface.
#include "ml_filter.c"

// The caller holds the lwIP core lock. Check every segment so a revoked grant
// also takes effect on established HTTP connections.
bool xbox_tailnet_allows_http(const uint8_t* packet, uint16_t port)
{
  uint32_t src = rd32(packet + 12), dst = rd32(packet + 16);
  return dst_is_local(dst) && policy_allows_locked(src, dst, PROTO_TCP, true, port);
}
