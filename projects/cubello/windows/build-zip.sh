#!/bin/sh
# Build the Windows package.  build-zip.sh VERSION OUTPUT_DIR
# Needs generated/ (projects/cubello/tools/translate.sh) and a configured native-build-windows (configure.sh), and
#   LLVM_MINGW          the unpacked llvm-mingw it was configured with (runs here)
#   LLVM_MINGW_WINDOWS  the same release for Windows x86_64 (goes in the package)
#   TRANSLATOR          Translator.Cli.exe published for win-x64, self-contained and as one file
#   DTK                 decomp-toolkit's dtk for Windows x86_64
# Nothing of the game is packed: the launcher makes it from the player's own WAD.
set -e
version=${1:?usage: build-zip.sh VERSION OUTPUT_DIR}; mkdir -p "${2:?usage: build-zip.sh VERSION OUTPUT_DIR}"; out=$(cd "$2" && pwd)
for f in "${LLVM_MINGW:?}" "${LLVM_MINGW_WINDOWS:?}" "${TRANSLATOR:?}" "${DTK:?}"; do [ -e "$f" ] || { echo "not there: $f"; exit 1; }; done
llvm=$(realpath "$LLVM_MINGW"); cc=$(realpath "$LLVM_MINGW_WINDOWS"); translator=$(realpath "$TRANSLATOR"); dtk=$(realpath "$DTK")
cd "$(dirname "$0")/../../.."
cmake --build native-build-windows --target WiiCompiled --parallel "${JOBS:-10}" > native-build-windows/build.log 2>&1 || { grep -E 'error|undefined' native-build-windows/build.log | head -20; exit 1; }
stage=native-build-windows/package; rm -rf "$stage"; mkdir -p "$stage"
python3 projects/cubello/launcher/make_kit.py windows native-build-windows "$stage/Cubello" --version "$version" --llvm "$llvm" --cc "$cc" --translator "$translator" --dtk "$dtk"
rm -f "$out/Cubello-$version-windows-x64.zip"
(cd "$stage" && python3 -m zipfile -c "$out/Cubello-$version-windows-x64.zip" Cubello)
ls -l "$out/Cubello-$version-windows-x64.zip"
