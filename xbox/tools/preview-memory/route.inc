  static int cycle = 1;
  static int phase = 0;
  using PreviewClock = std::chrono::steady_clock;
  static auto due = PreviewClock::now() + std::chrono::seconds(2);
  const int window = GetActiveWindow();
  if (cycle <= 30 && PreviewClock::now() >= due && !IsWindowActive(WINDOW_DIALOG_BUSY) &&
      (window == WINDOW_HOME || window == WINDOW_PROGRAMS))
  {
    due = PreviewClock::now() + std::chrono::milliseconds(700);
    auto selectItem = [&](int index)
    {
      CGUIMessage select(GUI_MSG_ITEM_SELECT, WINDOW_PROGRAMS, 500, index);
      SendMessage(select, WINDOW_PROGRAMS);
    };
    auto sample = [&](const char* stage)
    {
      CGUIMessage selected(GUI_MSG_ITEM_SELECTED, WINDOW_PROGRAMS, 500);
      if (window == WINDOW_PROGRAMS)
        SendMessage(selected, WINDOW_PROGRAMS);
      KODI::MEMORY::MemoryStatus memory{};
      KODI::MEMORY::GetMemoryStatus(&memory);
      CLog::Log(LOGNOTICE, "PreviewQA cycle={} stage={} window={} item={} freeKiB={} texBytes={}",
                cycle, stage, window, selected.GetParam1(), memory.availPhys / 1024, QaTextureBytes());
      QaSnapshot(cycle, phase);
    };
    switch (phase++)
    {
      case 0:
        ActivateWindow(WINDOW_PROGRAMS, "consoles://platforms/all/");
        break;
      case 1:
      {
        CGUIMessage view(GUI_MSG_CHANGE_VIEW_MODE, 0, 0, 500);
        SendMessage(view, WINDOW_PROGRAMS);
        CGUIMessage focus(GUI_MSG_SETFOCUS, WINDOW_PROGRAMS, 500);
        SendMessage(focus, WINDOW_PROGRAMS);
        selectItem(2);
        due += std::chrono::seconds(3);
        break;
      }
      case 2: sample("A1"); break;
      case 3: sample("A2"); break;
      case 4:
        selectItem(4);
        due += std::chrono::seconds(3);
        break;
      case 5: sample("B1"); break;
      case 6: sample("B2"); break;
      case 7:
        ActivateWindow(WINDOW_HOME);
        due += std::chrono::seconds(1);
        break;
      case 8:
        sample("Home");
        phase = 0;
        ++cycle;
        break;
    }
  }
