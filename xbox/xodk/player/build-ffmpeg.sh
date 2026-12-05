#!/usr/bin/env bash
set -eu
# Run from the repository root with a clean FFmpeg n9.1 source directory.
export sdk=$(cd "${XODK_SDK:?Set XODK_SDK to the extracted SDK}" && pwd)
export XODK_PLAYER_CC=${XODK_PLAYER_CC:-clang}
prefix=${FFMPEG_PREFIX:-"$PWD/xbox/build/xodk-ffmpeg"}
wrapper="$PWD/xbox/xodk/player/ffmpeg-cc"
assembler="$PWD/xbox/xodk/player/ffmpeg-nasm"
idct_patch="$PWD/xbox/xodk/player/pentium3-idct.patch"
cd "${1:?Supply the path to the extracted FFmpeg source}"
# Current FFmpeg's 32-bit SIMD IDCT requires SSE2. Restore its MMX path
# for MPEG-4 on Pentium III, including when rebuilding an already-patched tree.
if patch -p1 --force --forward --dry-run --silent < "$idct_patch"; then
    patch -p1 --forward --silent < "$idct_patch"
elif ! patch -p1 --force --reverse --dry-run --silent < "$idct_patch"; then
    echo "The Pentium III IDCT patch requires a compatible FFmpeg n9.1 source tree." >&2
    exit 1
fi
./configure --prefix="$prefix" --arch=x86 --cpu=pentium3 --target-os=none --enable-cross-compile --cc="$wrapper" --ar=llvm-ar --nm=llvm-nm --ranlib=llvm-ranlib --disable-everything --disable-autodetect --disable-network --disable-programs --disable-doc --disable-debug --disable-pthreads --disable-w32threads --disable-os2threads --enable-x86asm --x86asmexe="$assembler" --disable-amd3dnow --disable-amd3dnowext --disable-runtime-cpudetect --disable-inline-asm --disable-sse2 --disable-avdevice --disable-avfilter --enable-swscale --disable-swresample --enable-decoder=mpeg4,mp3float --enable-parser=mpeg4video,mpegaudio --enable-demuxer=avi --disable-symver
sed -i 's/^#define HAVE_ALIGNED_MALLOC 1$/#define HAVE_ALIGNED_MALLOC 0/' config.h
make -j"${JOBS:-4}" install
