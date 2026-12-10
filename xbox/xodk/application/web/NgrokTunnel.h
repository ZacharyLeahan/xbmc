// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>

namespace kodi::web
{
void StartTunnel(std::string domain, std::string token);
void StopTunnel();
void ProcessTunnel();
} // namespace kodi::web
