// SPDX-License-Identifier: MIT
// From XbFoundry/xbdk samples/mcp/http.cpp, ff78958951ab.
#pragma once

#include <string_view>

namespace kodi::web
{
// Bound nesting before parsing so a request cannot exceed the guest stack.
inline bool WithinMcpDepthLimit(std::string_view body)
{
    int depth = 0;
    bool quoted = false;
    bool escaped = false;
    for (char c : body) {
        if (quoted) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                quoted = false;
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == '[' || c == '{') {
            if (++depth > 16) {
                return false;
            }
        } else if (c == ']' || c == '}') {
            --depth;
        }
    }
    return true;
}
} // namespace kodi::web
