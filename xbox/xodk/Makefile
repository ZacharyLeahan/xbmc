# Invoke from the repository root with make -f xbox/xodk/Makefile.
XODK_TITLE := Kodi Omega event check
XODK_SOURCES := xbox/xodk/check-events.cpp xbox/port/xbmc/threads/Event.cpp
XODK_BUILD_DIR := xbox/build/xodk-events
XODK_EXCEPTIONS := yes
# Exercise the same condition variable and recursive mutex as the Xbox application.
XODK_CXXFLAGS_EXTRA := -I$(CURDIR)/xbox/port/xbmc -I$(CURDIR)/xbmc -DTARGET_WINDOWS
include $(XODK_SDK)/xodk.mk
