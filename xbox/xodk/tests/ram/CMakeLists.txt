# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2026 xbmc-nxdk contributors
cmake_minimum_required(VERSION 3.20)
project(ram_probe LANGUAGES CXX)
add_executable(ram ram.cpp)
foreach(name IN ITEMS xodk c++ c++abi unwind c clang_rt.builtins)
  target_link_libraries(ram PRIVATE "${XODK_SDK}/lib/lib${name}.a")
endforeach()
