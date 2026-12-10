# Invoke from the repository root with make -f xbox/xodk/Makefile.
ifeq ($(CHECK),memory)
XODK_TITLE := Kodi Omega memory check
XODK_SOURCES := xbox/xodk/check-memory-mapping.cpp
XODK_BUILD_DIR := xbox/build/xodk-memory-$(if $(filter yes,$(USE_PORT_FIX)),port,sdk)
XODK_CXXFLAGS_EXTRA := -I$(XODK_SOURCE)/src -I$(XODK_SOURCE)/src/runtime/win32/include
ifeq ($(USE_PORT_FIX),yes)
XODK_SOURCES += xbox/port/xbmc/platform/xbox/XodkMemoryMapping.cpp
endif
else ifeq ($(CHECK),netif)
XODK_TITLE := XODK virtual interface check
XODK_SOURCES := xbox/xodk/check-virtual-interface.cpp
XODK_BUILD_DIR := xbox/build/xodk-netif
XODK_CXXFLAGS_EXTRA := -I$(XODK_SOURCE)/src -I$(XODK_SOURCE)/src/runtime/win32/include \
  -I$(XODK_SOURCE)/src/network/lwip_port/include -I$(XODK_SOURCE)/third_party/lwip/src/include
else ifeq ($(CHECK),ram)
XODK_TITLE := Kodi Memory Check
XODK_SOURCES := xbox/xodk/tests/ram/ram.cpp
XODK_MEMORY_128MB ?= yes
XODK_BUILD_DIR := xbox/build/xodk-ram-$(XODK_MEMORY_128MB)
else
XODK_TITLE := Kodi Omega event check
XODK_SOURCES := xbox/xodk/check-events.cpp xbox/port/xbmc/threads/Event.cpp
XODK_BUILD_DIR := xbox/build/xodk-events
XODK_EXCEPTIONS := yes
# Exercise the same condition variable and recursive mutex as the Xbox application.
XODK_CXXFLAGS_EXTRA := -I$(CURDIR)/xbox/port/xbmc -I$(CURDIR)/xbmc -DTARGET_WINDOWS
endif
include $(XODK_SDK)/xodk.mk
