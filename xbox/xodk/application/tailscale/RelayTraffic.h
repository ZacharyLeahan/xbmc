#pragma once
#include "Interface.h"
#include "Relay.h"

#include <atomic>
namespace kodi::tailscale
{
bool ServeRelay(Relay& relay,
                Interface& net,
                const PublicKey& discoPrivate,
                const PublicKey& discoPublic,
                const std::atomic_bool& stop,
                const std::atomic_bool& closing);
}
