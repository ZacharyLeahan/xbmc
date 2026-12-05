/*
 *  Copyright (C) 2005-2018 Team Kodi
 *  This file is part of Kodi - https://kodi.tv
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  See LICENSES/README.md for more information.
 */

#pragma once

#ifdef XODK
#include <assert.h>
#include <stdint.h>
#include <time.h>
extern "C" char* strptime(const char*, const char*, struct tm*);
#include <stdio.h>
#include <strings.h>
#include <sys/types.h>
#include <windows.h>
#define __stat64 stat
#define _S_IFDIR S_IFDIR
#define _S_IFREG S_IFREG
#define PIXEL_ASHIFT 24
#define PIXEL_RSHIFT 16
#define PIXEL_GSHIFT 8
#define PIXEL_BSHIFT 0
#define strcmpi strcasecmp
#else
#include "../win32/PlatformDefs.h"

#define strcmpi stricmp
#define unlink remove
#endif

#include <sys/stat.h>

#define SOCKET int
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
