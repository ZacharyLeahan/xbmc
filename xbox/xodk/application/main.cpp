// SPDX-License-Identifier: GPL-2.0-or-later
#include "application/AppEnvironment.h"
#include "application/AppParamParser.h"
#include "platform/xbmc.h"
#include "XboxDashboard.h"
#include "platform/xbox/XodkTitle.h"

#include <cstdio>

#include <xodk/console/storage.hpp>
#include <xodk/title/title.hpp>
#include <xodk/network/network.h>

int main()
{
  namespace storage = xodk::console::storage;
  const auto titleDirectory = storage::GetDriveTarget('D');
  if (titleDirectory.empty() || !storage::MountDrive('Q', titleDirectory.c_str()))
    return 1;
  // XODK starts D: in the running title's directory. Kodi addresses its
  // assets through Q: and uses D: for optical media, including when launched
  // from the hard disk.
  if (storage::UnmountDrive('D'))
    (void)storage::MountDrive('D', "\\Device\\CdRom0");
  (void)storage::MountHardDiskDrives();

  const char* const args[] = {"Kodi", "--fullscreen", "--standalone"};
  CAppParamParser parser;
  parser.Parse(args, 3);
  CAppEnvironment::SetUp(parser.GetAppParams());
  std::remove("Q:\\exit.log");
  XBMC_Run(true);
  // The regular log closes during teardown. Keep the final dashboard handoff
  // observable on consoles that cannot return to the launcher.
  auto checkpoint = [](const char* message) {
    if (auto* file = std::fopen("Q:\\exit.log", "a"))
    {
      std::fprintf(file, "%s\n", message);
      std::fclose(file);
    }
  };
  checkpoint("Application cleanup complete");
  CAppEnvironment::TearDown();
  checkpoint("Environment teardown complete");
  if (xodk_network_is_started())
    xodk_network_shutdown();
  checkpoint("Network shutdown complete");
  if (KODI_XBOX_DASHBOARD_PATH[0])
  {
    checkpoint(KODI_XBOX_DASHBOARD_PATH);
    (void)KODI::Xbox::LaunchTitle(KODI_XBOX_DASHBOARD_PATH);
    checkpoint("Configured dashboard launch failed");
  }
  checkpoint("Launching system dashboard");
  xodk::title::LaunchDashboard(xodk::title::DashboardPage::MAIN);
}
