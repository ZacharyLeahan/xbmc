#!/usr/bin/env bash
set -euo pipefail
xbox=$(cd "$(dirname "$0")/../.." && pwd)
: "${XODK_SDK:?Set XODK_SDK to the installed XODK 0.1.11 SDK}"
: "${XODK_SOURCE:?Set XODK_SOURCE to XODK v0.1.11 sources with third_party/lwip initialized}"
src=$(python3 "$xbox/prepare.py")
out="$xbox/build/omega-xodk"
prefix=${FFMPEG_PREFIX:-"$xbox/build/xodk-ffmpeg"}
# CMake caches compiler flags containing the SDK and source include paths.
sdk_inputs=$(printf '%s\n' "$(cd "$XODK_SDK" && pwd -P)" "$(cd "$XODK_SOURCE" && pwd -P)")
configure=()
if [[ -f "$out/CMakeCache.txt" ]]; then
  previous_src=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$out/CMakeCache.txt")
  if [[ ! "$previous_src" -ef "$src" || ! -f "$out/.xodk-inputs" || "$(cat "$out/.xodk-inputs")" != "$sdk_inputs" ]]; then
    configure+=(--fresh)
  fi
fi
cmake "${configure[@]}" -S "$src" -B "$out" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_TOOLCHAIN_FILE="$xbox/xodk/application/toolchain.cmake" \
  -DKODI_XBOX_FFMPEG_PREFIX="$prefix" "$@"
printf '%s\n' "$sdk_inputs" > "$out/.xodk-inputs"
cmake --build "$out" --parallel "${JOBS:-4}"
tools="$XODK_SDK/bin"
python3 -I "$tools/check_kernel_imports.py" "$(command -v llvm-readobj)" "$out/xbmc"
python3 -I "$tools/compact_unwind_tables.py" "$out/xbmc"
llvm-objcopy --strip-debug "$out/xbmc" "$out/kodi-stripped.exe"
mkdir -p "$out/xiso"
"$tools/cxbe" "-OUT:$out/xiso/default.xbe" "-TITLE:Kodi Omega XODK" -LIMIT64MB:no "$out/kodi-stripped.exe"
cp "$XODK_SDK/share/certificates/mozilla_ca_bundle.pem" "$out/xiso/ca_bundle.pem"
# copy_directory keeps removed assets in incremental packages.
cmake -E rm -rf "$out/xiso/addons/webinterface.default/voice-v1" "$out/xiso/addons/webinterface.default/voice-worker.js"
for assets in media system userdata addons; do
  cmake -E copy_directory "$src/$assets" "$out/xiso/$assets"
done
