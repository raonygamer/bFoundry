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
tidy=(clang-tidy -p "$build" --quiet --experimental-custom-checks)

# Each check's breach, where its marker says.
python3 - "$root" "${tidy[@]}" <<'EOF'
import re, subprocess, sys
root, tidy = sys.argv[1], sys.argv[2:]
fixtures = [f"{root}/tools/lint/Violations.cpp", f"{root}/tools/lint/include/foundry/Unexported.hpp"]
expected = set()
for path in fixtures:
    for number, line in enumerate(open(path), 1):
        if match := re.search(r"// expect: ([a-z0-9-]+)", line):
            expected.add((path, number, match.group(1)))
run = subprocess.run(tidy + [f"--header-filter={root}/tools/lint/", fixtures[0]], capture_output=True, text=True)
found = {(path, int(number), check)
         for path, number, check in re.findall(r"^(/[^:]+):(\d+):\d+: (?:warning|error): .* \[([a-z0-9-]+)(?:,-warnings-as-errors)?\]$", run.stdout, re.M)}
if found != expected:
    for path, number, check in sorted(expected - found):
        print(f"lint: self-test: {path}:{number}: {check} did not fire", file=sys.stderr)
    for path, number, check in sorted(found - expected):
        print(f"lint: self-test: {path}:{number}: unexpected {check}", file=sys.stderr)
    sys.exit(1)
EOF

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
printf '%s\0' "${sources[@]}" |
    xargs -0 -r -n 1 -P "$jobs" "${tidy[@]}" --header-filter="^$root/include/" \
        2> >(grep -v -E '^[0-9]+ warnings? (and [0-9]+ errors? )?generated\.$|^Suppressed [0-9]+ warnings|^Use -header-filter|^Error while processing' >&2)
