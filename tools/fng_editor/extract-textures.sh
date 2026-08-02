#!/usr/bin/env bash
set -euo pipefail

script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(cd -- "$script_dir/../.." && pwd)
game_dir=$(cd -- "$repo_dir/../.." && pwd)
output_dir=${1:-"$repo_dir/build-codex/frontb-textures"}
frontb="$game_dir/FRONTEND/FrontB.lzc"

global_lib=${GLOBAL_LIB_DLL:-}
if [[ -z "$global_lib" && -f /tmp/GlobalLib/GlobalLib/bin/Release/GlobalLib.dll ]]; then
    global_lib=/tmp/GlobalLib/GlobalLib/bin/Release/GlobalLib.dll
fi
if [[ -z "$global_lib" || ! -f "$global_lib" ]]; then
    echo "GlobalLib.dll 4.2.2 not found; set GLOBAL_LIB_DLL" >&2
    exit 2
fi
if [[ ! -f "$frontb" ]]; then
    echo "FrontB.lzc not found: $frontb" >&2
    exit 3
fi

temporary_dir=$(mktemp -d)
trap 'rm -rf -- "$temporary_dir"' EXIT
mcs -unsafe -r:"$global_lib" \
    "$repo_dir/tools/extract-frontb-textures.cs" \
    -out:"$temporary_dir/ExtractFrontBTextures.exe"
cp -- "$global_lib" "$temporary_dir/GlobalLib.dll"
mkdir -p -- "$output_dir"
mono "$temporary_dir/ExtractFrontBTextures.exe" "$frontb" "$output_dir"
