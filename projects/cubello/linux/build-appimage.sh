#!/bin/sh
# Build the Linux AppImage.  build-appimage.sh VERSION OUTPUT_DIR
# Needs podman, generated/ (projects/cubello/tools/translate.sh), and
#   LLVM_MINGW  an unpacked llvm-mingw for Linux x86_64 (its clang also makes Linux programs)
#   TRANSLATOR  Translator.Cli published for linux-x64, self-contained and as one file
#   DTK         decomp-toolkit's dtk for Linux x86_64
# Nothing of the game is packed: the launcher makes it from the player's own WAD.
set -e
version=${1:?usage: build-appimage.sh VERSION OUTPUT_DIR}
mkdir -p "${2:?usage: build-appimage.sh VERSION OUTPUT_DIR}"
out=$(cd "$2" && pwd)
port=$(cd "$(dirname "$0")/../../.." && pwd)
build=${CUBELLO_APPIMAGE_BUILD:-$port/native-build-appimage}
mkdir -p "$build"
llvm=$(realpath "${LLVM_MINGW:?}"); translator=$(realpath "${TRANSLATOR:?}"); dtk=$(realpath "${DTK:?}")
podman build -q -t localhost/cubello-build "$port/projects/cubello/linux" >/dev/null
# Same paths inside and outside: the generated build graph names its files by absolute path.
podman run --rm --memory=${MEMORY:-7g} --memory-swap=${MEMORY:-7g} -v "$port:$port" -v "$build:$build" -v "$out:$out" \
    -v "$llvm:$llvm:ro" -v "$translator:$translator:ro" -v "$dtk:$dtk:ro" \
    -w "$port" localhost/cubello-build sh projects/cubello/linux/inside.sh "$build" "$out" "$version" "${JOBS:-10}" "$llvm" "$translator" "$dtk"
