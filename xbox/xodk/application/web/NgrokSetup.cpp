// SPDX-License-Identifier: GPL-2.0-or-later
#include "NgrokSetup.h"

#include "ServiceBroker.h"
#include "settings/Settings.h"
#include "settings/SettingsComponent.h"
#include "utils/Base64.h"

#include <chrono>
#include <cstdio>
#include <mutex>

#include <nlohmann/json.hpp>

extern "C" int KodiNgrokRandom(unsigned char*, size_t);
extern "C" int KodiNgrokPublicKey(unsigned char*);
namespace kodi::web
{
namespace
{
using Json = nlohmann::json;
std::mutex pairingLock;
std::string pin;
unsigned attempts{};
std::chrono::steady_clock::time_point expires;
} // namespace
std::string NewNgrokPairingCode()
{
  std::lock_guard guard(pairingLock);
  uint32_t random{};
  pin.clear();
  if (!KodiNgrokRandom(reinterpret_cast<unsigned char*>(&random), sizeof(random)))
    return {};
  char digits[9];
  snprintf(digits, sizeof(digits), "%08u", unsigned(random % 100000000));
  pin = digits;
  attempts = 5;
  expires = std::chrono::steady_clock::now() + std::chrono::minutes(10);
  return pin;
}
bool AuthorizeNgrokSetup(const std::string& code)
{
  std::lock_guard guard(pairingLock);
  if (!attempts || pin.empty() || std::chrono::steady_clock::now() >= expires)
    return false;
  if (code == pin)
    return true;
  --attempts;
  return false;
}
std::string NgrokPublicKey()
{
  unsigned char blob[2080];
  int size = KodiNgrokPublicKey(blob);
  if (!size)
    return Json{{"error", "Could not prepare the Xbox identity. Check that the Kodi installation "
                          "folder is writable."}}
        .dump();
  return Json{{"publicKey", "ssh-rsa " + Base64::Encode(reinterpret_cast<const char*>(blob), size) +
                                " kodi-xbox"}}
      .dump();
}
// Called on the Kodi thread, like a Settings edit from the controller.
std::string ApplyNgrokSetup(const std::string& request)
{
  auto args = Json::parse(request, nullptr, false);
  if (!args.is_object())
    return R"({"error":"Invalid setup request."})";
  auto settings = CServiceBroker::GetSettingsComponent()->GetSettings();
  if (args.empty())
    return Json{{"domain", settings->GetString("services.ngrokdomain")}, {"status", TunnelStatus()}}
        .dump();
  if (args.size() != 1 || !args.contains("domain") || !args["domain"].is_string())
    return R"({"error":"Enter the domain from your ngrok dashboard."})";
  std::string domain = args["domain"];
  if (domain.empty() || domain.size() > 253 || domain.find('.') == domain.npos ||
      domain.front() == '.' || domain.back() == '.' || domain.find("..") != domain.npos ||
      domain.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") != domain.npos)
    return R"({"error":"Enter a domain such as example.ngrok-free.dev."})";
  auto token = settings->GetString("services.ngroktoken");
  if (token.size() < 32)
  {
    unsigned char bytes[32];
    if (!KodiNgrokRandom(bytes, sizeof(bytes)))
      return R"({"error":"Could not generate the agent credential."})";
    token = Base64::Encode(reinterpret_cast<const char*>(bytes), sizeof(bytes));
  }
  if (!settings->SetString("services.ngrokdomain", domain) ||
      !settings->SetString("services.ngroktoken", token) ||
      !settings->SetBool("services.mcp", true) || !settings->SetBool("services.ngrok", true) ||
      !settings->Save())
    return R"({"error":"Kodi could not save the remote access settings."})";
  return Json{
      {"endpoint", "https://" + domain + "/mcp"}, {"token", token}, {"status", TunnelStatus()}}
      .dump();
}
} // namespace kodi::web
