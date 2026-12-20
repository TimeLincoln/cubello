#!/bin/sh
# Configure the Windows cross-build in native-build-windows.  LLVM_MINGW=<Linux-hosted llvm-mingw> configure.sh
set -e
cd "$(dirname "$0")/../../.."
: "${LLVM_MINGW:?set LLVM_MINGW to an unpacked llvm-mingw (ucrt, for Linux x86_64)}"
cmake -S runtime -B native-build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DNSMBW_GAME_ID=WPRE01 \
    -DCMAKE_TOOLCHAIN_FILE="$PWD/projects/cubello/windows/toolchain.cmake" -DLLVM_MINGW="$LLVM_MINGW" \
    -DBUILD_SHARED_LIBS=OFF -DAURORA_SDL3_PROVIDER=vendor -DAURORA_SDL3_LIBUSB=OFF \
    -DAURORA_DAWN_PROVIDER=package -DAURORA_DAWN_LINKAGE=shared
