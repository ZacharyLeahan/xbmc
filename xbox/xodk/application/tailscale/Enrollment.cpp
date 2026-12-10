#include "Enrollment.h"

#include <future>
#include <mutex>
#include <vector>

#include <xodk/console/saves.hpp>
#include <xodk/runtime/files/json.hpp>
#include <xodk/runtime/files/safe_save.hpp>

extern "C"
{
#include "crypto.h"
#include "ml_noise_aead.h"
#include "noise.h"
}
#include <array>
#include <cstdio>
#include <cstring>
#include <string>

#include <xodk/network/network.h>
#include <xodk/network/tls.hpp>
#include <xodk/title/title.h>

namespace tls = xodk::network::tls;

static std::string Base64(const unsigned char* data, size_t size)
{
  static constexpr char alphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string result;
  for (size_t i = 0; i < size; i += 3)
  {
    unsigned value = unsigned(data[i]) << 16;
    if (i + 1 < size)
      value |= unsigned(data[i + 1]) << 8;
    if (i + 2 < size)
      value |= data[i + 2];
    result += alphabet[(value >> 18) & 63];
    result += alphabet[(value >> 12) & 63];
    result += i + 1 < size ? alphabet[(value >> 6) & 63] : '=';
    result += i + 2 < size ? alphabet[value & 63] : '=';
  }
  return result;
}

namespace json = xodk::runtime::files::json;
namespace files = xodk::runtime::files::safe_save;
namespace saves = xodk::console::saves;
using Bytes = std::vector<uint8_t>;

