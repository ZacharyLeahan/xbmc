# Invoke from the repository root.
XODK_TITLE := Kodi XODK playback
XODK_SOURCES := xbox/xodk/player/player.cpp xbox/port/xbmc/cores/XboxMP4.cpp
XODK_BUILD_DIR := xbox/build/xodk-player
XODK_THREAD_STACK_SIZE := 524288
XODK_EXCEPTIONS := yes
FFMPEG_PREFIX ?= $(CURDIR)/xbox/build/xodk-ffmpeg
XODK_CXXFLAGS_EXTRA := -std=gnu++23 -DXODK=1 -I$(CURDIR)/xbox/xodk/player -I$(CURDIR)/xbox/port/xbmc/cores -I$(FFMPEG_PREFIX)/include
XODK_LIBRARIES_EXTRA := $(addprefix $(FFMPEG_PREFIX)/lib/lib,avformat.a avcodec.a avutil.a)
include $(XODK_SDK)/xodk.mk
