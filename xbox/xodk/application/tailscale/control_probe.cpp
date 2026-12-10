#include "Enrollment.h"

#include <cstdio>

#include <xodk/network/network.h>
#include <xodk/title/title.h>
int main()
{
  std::string url;
  auto result = xodk_network_initialize(nullptr) ? "Network unavailable"
                                                 : kodi::tailscale::RequestApproval(url);
  if (FILE* f = fopen("D:\\tailcontrol-test.txt", "w"))
  {
    fprintf(f, "%s\n", result.c_str());
    fclose(f);
  }
  xodk_title_launch_dashboard(XODK_TITLE_DASHBOARD_PAGE_MAIN);
}
