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
compile_shader() {
    local source=$1 output=$2
    shift 2
    glslangValidator -Iinclude -V "$@" "$source" -o "$tmp/module.spv"
    spirv-val "$tmp/module.spv"
    if [[ $check == --check ]]; then
        cmp "$tmp/module.spv" "$output"
    elif ! cmp -s "$tmp/module.spv" "$output"; then
        cp "$tmp/module.spv" "$output"
    fi
}

check=${1:-}
for source in assets/shaders/*.{vert,frag,comp}; do
    compile_shader "$source" "$source.spv"
    if grep -q '^#ifdef FOUNDRY_VELOCITY' "$source"; then
        compile_shader "$source" "${source%.*}Velocity.${source##*.}.spv" -DFOUNDRY_VELOCITY=1
    fi
done
