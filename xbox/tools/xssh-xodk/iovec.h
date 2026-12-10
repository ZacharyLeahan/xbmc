// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stddef.h>

// libssh2 uses these spans internally. XODK's public socket headers omit iovec.
struct iovec
{
  void* iov_base;
  size_t iov_len;
};