static std::string Member(const Bytes& bytes, const char* field)
{
  json::Document doc;
  if (json::Document::ParseText({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, {},
                                &doc, nullptr) != json::Result::SUCCESS)
    return {};
  return doc.GetRoot().GetMember(field).GetStringValue("");
}

static std::string Hex(const uint8_t* bytes)
{
  constexpr char digits[] = "0123456789abcdef";
  std::string value;
  for (size_t i = 0; i < 32; ++i)
  {
    value.push_back(digits[bytes[i] >> 4]);
    value.push_back(digits[bytes[i] & 15]);
  }
  return value;
}

class ControlStream
{
public:
  ControlStream(tls::Connection& c, ml_noise_state_t& s, Bytes rest)
    : connection(c), state(s), wire(std::move(rest))
  {
  }
  bool Send(const Bytes& payload)
  {
    if (payload.size() > 16384)
      return false;
    size_t n = payload.size() + 16;
    Bytes frame(3 + n, 0);
    frame[0] = 4;
    frame[1] = n >> 8;
    frame[2] = n;
    noise_aead_encrypt(state.tx_key, state.tx_nonce++, nullptr, 0, payload.data(), payload.size(),
                       frame.data() + 3);
    return tls::Send(connection, std::as_bytes(std::span(frame))) == tls::Result::SUCCESS;
  }
  bool Take(size_t n, Bytes& result)
  {
    if (n > 16384)
      return false;
    while (clear.size() < n)
    {
      if (!Fill(3) || wire[0] != 4)
        return false;
      const size_t len = wire[1] * 256 + wire[2];
      if (len <= 16 || len > 16400 || !Fill(3 + len))
        return false;
      Bytes part(len - 16, 0);
      if (noise_aead_decrypt(state.rx_key, state.rx_nonce++, nullptr, 0, wire.data() + 3, len,
                             part.data()))
        return false;
      clear.insert(clear.end(), part.begin(), part.end());
      wire.erase(wire.begin(), wire.begin() + 3 + len);
    }
    result.assign(clear.begin(), clear.begin() + n);
    clear.erase(clear.begin(), clear.begin() + n);
    return true;
  }

private:
  bool Fill(size_t n)
  {
    while (wire.size() < n)
    {
      std::array<std::byte, 1024> buffer;
      size_t read = 0;
      if (tls::Receive(connection, buffer, &read) != tls::Result::SUCCESS || !read)
        return false;
      auto* start = reinterpret_cast<const uint8_t*>(buffer.data());
      wire.insert(wire.end(), start, start + read);
    }
    return true;
  }
  tls::Connection& connection;
  ml_noise_state_t& state;
  Bytes wire, clear;
};

static Bytes BytesOf(std::string_view text)
{
  return Bytes(text.begin(), text.end());
}

// The enrollment request fits in one HTTP/2 stream. HPACK static indexes
// identify :method POST, :scheme http and the literal indexed header names.
static Bytes operator+(Bytes head, const Bytes& body)
{
  head.insert(head.end(), body.begin(), body.end());
  return head;
}
static Bytes Frame(uint8_t type, uint8_t flags, uint8_t stream, const Bytes& payload)
{
  size_t n = payload.size();
  return Bytes{uint8_t(n >> 16), uint8_t(n >> 8), uint8_t(n), type, flags, 0, 0, 0, stream} +
         payload;
}

static Bytes Post(uint8_t stream, std::string_view path, const std::string& request)
{
  Bytes headers{0x83, 0x86};
  for (auto [index, value] :
       {std::pair<uint8_t, std::string_view>{4, path}, {1, "controlplane.tailscale.com"}})
  {
    headers.push_back(index);
    headers.push_back(uint8_t(value.size()));
    headers.insert(headers.end(), value.begin(), value.end());
  }
  return Frame(1, 4, stream, headers) + Frame(0, 1, stream, BytesOf(request));
}

static std::string ReadAddress(ControlStream& io, const std::string& pub)
{
  constexpr uint8_t stream = 3;
  const auto request =
      R"({"Version":131,"NodeKey":"nodekey:)" + pub +
      R"(","Stream":true,"ReadOnly":true,"Compress":"","Hostinfo":{"Hostname":"kodi-xbox","OS":"xbox","GoArch":"386"}})";
  if (!io.Send(Post(stream, "/machine/map", request)))
    return {};
  Bytes header, body, message;
  constexpr size_t maxBytes = 1024 * 1024;
  for (unsigned frame = 0; frame < 2048; ++frame)
  {
    if (!io.Take(9, header) || !io.Take((header[0] << 16) + (header[1] << 8) + header[2], body))
      return {};
    if (header[3] == 3 || header[3] == 7)
      return {};
    if (header[3] == 4 && !(header[4] & 1) && !io.Send(Frame(4, 1, 0, {})))
      return {};
    if (header[3] != 0 || header[5] || header[6] || header[7] || header[8] != stream)
      continue;
    if ((header[4] & 8) || body.size() > maxBytes - message.size())
      return {};
    message.insert(message.end(), body.begin(), body.end());
    if (!body.empty())
    {
      uint32_t n = body.size();
      Bytes credit{0, 0, uint8_t(n >> 8), uint8_t(n)};
      if (!io.Send(Frame(8, 0, 0, credit) + Frame(8, 0, stream, credit)))
        return {};
    }
    if (message.size() >= 4)
    {
      uint32_t size =
          message[0] | (message[1] << 8) | (message[2] << 16) | (uint32_t(message[3]) << 24);
      if (!size || size > maxBytes - 4)
        return {};
      if (message.size() >= 4 + size)
      {
        json::Document doc;
        if (json::Document::ParseText({reinterpret_cast<const char*>(message.data() + 4), size}, {},
                                      &doc, nullptr) != json::Result::SUCCESS)
          return {};
        auto addresses = doc.GetRoot().GetMember("Node").GetMember("Addresses");
        for (size_t i = 0; i < addresses.CountItems(); ++i)
        {
          auto ip = addresses.GetElement(i).GetStringValue("");
          if (ip.ends_with("/32") && ip.find_first_not_of("0123456789.") == ip.size() - 3)
            return ip.substr(0, ip.size() - 3);
        }
        return {};
      }
    }
    if (header[4] & 1)
      return {};
  }
  return {};
}
static std::string Register(ControlStream& io,
                            const uint8_t* nodeKey,
                            std::string& url,
                            const std::string& followup)
{
  Bytes header, body;
  if (!io.Take(9, header) || memcmp(header.data(), "\xff\xff\xffTS", 5) || header[5] || header[6] ||
      !io.Take(header[7] * 256 + header[8], body))
    return "Tailscale did not send a node key challenge";
  const auto challenge = Member(body, "nodeKeyChallenge");
  if (challenge.size() != 72 || !challenge.starts_with("chalpub:"))
    return "Invalid node key challenge";
  uint8_t pub[32], proof[32];
  for (size_t i = 0; i < 32; ++i)
  {
    auto digits = std::string_view("0123456789abcdef");
    auto hi = digits.find(challenge[8 + 2 * i]), lo = digits.find(challenge[9 + 2 * i]);
    if (hi >= 16 || lo >= 16)
      return "Invalid node key challenge";
    pub[i] = uint8_t(hi * 16 + lo);
  }
  if (x25519(proof, nodeKey, pub, 1) || x25519_base(pub, nodeKey, 1))
    return "Invalid node key";
  std::string request =
      R"({"Version":131,"Hostinfo":{"Hostname":"kodi-xbox","OS":"xbox","GoArch":"386"},"NodeKey":"nodekey:)" +
      Hex(pub) + R"(","NodeKeyChallengeResponse":"chalresp:)" + Hex(proof) + R"("})";
  if (!followup.empty())
  {
    request.pop_back();
    request += R"(,"Followup":")" + followup + R"("})";
  }
  crypto_zero(proof, sizeof(proof));
  if (!io.Send(BytesOf("PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n") + Frame(4, 0, 0, {}) +
               Post(1, "/machine/register", request)))
    return "Registration send failed";
  Bytes response;
  for (unsigned frames = 0; frames < 64; ++frames)
  {
    if (!io.Take(9, header) || !io.Take((header[0] << 16) + (header[1] << 8) + header[2], body))
      return "Registration response interrupted";
    uint8_t type = header[3], flags = header[4];
    if (type == 7 || type == 3)
      return "Registration stream refused";
    if (type == 4 && !(flags & 1) && !io.Send(Frame(4, 1, 0, {})))
      return "Settings acknowledgement failed";
    if (header[5] || header[6] || header[7] || header[8] != 1)
      continue;
    if (type == 0)
    {
      if (flags & 8 || response.size() + body.size() > 16384)
        return "Unexpected registration response";
      response.insert(response.end(), body.begin(), body.end());
    }
    if ((type == 0 || type == 1) && (flags & 1))
    {
      auto link = Member(response, "AuthURL");
      if (link.starts_with("https://login.tailscale.com/") && link.size() < 512 &&
          link.find_first_not_of(
              "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/_-") ==
              std::string::npos)
      {
        url = std::move(link);
        return "Approve Kodi Xbox in Tailscale";
      }
      json::Document doc;
      if (json::Document::ParseText(
              {reinterpret_cast<const char*>(response.data()), response.size()}, {}, &doc,
              nullptr) == json::Result::SUCCESS &&
          doc.GetRoot().GetMember("MachineAuthorized").GetBoolValue(false))
      {
        auto ip = ReadAddress(io, Hex(pub));
        return ip.empty() ? "Device approved" : "Approved: " + ip;
      }
      return "Tailscale declined registration";
    }
  }
  return "Incomplete registration";
}

