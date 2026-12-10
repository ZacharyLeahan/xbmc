# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2026 xbmc-nxdk contributors
# Minimal public-SDK test. The Kodi application has its own toolchain.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(XODK_SDK "$ENV{XODK_SDK}")
set(CMAKE_CXX_COMPILER "${XODK_SDK}/bin/xodk-c++")
find_program(CMAKE_AR llvm-ar REQUIRED)
set(CMAKE_CXX_LINK_EXECUTABLE "\"${XODK_SDK}/bin/xodk-link\" -stack:524288 -out:<TARGET> <OBJECTS> <LINK_LIBRARIES>")
