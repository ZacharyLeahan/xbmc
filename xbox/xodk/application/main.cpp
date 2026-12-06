// SPDX-License-Identifier: GPL-2.0-or-later
#include "application/AppEnvironment.h"
#include "application/AppParamParser.h"
#include "platform/xbmc.h"

#include <xodk/console/storage.hpp>
#include <xodk/title/title.hpp>
#include <xodk/network/network.h>

int main()
{
  namespace storage = xodk::console::storage;
  const auto titleDirectory = storage::GetDriveTarget('D');
  if (titleDirectory.empty() || !storage::MountDrive('Q', titleDirectory.c_str()))
    return 1;
  (void)storage::MountHardDiskDrives();

  const char* const args[] = {"Kodi", "--fullscreen", "--standalone"};
  CAppParamParser parser;
  parser.Parse(args, 3);
  CAppEnvironment::SetUp(parser.GetAppParams());
  XBMC_Run(true);
  CAppEnvironment::TearDown();
  if (xodk_network_is_started())
    xodk_network_shutdown();
  xodk::title::LaunchDashboard(xodk::title::DashboardPage::MAIN);
}
