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
void StartMesh(unsigned port);
void StopMesh();
std::string MeshStatus();
Pairing PairingStatus();
std::string RequestApproval(std::string& approvalUrl);
} // namespace kodi::tailscale
