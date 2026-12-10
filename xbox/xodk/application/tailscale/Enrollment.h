#pragma once
#include <string>
namespace kodi::tailscale
{
// Returns the approval URL separately from status text so logs never need the URL.
struct Pairing
{
  std::string status, url;
};
void BeginPairing();
Pairing PairingStatus();
std::string RequestApproval(std::string& approvalUrl);
} // namespace kodi::tailscale
