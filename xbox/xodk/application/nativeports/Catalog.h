// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>
#include <vector>

namespace KODI::Xbox::NativePorts
{
struct Release
{
  const char *title, *platform, *romExtension, *romSha1, *cartridgeCrc;
  unsigned romSize;
  const char* repository;
  std::string tag, asset, zipSha256;
  unsigned zipSize;
  const char* launcher;
  std::string launcherSha256;
  const char* companion;
  std::string installDir;
  const char *romSetting, *instructions;
  const char *id, *packageRoot;
  unsigned titleId;
  const char *versionLabel, *description, *buildHelp;
  unsigned minimumMiB;
  const char* dataFolder;
  bool includesDocumentation;
  std::vector<std::string> userFiles, userDirectories;
  std::string archiveRoot, notes;
};

// The executable defines supported layouts. releases.json pins the compatible
// package for each recipe and can be refreshed independently of Kodi.
inline const Release catalogV1[] = {
    {.title = "Snowboard Kids 2 (USA)",
     .platform = "Nintendo 64",
     .romExtension = ".z64",
     .romSha1 = "5ce896fd64276948bc2b8cccd8cd51c25a9f32aa",
     .cartridgeCrc = "930c29ea",
     .romSize = 16777216,
     .repository = "ZacharyLeahan/snowboardkids2-recomp-nxdk",
     .launcher = "default.xbe",
     .companion = "game.xbe",
     .installDir = R"(E:\KodiPorts\SK2)",
     .romSetting = R"(E:\UDATA\534B3202\launcher-rom.txt)",
     .instructions =
         "https://github.com/ZacharyLeahan/snowboardkids2-recomp-nxdk/blob/"
         "xbox-launcher-v0.1.0/xbox/README.md#rom-free-launcher-and-local-gameplay-build",
     .id = "sk2",
     .versionLabel = "Xbox port · race mods",
     .description = "Play with a race mod selector.",
     .buildHelp = "On your computer, follow the project’s XODK instructions to prepare your USA "
                  "ROM with --mod-recompiler. Build the game with make -f xbox/xodk/Makefile -j8 "
                  "local-game. Copy build-xbox/xodk-game/game.xbe to your Xbox."},
    {.title = "Super Mario War",
     .platform = "Xbox",
     .repository = "ZacharyLeahan/supermariowar-xbox",
     .launcher = "default.xbe",
     .installDir = R"(E:\KodiPorts\SMW)",
     .id = "smw",
     .packageRoot = "SuperMarioWar",
     .titleId = 0x534d5732,
     .dataFolder = "data"},
    {.title = "Neverball",
     .platform = "Xbox",
     .repository = "ZacharyLeahan/neverball-nxdk",
     .launcher = "default.xbe",
     .installDir = R"(E:\KodiPorts\Neverball)",
     .id = "neverball",
     .packageRoot = "Neverball",
     .titleId = 0xffff0002,
     .minimumMiB = 128,
     .dataFolder = "Neverball",
     .includesDocumentation = true,
     .userFiles = {"neverballrc", "xbox-launcher.txt"},
     .userDirectories = {"Scores", "Replays", "Screenshots"}}};
} // namespace KODI::Xbox::NativePorts