static bool LoadIdentity(std::array<uint8_t, 64>& keys)
{
  std::string folder;
  if (saves::PrepareTitleFolder(&folder) != saves::SaveResult::SUCCESS)
    return false;
  auto path = folder + "tailscale-identity.bin";
  std::vector<std::byte> existing;
  auto rc = files::ReadFileContents(path.c_str(), &existing);
  if (rc == files::Result::SUCCESS)
  {
    bool ok = existing.size() == keys.size();
    if (ok)
      memcpy(keys.data(), existing.data(), keys.size());
    crypto_zero(existing.data(), existing.size());
    return ok;
  }
  if (rc != files::Result::FILE_NOT_FOUND ||
      tls::GenerateRandom(std::as_writable_bytes(std::span(keys))) != tls::Result::SUCCESS)
    return false;
  return files::ReplaceFileContents(path.c_str(), std::as_bytes(std::span(keys))) ==
         files::Result::SUCCESS;
}

static std::string RequestRegistration(std::string& approvalUrl, const std::string& followup)
{
  approvalUrl.clear();
  tls::CertificateAuthorities authorities;
  auto rc = tls::LoadCertificateAuthorities(authorities, "Q:\\ca_bundle.pem");
  if (rc == tls::Result::FILE_UNREADABLE)
    rc = tls::LoadCertificateAuthorities(authorities, tls::DISC_CA_BUNDLE_PATH);
  if (rc != tls::Result::SUCCESS)
    return tls::DescribeResult(rc);
  tls::ClientSettings settings;
  settings.authorities = &authorities;
  settings.timeout = std::chrono::seconds(10);
  tls::Connection connection;
  rc = tls::Connect(connection, "controlplane.tailscale.com", 443, settings);
  if (rc != tls::Result::SUCCESS)
    return tls::DescribeResult(rc);

  // Tailscale's control key, also pinned in MicroLink ml_noise.c.
  constexpr uint8_t server[32] = {0x7d, 0x27, 0x92, 0xf9, 0xc9, 0x8d, 0x75, 0x3d, 0x20, 0x42, 0x47,
                                  0x15, 0x36, 0x80, 0x19, 0x49, 0x10, 0x4c, 0x24, 0x7f, 0x95, 0xea,
                                  0xc7, 0x70, 0xf8, 0xfb, 0x32, 0x15, 0x95, 0xe2, 0x17, 0x3b};
  struct Keys
  {
    std::array<uint8_t, 64> bytes{};
    std::array<uint8_t, 32> ephemeral{};
    ml_noise_state_t state{};
    ~Keys() { crypto_zero(this, sizeof(*this)); }
  } keys;
  if (!LoadIdentity(keys.bytes))
    return "Could not load or save the device identity";
  rc = tls::GenerateRandom(std::as_writable_bytes(std::span(keys.ephemeral)));
  if (rc != tls::Result::SUCCESS)
    return tls::DescribeResult(rc);
  uint8_t machinePublic[32], msg[101];
  size_t length = 0;
  if (x25519_base(machinePublic, keys.bytes.data(), 1))
    return "Invalid machine key";
  ml_noise_init(&keys.state, keys.bytes.data(), machinePublic, server, keys.ephemeral.data());
  if (ml_noise_write_msg1(&keys.state, msg, &length))
    return "Invalid control key";
  rc = tls::Send(
      connection,
      "POST /ts2021 HTTP/1.1\r\nHost: controlplane.tailscale.com\r\n"
      "Connection: Upgrade\r\nUpgrade: tailscale-control-protocol\r\nX-Tailscale-Handshake: " +
          Base64(msg, length) + "\r\nContent-Length: 0\r\n\r\n");
  if (rc != tls::Result::SUCCESS)
    return tls::DescribeResult(rc);
  std::string reply;
  for (;;)
  {
    std::array<std::byte, 512> buffer;
    size_t received = 0;
    rc = tls::Receive(connection, buffer, &received);
    if (rc != tls::Result::SUCCESS || !received)
      return "Control connection closed";
    reply.append(reinterpret_cast<const char*>(buffer.data()), received);
    const auto end = reply.find("\r\n\r\n");
    if (end != std::string::npos && reply.size() >= end + 4 + 51)
    {
      const auto* frame = reinterpret_cast<const uint8_t*>(reply.data() + end + 4);
      if (!reply.starts_with("HTTP/1.1 101 ") || memcmp(frame, "\x02\x00\x30", 3))
        return "Control upgrade rejected";
      if (ml_noise_read_msg2(&keys.state, frame + 3, 48))
        return "Control authentication failed";
      ControlStream io(connection, keys.state, Bytes(frame + 51, frame + reply.size() - end - 4));
      return Register(io, keys.bytes.data() + 32, approvalUrl, followup);
    }
    if (reply.size() > 8192)
      return "Invalid control response";
  }
}

