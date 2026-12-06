// SPDX-License-Identifier: MIT
#pragma once
#include <string>

namespace kodi::ftp {
void Start(const std::string& user, const std::string& pass);
void Stop(bool wait);
std::string GetListeningAddress();
}
