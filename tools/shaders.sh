#!/usr/bin/env bash
# Rebuild the packaged native shaders offline, or check them with the same glslang version.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $# -gt 1 || ( $# -eq 1 && $1 != --check ) ]]; then
    echo "usage: $0 [--check]" >&2
    exit 2
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for source in assets/shaders/*.{vert,frag}; do
    glslangValidator -Iinclude -V "$source" -o "$tmp/module.spv"
    spirv-val "$tmp/module.spv"
    if [[ ${1:-} == --check ]]; then
        cmp "$tmp/module.spv" "$source.spv"
    else
        cp "$tmp/module.spv" "$source.spv"
    fi
done
