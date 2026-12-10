// SPDX-License-Identifier: GPL-2.0-or-later
#include "media/video/program_stream.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>

namespace
{
using xodk::media::video::ProgramStream;
class ShortReader final : public ProgramStream::Reader
{
public:
  explicit ShortReader(const std::vector<uint8_t>& input) : bytes(input) {}
  int64_t Read(void* out, size_t n) override
  {
    n = std::min({n, position == 0 ? size_t{2} : size_t{137}, bytes.size() - position});
    std::memcpy(out, bytes.data() + position, n);
    position += n;
    return n;
  }
  int64_t Seek(int64_t offset, int origin) override
  {
    if (origin == SEEK_END)
      offset += static_cast<int64_t>(bytes.size());
    else if (origin != SEEK_SET)
      return -1;
    if (offset < 0 || static_cast<uint64_t>(offset) > bytes.size())
      return -1;
    return position = static_cast<size_t>(offset);
  }

private:
  const std::vector<uint8_t>& bytes;
  size_t position{};
};

bool CompareAt(ProgramStream& a, ProgramStream& b, double target, size_t fileSize)
{
  double landedA, landedB, audioA, audioB;
  if (!a.SeekToTime(target, &landedA) || !b.SeekToTime(target, &landedB) || landedA != landedB ||
      !a.FindSoundResumeTime(&audioA) || !b.FindSoundResumeTime(&audioB) || audioA != audioB)
    return false;
  size_t n, m;
  const auto* v = a.PeekVideo(fileSize, &n);
  const auto* w = b.PeekVideo(fileSize, &m);
  if (!n || n != m || std::memcmp(v, w, n) != 0)
    return false;
  size_t pictures = 0;
  for (size_t i = 0; i + 3 < n; ++i)
    if (!v[i] && !v[i + 1] && v[i + 2] == 1 && !v[i + 3])
    {
      if (a.TakePictureTime(i) != b.TakePictureTime(i))
        return false;
      ++pictures;
    }
  a.ConsumeVideo(n);
  b.ConsumeVideo(n);
  const auto* audio = a.PeekAudio(fileSize, &n);
  const auto* other = b.PeekAudio(fileSize, &m);
  if (!n || n != m || std::memcmp(audio, other, n) != 0)
    return false;
  a.ConsumeAudio(n);
  b.ConsumeAudio(n);
  (void)a.PeekVideo(1, &n);
  (void)b.PeekVideo(1, &m);
  return pictures && !n && !m && a.HasAudioEnded() && b.HasAudioEnded();
}

bool CheckReader(const char* path)
{
  std::ifstream in(path, std::ios::binary);
  std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
  ProgramStream pathReader, shortReader;
  using xodk::media::video::OpenResult;
  if (pathReader.Open(path) != OpenResult::SUCCESS ||
      shortReader.Open(std::make_unique<ShortReader>(bytes)) != OpenResult::SUCCESS ||
      pathReader.GetDurationSeconds() != shortReader.GetDurationSeconds() ||
      pathReader.GetAudioStartTime() != shortReader.GetAudioStartTime() ||
      pathReader.GetVideoStartTime() != shortReader.GetVideoStartTime())
    return false;
  pathReader.SetAudioKept(true);
  shortReader.SetAudioKept(true);
  for (double fraction : {0.0, 0.7, 0.2, 0.0})
    if (!CompareAt(pathReader, shortReader, fraction * pathReader.GetDurationSeconds(),
                   bytes.size()))
      return false;
  return true;
}
} // namespace

int main(int argc, char** argv)
{
  using namespace xodk::media::video;
  if (argc == 2)
    return CheckReader(argv[1]) ? 0 : 1;
  if (argc != 3)
    return 1;
  ProgramStream original, sparse;
  if (original.Open(argv[1]) != OpenResult::SUCCESS || sparse.Open(argv[2]) != OpenResult::SUCCESS)
    return 1;
  const auto close = [](double a, double b) { return std::abs(a - b) < 0.001; };
  // The fixture has 168 pictures at 24 fps. Duration ends at its last PTS.
  const bool valid = original.HasAudio() && sparse.HasAudio() &&
                     close(original.GetDurationSeconds(), 167.0 / 24) &&
                     close(original.GetDurationSeconds(), sparse.GetDurationSeconds()) &&
                     close(original.GetVideoStartTime(), sparse.GetVideoStartTime()) &&
                     close(original.GetAudioStartTime(), sparse.GetAudioStartTime());
  for (auto* stream : {&original, &sparse})
    std::printf("video %.6f audio %.6f duration %.6f\n", stream->GetVideoStartTime(),
                stream->GetAudioStartTime(), stream->GetDurationSeconds());
  return valid && CheckReader(argv[1]) && CheckReader(argv[2]) ? 0 : 1;
}
