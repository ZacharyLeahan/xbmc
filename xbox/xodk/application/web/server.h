// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <string>

namespace kodi::web
{
void Start(int port, bool authenticate, const std::string& user, const std::string& password);
void SetMcpEnabled(bool enabled);
std::string DispatchMcp(const std::string& body);
void Stop(bool wait);
void Process();
std::string ListeningAuthority();
std::string Dispatch(const std::string& body);
std::string Artwork(const std::string& token);
} // namespace kodi::web
