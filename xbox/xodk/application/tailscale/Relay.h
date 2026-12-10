#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <xodk/network/tls.hpp>

namespace kodi::tailscale
{
class Relay
{
public:
  bool Connect(const std::string& host,
               uint16_t port,
               const xodk::network::tls::ClientSettings& settings,
               const uint8_t* nodeKey,
               const uint8_t* publicKey);
  bool Read(uint8_t& type, std::vector<uint8_t>& payload);
  bool Write(uint8_t type, std::span<const uint8_t> payload);
  bool Ping();
  const char* Stage() const { return m_stage; }
  int Ready(int milliseconds);

private:
  const char* m_stage = "Invalid relay host";
  bool ReadBytes(std::span<uint8_t> dest);
  xodk::network::tls::Connection m_connection;
  int m_fd{-1}; // Owned by m_connection after Secure.
  std::array<uint8_t, 16384> m_buffer;
  size_t m_begin{}, m_end{};
};
} // namespace kodi::tailscale
