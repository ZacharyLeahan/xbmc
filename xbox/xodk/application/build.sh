#!/usr/bin/env bash
set -euo pipefail
xbox=$(cd "$(dirname "$0")/../.." && pwd)
: "${XODK_SDK:?Set XODK_SDK to the installed XODK 0.1.8 SDK}"
: "${XODK_SOURCE:?Set XODK_SOURCE to XODK v0.1.8 sources with third_party/lwip initialized}"
src=$(python3 "$xbox/prepare.py")
out="$xbox/build/omega-xodk"
prefix=${FFMPEG_PREFIX:-"$xbox/build/xodk-ffmpeg"}
configure=()
if [[ -f "$out/CMakeCache.txt" ]]; then
  previous_src=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$out/CMakeCache.txt")
  if [[ -n "$previous_src" && ! "$previous_src" -ef "$src" ]]; then
    # prepare.py selected a new source inventory. CMake ties each cache to one source tree.
    configure+=(--fresh)
  fi
fi
cmake "${configure[@]}" -S "$src" -B "$out" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_TOOLCHAIN_FILE="$xbox/xodk/application/toolchain.cmake" \
  -DKODI_XBOX_FFMPEG_PREFIX="$prefix" "$@"
cmake --build "$out" --parallel "${JOBS:-4}"
tools="$XODK_SDK/bin"
python3 -I "$tools/check_kernel_imports.py" "$(command -v llvm-readobj)" "$out/xbmc"
python3 -I "$tools/compact_unwind_tables.py" "$out/xbmc"
llvm-objcopy --strip-debug "$out/xbmc" "$out/kodi-stripped.exe"
mkdir -p "$out/xiso"
"$tools/cxbe" "-OUT:$out/xiso/default.xbe" "-TITLE:Kodi Omega XODK" "$out/kodi-stripped.exe"
python3 "$src/scripts/configure-xbe.py" "$out/xiso/default.xbe"
for assets in media system userdata addons; do
  cmake -E copy_directory "$src/$assets" "$out/xiso/$assets"
done
