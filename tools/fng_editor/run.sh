#!/usr/bin/env bash
set -euo pipefail

script_dir=$(cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(cd -- "$script_dir/../.." && pwd)
build_dir="$repo_dir/build-codex"
editor="$build_dir/CopPlayerFngEditor.exe"
texture_dir="$build_dir/frontb-textures"

if [[ ! -f "$editor" ]]; then
    cmake -S "$repo_dir" -B "$build_dir" \
        -DCPA_BUILD_FNG_EDITOR=ON
    cmake --build "$build_dir" --target CopPlayerFngEditor -j2
fi

if [[ ! -d "$texture_dir" && -f /tmp/GlobalLib/GlobalLib/bin/Release/GlobalLib.dll ]]; then
    "$script_dir/extract-textures.sh" "$texture_dir"
fi

if (($#)); then
    input=$(realpath -- "$1")
    exec wine "$editor" "$(winepath -w "$input")"
fi
exec wine "$editor"
