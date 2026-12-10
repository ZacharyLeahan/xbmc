// SPDX-License-Identifier: MIT
#pragma once
#include <string>

namespace kodi::ftp {
struct Status
{
    bool listening{};
    int connections{};
    int uploads{};
    int downloads{};
};
Status GetStatus();
void Start(const std::string& user, const std::string& pass);
void Stop(bool wait);
std::string GetListeningAddress();
}
