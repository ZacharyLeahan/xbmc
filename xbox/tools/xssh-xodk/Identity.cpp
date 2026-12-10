// SPDX-License-Identifier: GPL-2.0-or-later
#include "network/tls/mbedtls_platform.h"
#include "network/tls/random.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mbedtls/ecdh.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/rsa.h>

// Keep the device provisioning scalar on the console. Only its public point is exported.
extern "C" int KodiNgrokIdentityPassword(char pass[65])
{
  using namespace xodk::network::tls;
  if (!StartMbedTls())
    return false;
  mbedtls_ecp_group group;
  mbedtls_ecp_group_init(&group);
  mbedtls_ecp_point point;
  mbedtls_ecp_point_init(&point);
  mbedtls_mpi scalar, shared;
  mbedtls_mpi_init(&scalar);
  mbedtls_mpi_init(&shared);
  unsigned char raw[32]{}, pub[65]{}, peer[65]{}, secret[32]{};
  bool ok = false;
  size_t used = 0;
  FILE* f = nullptr;
  if (mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1))
    goto done;
  f = fopen("Q:\\ngrok-device.bin", "rb");
  if (!f)
  {
    if (mbedtls_ecp_gen_keypair(&group, &scalar, &point, GenerateRandomBytes, nullptr) ||
        mbedtls_mpi_write_binary(&scalar, raw, sizeof raw) ||
        mbedtls_ecp_point_write_binary(&group, &point, MBEDTLS_ECP_PF_UNCOMPRESSED, &used, pub,
                                       sizeof pub))
      goto done;
    f = fopen("Q:\\ngrok-device.bin", "wb");
    if (!f || fwrite(raw, 1, 32, f) != 32)
      goto done;
    fclose(f);
    f = fopen("Q:\\ngrok-device.pub", "wb");
    if (!f || fwrite(pub, 1, used, f) != used)
      goto done;
    goto done;
  }
  if (fread(raw, 1, 32, f) != 32 || mbedtls_mpi_read_binary(&scalar, raw, 32))
    goto done;
  fclose(f);
  f = fopen("Q:\\ngrok-peer.pub", "rb");
  if (!f || fread(peer, 1, 65, f) != 65)
    goto done;
  if (mbedtls_ecp_point_read_binary(&group, &point, peer, 65) ||
      mbedtls_ecp_check_pubkey(&group, &point) ||
      mbedtls_ecdh_compute_shared(&group, &shared, &point, &scalar, GenerateRandomBytes, nullptr) ||
      mbedtls_mpi_write_binary(&shared, secret, 32))
    goto done;
  if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), secret, 32,
                      (const unsigned char*)"Kodi ngrok provisioning v1", 26, raw))
    goto done;
  for (unsigned i = 0; i < 32; i++)
    sprintf(pass + i * 2, "%02x", raw[i]);
  ok = true;
done:
  if (f)
    fclose(f);
  mbedtls_mpi_free(&scalar);
  mbedtls_mpi_free(&shared);
  mbedtls_ecp_point_free(&point);
  mbedtls_ecp_group_free(&group);
  return ok;
}

extern "C" int mbedtls_hardware_poll(void*, unsigned char* out, size_t size, size_t* written)
{
  *written = 0;
  if (!xodk::network::tls::StartMbedTls() ||
      xodk::network::tls::GenerateRandomBytes(nullptr, out, size))
    return -1;
  *written = size;
  return 0;
}
extern "C" int KodiNgrokRandom(unsigned char* bytes, size_t length)
{
  using namespace xodk::network::tls;
  return StartMbedTls() && GenerateRandomBytes(nullptr, bytes, length) == 0;
}

// The SSH string format uses unsigned big-endian lengths and signed mpints.
static void WriteLength(unsigned char*& out, size_t n)
{
  *out++ = 0;
  *out++ = 0;
  *out++ = static_cast<unsigned char>(n >> 8);
  *out++ = static_cast<unsigned char>(n);
}

static bool WriteInteger(unsigned char*& out, const mbedtls_mpi& number)
{
  const size_t size = mbedtls_mpi_size(&number);
  if (size == 0 || size > 1024)
    return false;
  const bool pad = mbedtls_mpi_bitlen(&number) % 8 == 0;
  WriteLength(out, size + pad);
  if (pad)
    *out++ = 0;
  if (mbedtls_mpi_write_binary(&number, out, size))
    return false;
  out += size;
  return true;
}

// Called serially by the LAN web listener after TV authorization.
// output must hold two 1024-byte SSH integers plus their headers.
extern "C" int KodiNgrokPublicKey(unsigned char output[2080])
{
  using namespace xodk::network::tls;
  if (!StartMbedTls())
    return 0;
  auto* pem = static_cast<unsigned char*>(calloc(8192, 1));
  if (!pem)
    return 0;
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  char password[65]{};
  int result = 0;
  FILE* file = fopen("Q:\\ngrok-identity.pem", "rb");
  bool legacy = file != nullptr;
  if (!legacy && errno == ENOENT)
    file = fopen("Q:\\ngrok-local.pem", "rb");
  if (file)
  {
    size_t n = fread(pem, 1, 8191, file);
    fclose(file);
    if (n == 8191 || (legacy && !KodiNgrokIdentityPassword(password)))
      goto done;
    if (mbedtls_pk_parse_key(&key, pem, n + 1, legacy ? (unsigned char*)password : nullptr,
                             strlen(password), GenerateRandomBytes, nullptr))
      goto done;
  }
  else
  {
    if (errno != ENOENT || mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_RSA)) ||
        mbedtls_rsa_gen_key(mbedtls_pk_rsa(key), GenerateRandomBytes, nullptr, 2048, 65537) ||
        mbedtls_pk_write_key_pem(&key, pem, 8192))
      goto done;
    FILE* temp = fopen("Q:\\ngrok-local.tmp", "wb");
    if (!temp)
      goto done;
    size_t n = strlen((char*)pem);
    bool saved = fwrite(pem, 1, n, temp) == n;
    if (fclose(temp) || !saved || rename("Q:\\ngrok-local.tmp", "Q:\\ngrok-local.pem"))
    {
      remove("Q:\\ngrok-local.tmp");
      goto done;
    }
  }
  if (mbedtls_pk_can_do(&key, MBEDTLS_PK_RSA))
  {
    mbedtls_mpi modulus, exponent;
    mbedtls_mpi_init(&modulus);
    mbedtls_mpi_init(&exponent);
    unsigned char* cursor = output;
    WriteLength(cursor, 7);
    memcpy(cursor, "ssh-rsa", 7);
    cursor += 7;
    if (!mbedtls_rsa_export(mbedtls_pk_rsa(key), &modulus, nullptr, nullptr, nullptr, &exponent) &&
        WriteInteger(cursor, exponent) && WriteInteger(cursor, modulus))
      result = cursor - output;
    mbedtls_mpi_free(&modulus);
    mbedtls_mpi_free(&exponent);
  }
done:
  mbedtls_platform_zeroize(password, sizeof(password));
  mbedtls_platform_zeroize(pem, 8192);
  free(pem);
  mbedtls_pk_free(&key);
  return result;
}
