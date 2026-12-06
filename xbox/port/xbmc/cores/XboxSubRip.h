// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

class CXboxSubRip
{
public:
  bool Load(std::string_view file);
  // The text stays valid from position up to the next start or end timestamp.
  std::string At(int64_t position, int64_t& nextChange) const;

private:
  struct Cue
  {
    int64_t start, end, latestEnd;
    std::string text;
  };
  std::vector<Cue> m_cues;
};
