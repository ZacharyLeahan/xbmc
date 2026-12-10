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
  # Keep the pinned upstream checkout pristine. XODK reports entropy failures,
  # and all raw lwIP driver calls run under its core lock.
  set(driver "${CMAKE_CURRENT_BINARY_DIR}/wireguard")
  file(COPY "${wg}/" DESTINATION "${driver}")
  foreach(source wireguard.c wireguard.h wireguard-platform.h wireguardif.c)
    configure_file("${wg}/${source}" "${driver}/${source}" COPYONLY)
  endforeach()
  find_package(Git REQUIRED)
  execute_process(COMMAND "${GIT_EXECUTABLE}" apply --no-index --unidiff-zero --whitespace=nowarn
                  "${CMAKE_CURRENT_SOURCE_DIR}/wireguard-xodk.patch"
                  WORKING_DIRECTORY "${driver}" COMMAND_ERROR_IS_FATAL ANY)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS wireguard-xodk.patch)
  target_include_directories(xbox_tailcontrol BEFORE PRIVATE "${driver}" platform
    "${XODK_SOURCE}/src/network/lwip_port/include" "${XODK_SOURCE}/third_party/lwip/src/include")
  FetchContent_Declare(cjson_source
    GIT_REPOSITORY https://github.com/DaveGamble/cJSON.git
    GIT_TAG c859b25da02955fef659d658b8f324b5cde87be3
    SOURCE_SUBDIR unused)
  FetchContent_MakeAvailable(cjson_source)
  target_include_directories(xbox_tailcontrol PRIVATE "${cjson_source_SOURCE_DIR}" "${component}/include")
  target_sources(xbox_tailcontrol PRIVATE RelayTraffic.cpp Interface.cpp HttpFilter.c
    "${component}/src/ml_routes.c" "${cjson_source_SOURCE_DIR}/cJSON.c")
  target_sources(xbox_tailcontrol PRIVATE WireGuardPlatform.cpp "${driver}/wireguard.c"
    "${driver}/wireguardif.c" "${driver}/wireguard-filter.c")
  target_sources(xbox_tailcontrol PRIVATE Enrollment.cpp Relay.cpp "${component}/src/nacl_box.c")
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
