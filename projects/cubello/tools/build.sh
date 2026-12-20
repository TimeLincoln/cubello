#!/bin/sh
# Re-emit the native index and build graph, then build.  build.sh  (prints errors only)
cd "$(dirname "$0")/../../.." || exit 1
L=native-build/logs
systemd-run --user --scope -q -p MemoryMax=14G -p MemorySwapMax=2G nice cmake --build native-build --target WiiCompiled --parallel 12 -- -k 0 > $L/build.log 2>&1
echo "build rc $?"
grep -E 'error:|undefined symbol' $L/build.log | sort | uniq -c | sort -rn | cut -c1-220 | head -30
tail -1 $L/build.log | cut -c1-200
