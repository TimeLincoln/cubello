#!/bin/sh
# Fast syntax check of the runtime without a full configure.  syntax.sh [file...]
cd "$(dirname "$0")/../../../runtime" || exit 1
out=$(mktemp -d)
[ $# -gt 0 ] || set -- $(find src -name '*.cpp' | grep -v 'android\|win32\|macos\|/product/retro')
printf '%s\n' "$@" | xargs -P 20 -I{} sh -c 'clang++ -std=c++20 -fsyntax-only -w -ferror-limit=8 -march=x86-64-v3 -DTARGET_PC=1 -DAURORA=1 -Iinclude -Isrc -Ithird_party -I../aurora-main/include -I../aurora-main/lib -I../aurora-main/extern/imgui -Ithird_party/toml11 -Ithird_party/libco -Ithird_party/pugixml -Ithird_party/cryptopp -Ithird_party/lzma-sdk "$1" > '"$out"'/$(echo "$1" | tr / _) 2>&1 || echo "FAIL $1"' _ {} | sort
cat "$out"/* | grep 'error:' | sort -u | cut -c1-200
rm -r "$out"
