#!/bin/sh
# Build the Linux AppImage.  build-appimage.sh VERSION OUTPUT_DIR
# Needs podman and generated/ (projects/cubello/tools/translate.sh). The game itself is not packed:
# the player puts their own unpacked WiiWare contents in a "game" folder beside the AppImage.
set -e
version=${1:?usage: build-appimage.sh VERSION OUTPUT_DIR}
mkdir -p "${2:?usage: build-appimage.sh VERSION OUTPUT_DIR}"
out=$(cd "$2" && pwd)
port=$(cd "$(dirname "$0")/../../.." && pwd)
build=${CUBELLO_APPIMAGE_BUILD:-$port/native-build-appimage}
mkdir -p "$build"
podman build -q -t localhost/cubello-build "$port/projects/cubello/linux" >/dev/null
# Same paths inside and outside: the generated build graph names its files by absolute path.
podman run --rm --memory=${MEMORY:-7g} --memory-swap=${MEMORY:-7g} -v "$port:$port" -v "$build:$build" -v "$out:$out" \
    -w "$port" localhost/cubello-build sh projects/cubello/linux/inside.sh "$build" "$out" "$version" "${JOBS:-10}"
