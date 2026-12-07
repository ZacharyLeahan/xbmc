#!/usr/bin/env bash
set -euo pipefail
xbox=$(cd "$(dirname "$0")" && pwd)
src=$(python3 "$xbox/prepare.py")
revision=$(python3 "$src/scripts/bootstrap-nxdk.py" --print-revision)
export NXDK_DIR="${NXDK_DIR:-$xbox/build/nxdk-${revision:0:8}}"
if [[ ! -d "$NXDK_DIR" || -f "$NXDK_DIR/.kodi-toolchain.json" ]]; then
  python3 "$src/scripts/bootstrap-nxdk.py" --directory "$NXDK_DIR"
fi
export PATH="$NXDK_DIR/bin:$PATH"
if [[ ! -f "$NXDK_DIR/lib/libnxdk.lib" ]]; then
  make -C "$NXDK_DIR" NXDK_ONLY=y -j"${JOBS:-4}"
fi
if [[ ! -x "$NXDK_DIR/tools/cxbe/cxbe" || ! -x "$NXDK_DIR/tools/extract-xiso/build/extract-xiso" ]]; then
  make -C "$NXDK_DIR" tools -j"${JOBS:-4}"
fi
export MSYS2_ARG_CONV_EXCL="${MSYS2_ARG_CONV_EXCL:+$MSYS2_ARG_CONV_EXCL;}/safeseh:"
build="$xbox/build/$(basename "$src")-nxdk-${revision:0:8}"
options=()
if [[ "$(uname -s)" = MSYS* ]]; then
  # Clang emits drive-letter paths in depfiles; MSYS make parses the colon as a target.
  options+=("-DCMAKE_DEPENDS_USE_COMPILER=OFF")
fi
cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release "${options[@]}" \
  -DCMAKE_TOOLCHAIN_FILE="$NXDK_DIR/share/toolchain-nxdk.cmake" "$@"
cmake --build "$build" --parallel "${JOBS:-4}"
