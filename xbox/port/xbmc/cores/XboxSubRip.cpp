// SPDX-License-Identifier: GPL-2.0-or-later
#include "XboxSubRip.h"

#include <algorithm>
#include <cctype>
#include <limits>

namespace
{
std::string PlainText(std::string_view line)
{
  std::string out;
  for (size_t i = 0; i < line.size(); ++i)
  {
    if (line[i] == '<')
    {
      const size_t end = line.find('>', i + 1);
      if (end != line.npos)
      {
        auto tag = line.substr(i + 1, end - i - 1);
        if (!tag.empty() && tag.front() == '/')
          tag.remove_prefix(1);
        std::string name(tag.substr(0, tag.find_first_of(" \t/")));
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (name == "i" || name == "b" || name == "u" || name == "font" || name == "br")
        {
          if (name == "br")
            out += '\n';
          i = end;
          continue;
        }
      }
    }
    if (line[i] == '&')
    {
      constexpr std::pair<std::string_view, char> entities[]{
          {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
      bool matched = false;
      for (const auto& [entity, value] : entities)
      {
        if (line.substr(i, entity.size()) == entity)
        {
          out += value;
          i += entity.size() - 1;
          matched = true;
          break;
        }
      }
      if (matched)
        continue;
    }
    out += line[i];
  }
  return out;
}

std::string_view ReadLine(std::string_view& input)
{
  const auto end = input.find_first_of("\r\n");
  const auto line = input.substr(0, end);
  input.remove_prefix(line.size());
  if (!input.empty())
  {
    const char separator = input.front();
    input.remove_prefix(1);
    if (separator == '\r' && !input.empty() && input.front() == '\n')
      input.remove_prefix(1);
  }
  return line;
}

int64_t Timestamp(std::string_view text)
{
  const auto first = text.find_first_not_of(" \t");
  if (first == text.npos || text.size() - first < 12)
    return -1;
  text.remove_prefix(first);
  if (text[2] != ':' || text[5] != ':' || (text[8] != ',' && text[8] != '.'))
    return -1;
  const auto number = [text](size_t offset, size_t length) {
    int value = 0;
    for (const char digit : text.substr(offset, length))
    {
      if (digit < '0' || digit > '9')
        return -1;
      value = value * 10 + digit - '0';
    }
    return value;
  };
  const int h = number(0, 2), m = number(3, 2), s = number(6, 2), ms = number(9, 3);
  if (h < 0 || m < 0 || m >= 60 || s < 0 || s >= 60 || ms < 0 ||
      (text.size() > 12 && text[12] != ' ' && text[12] != '\t'))
    return -1;
  return ((h * 60 + m) * 60 + s) * 1000 + ms;
}
}

bool CXboxSubRip::Load(std::string_view file)
{
  m_cues.clear();
  if (file.substr(0, 3) == "\xef\xbb\xbf")
    file.remove_prefix(3);
  while (!file.empty())
  {
    const auto line = ReadLine(file);
    const auto arrow = line.find("-->");
    if (arrow == line.npos)
      continue;
    const auto start = Timestamp(line.substr(0, arrow));
    const auto end = Timestamp(line.substr(arrow + 3));
    if (start < 0 || end <= start)
      continue;
    std::string text;
    while (!file.empty())
    {
      const auto part = ReadLine(file);
      if (part.find_first_not_of(" \t") == part.npos)
        break;
      if (!text.empty())
        text += '\n';
      text += PlainText(part);
    }
    if (!text.empty())
      m_cues.push_back({start, end, end, std::move(text)});
  }
  std::stable_sort(m_cues.begin(), m_cues.end(),
                   [](const Cue& a, const Cue& b) { return a.start < b.start; });
  int64_t latest = 0;
  for (auto& cue : m_cues)
    cue.latestEnd = latest = std::max(latest, cue.end);
  return !m_cues.empty();
}

std::string CXboxSubRip::At(int64_t position, int64_t& nextChange) const
{
  const auto future = std::upper_bound(m_cues.begin(), m_cues.end(), position,
      [](int64_t value, const Cue& cue) { return value < cue.start; });
  nextChange = future != m_cues.end() ? future->start : std::numeric_limits<int64_t>::max();
  // Prefix maxima also find longer overlapping cues after seeking backwards.
  const auto first = std::upper_bound(m_cues.begin(), future, position,
      [](int64_t value, const Cue& cue) { return value < cue.latestEnd; });
  std::string result;
  for (auto cue = first; cue != future; ++cue)
  {
    if (cue->end <= position)
      continue;
    nextChange = std::min(nextChange, cue->end);
    if (!result.empty())
      result += '\n';
    result += cue->text;
  }
  return result;
}
