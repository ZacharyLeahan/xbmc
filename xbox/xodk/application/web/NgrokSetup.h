// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>

namespace kodi::web
{
std::string NewNgrokPairingCode();
bool AuthorizeNgrokSetup(const std::string& code);
std::string NgrokPublicKey();
std::string ApplyNgrokSetup(const std::string& request);
std::string TunnelStatus();
} // namespace kodi::web
