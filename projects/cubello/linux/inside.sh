#!/bin/sh
# Runs in the container (build-appimage.sh).
set -e
port=$(pwd); build=$1; out=$2; version=$3; jobs=$4
log=$build/build.log
if ! { [ -f "$build/build.ninja" ] || cmake -S runtime -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNSMBW_GAME_ID=WPRE01 \
        -DCMAKE_C_COMPILER=clang-23 -DCMAKE_CXX_COMPILER=clang++-23 -DCMAKE_ASM_COMPILER=clang-23 \
        -DCMAKE_AR=/usr/bin/llvm-ar-23 -DCMAKE_RANLIB=/usr/bin/llvm-ranlib-23 \
        -DCMAKE_EXE_LINKER_FLAGS="-fuse-ld=lld-23 -static-libstdc++ -static-libgcc" \
        -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON '-DCMAKE_INSTALL_RPATH=$ORIGIN/../lib' -DMKW_TRANSLATED_COMPILE_JOBS=2 -DAURORA_SDL3_PROVIDER=vendor; } > "$build/configure.log" 2>&1; then
    tail -40 "$build/configure.log"; exit 1
fi
cmake --build "$build" --target WiiCompiled --parallel "$jobs" > "$log" 2>&1 || { grep -E 'error|undefined' "$log" | head -20; tail -5 "$log"; exit 1; }
echo "built: $(objdump -T "$build/cubello" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1)"
echo "needs: $(objdump -p "$build/cubello" | awk '/NEEDED/{print $2}' | tr '\n' ' ')"

# The package holds the launcher and its kit (launcher/make_kit.py): nothing made from the game.
app=$build/AppDir
rm -rf "$app"
python3 projects/cubello/launcher/make_kit.py linux "$build" "$app" --version "$version" --llvm "$5" --translator "$6" --dtk "$7"
cp projects/cubello/linux/cubello.desktop projects/cubello/linux/cubello.svg "$app/"
ln -s launcher "$app/AppRun"
export ARCH=x86_64 VERSION="$version"
/appimagetool --appimage-extract-and-run --no-appstream "$app" "$out/Cubello-$version-x86_64.AppImage" > "$build/package.log" 2>&1 || { tail -20 "$build/package.log"; exit 1; }
ls -l "$out/Cubello-$version-x86_64.AppImage"
