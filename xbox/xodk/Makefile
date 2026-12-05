# Invoke from the repository root with make -f xbox/xodk/Makefile.
XODK_TITLE := Kodi Omega event check
XODK_SOURCES := xbox/xodk/check-events.cpp xbmc/threads/Event.cpp
XODK_BUILD_DIR := xbox/build/xodk-events
XODK_EXCEPTIONS := yes
# Omega selects the standard recursive mutex on this platform.
XODK_CXXFLAGS_EXTRA := -I$(CURDIR)/xbmc -DTARGET_WINDOWS
include $(XODK_SDK)/xodk.mk
