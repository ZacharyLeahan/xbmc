// SPDX-License-Identifier: GPL-2.0-or-later
#include "media/video/program_stream.h"

#include <cmath>
#include <cstdio>

int main(int argc, char** argv)
{
  using namespace xodk::media::video;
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
  return valid ? 0 : 1;
}
