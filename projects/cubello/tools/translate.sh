#!/bin/sh
# Translate the game's code and emit the build graph. Needs DOTNET_ROOT (a .NET 8 SDK).
set -e
cd "$(dirname "$0")/../../.."
T="$DOTNET_ROOT/dotnet translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll"
P=projects/cubello/recomp.yml
L=native-build/logs; mkdir -p $L
$T translate-recursive 0x8000403C --project $P --outdir generated/functions --output-metadata generated/base_translation_output.json \
  --production-source-bundle generated/base_translation_sources.bin --no-function-files --prune-stale --threads 12 > $L/translate.log 2>&1
$T generate-data-init --project $P > $L/data.log 2>&1
$T emit-build-shards --project $P --base-metadata generated/base_translation_output.json --base-functions-dir generated/functions \
  --native-source-dir runtime/src --out generated/build_shards > $L/shards.log 2>&1
grep 'Recursively' $L/translate.log
