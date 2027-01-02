#!/usr/bin/env bash
# Checks the sources against CONVENTIONS.md with clang-tidy (.clang-tidy), on the compile
# commands of a configured build: bash tools/lint.sh [build directory] [source...]. With no
# sources, checks every source the build compiles. First checks that every check still
# fires, on tools/lint/Violations.cpp, so that a check that stops matching fails the lint
# instead of passing everything.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
root="$PWD"
build="${1:-}"
if [[ -z "$build" ]]; then
    for candidate in ../../out/build/linux-release build; do
        if [[ -f "$candidate/compile_commands.json" ]]; then build="$candidate"; break; fi
    done
fi
if [[ -z "$build" || ! -f "$build/compile_commands.json" ]]; then
    echo "lint: compile_commands.json not found; configure a build and pass its directory" >&2
    exit 2
fi
shift || true
build="$(cd "$build" && pwd)"
tidy=(clang-tidy --quiet --experimental-custom-checks)

# Each check's breach, where its marker says. The fixture is not built: it takes the compile
# command of one of the runtime's sources.
python3 "$root/tools/lint/selftest.py" "$root" "$build" "${tidy[@]}"

if (($# > 0)); then
    sources=("$@")
else
    mapfile -t sources < <(python3 -c '
import json, os, sys
root = sys.argv[1]
for entry in json.load(open(sys.argv[2])):
    path = os.path.normpath(os.path.join(entry["directory"], entry["file"]))
    if path.startswith(root + "/src/") and path.endswith(".cpp"):
        print(path)
' "$root" "$build/compile_commands.json" | sort -u)
fi
jobs=$(( $(nproc) * 4 / 5 ))
jobs=$(( jobs > 0 ? jobs : 1 ))
# The rules in the source's text, on the runtime's own sources and headers.
status=0
git ls-files -z -- 'src/*.cpp' 'include/*.hpp' 'sdk/include/*.hpp' 'symbols/include/*.hpp' | xargs -0 python3 "$root/tools/lint/text.py" || status=1

printf '%s\0' "${sources[@]}" |
    xargs -0 -r -n 1 -P "$jobs" "${tidy[@]}" -p "$build" --header-filter="^$root/((cmake/\.\./)?sdk/|symbols/)?include/" \
        2> >(grep -v -E '^[0-9]+ warnings? (and [0-9]+ errors? )?generated\.$|^Suppressed [0-9]+ warnings|^Use -header-filter|^Error while processing' >&2) || status=1
exit "$status"