namespace kodi::tailscale
{
std::string RequestApproval(std::string& url)
{
  return RequestRegistration(url, {});
}

namespace
{
std::mutex enrollmentMutex;
std::future<Pairing> pending;
Pairing current;
std::chrono::steady_clock::time_point expires;
bool checkingApproval = false;
std::chrono::steady_clock::time_point nextCheck;
void StartRequest(const std::string& link)
{
  checkingApproval = !link.empty();
  pending = std::async(std::launch::async,
                       [link]
                       {
                         Pairing p;
                         p.status = RequestRegistration(p.url, link);
                         return p;
                       });
}
} // namespace
void BeginPairing()
{
  std::lock_guard lock(enrollmentMutex);
  if (pending.valid())
    return;
  current = {"Contacting Tailscale...", {}};
  StartRequest({});
}
Pairing PairingStatus()
{
  std::lock_guard lock(enrollmentMutex);
  auto now = std::chrono::steady_clock::now();
  if (pending.valid() && pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
  {
    auto result = pending.get();
    // Followup long-polls can timeout while the phone is still signing in.
    if (!checkingApproval || result.status == "Device approved" ||
        result.status.starts_with("Approved: ") ||
        (!result.url.empty() && result.url != current.url))
    {
      current = std::move(result);
      expires = now + std::chrono::minutes(5);
    }
    nextCheck = now + std::chrono::seconds(2);
  }
  if (!current.url.empty() && !pending.valid())
  {
    if (now >= expires)
      current = {"Select to request another approval link", {}};
    else if (now >= nextCheck)
      StartRequest(current.url);
  }
  return current;
}
} // namespace kodi::tailscale
