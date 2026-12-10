// SPDX-License-Identifier: GPL-2.0-or-later
#include "network/tls/mbedtls_platform.h"
#include "network/tls/random.h"

#include <stdio.h>
#include <string.h>

#include <mbedtls/ecdh.h>
#include <mbedtls/md.h>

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
