cmake_minimum_required(VERSION 3.20)
project(xbox_tailcontrol C)
include(FetchContent)
FetchContent_Declare(microlink
  GIT_REPOSITORY https://github.com/CamM2325/microlink.git
  GIT_TAG ebfd26ac770422f84492756efc298a11363d0f30
  SOURCE_SUBDIR unused)
FetchContent_MakeAvailable(microlink)
set(component "${microlink_SOURCE_DIR}/components/microlink")
set(wg "${component}/components/wireguard_lwip/src")
set(ref "${wg}/crypto/refc")
add_library(xbox_tailcontrol noise.c "${wg}/crypto.c" "${ref}/x25519.c"
  "${ref}/chacha20poly1305.c" "${ref}/chacha20.c" "${ref}/blake2s.c"
  "${ref}/poly1305-donna.c")
target_include_directories(xbox_tailcontrol PRIVATE "${component}/src" "${ref}" "${wg}")
if(KODI_XODK)
  enable_language(CXX)
  target_sources(xbox_tailcontrol PRIVATE Enrollment.cpp)
  target_compile_features(xbox_tailcontrol PRIVATE cxx_std_20)
  if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_executable(tailcontrol_probe control_probe.cpp)
    target_compile_features(tailcontrol_probe PRIVATE cxx_std_20)
    target_include_directories(tailcontrol_probe PRIVATE "${wg}" "${ref}" "${component}/src")
    target_link_libraries(tailcontrol_probe PRIVATE xbox_tailcontrol)
    foreach(lib xodk c++ c++abi unwind c clang_rt.builtins)
      target_link_libraries(tailcontrol_probe PRIVATE "${XODK_SDK}/lib/lib${lib}.a")
    endforeach()
  endif()
endif()
