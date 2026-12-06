// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
namespace XFILE { class CFile; }

// Locate the optional title image without reading the whole executable.
bool FindXboxTitleImage(XFILE::CFile& file, uint32_t& offset, uint32_t& length);
