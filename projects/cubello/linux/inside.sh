#!/bin/sh
# Runs in the container (build-appimage.sh).
set -e
port=$(pwd); build=$1; out=$2; version=$3; jobs=$4
log=$build/build.log
if ! { [ -f "$build/build.ninja" ] || cmake -S runtime -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNSMBW_GAME_ID=WPRE01 \
        -DCMAKE_C_COMPILER=clang-23 -DCMAKE_CXX_COMPILER=clang++-23 -DCMAKE_ASM_COMPILER=clang-23 \
        -DCMAKE_AR=/usr/bin/llvm-ar-23 -DCMAKE_RANLIB=/usr/bin/llvm-ranlib-23 \
        -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld-23 -static-libstdc++ -static-libgcc" \
        -DMKW_TRANSLATED_COMPILE_JOBS=2 -DAURORA_SDL3_PROVIDER=vendor; } > "$build/configure.log" 2>&1; then
    tail -40 "$build/configure.log"; exit 1
fi
cmake --build "$build" --target WiiCompiled --parallel "$jobs" > "$log" 2>&1 || { grep -E 'error|undefined' "$log" | head -20; tail -5 "$log"; exit 1; }
echo "built: $(objdump -T "$build/cubello" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1)"
echo "needs: $(objdump -p "$build/cubello" | awk '/NEEDED/{print $2}' | tr '\n' ' ')"
