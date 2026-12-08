# Runs clang-tidy on Violations.cpp and checks that it raises exactly the checks its
# markers expect: python3 selftest.py <root> <build directory> <clang-tidy command...>. The
# fixture is not in the build's compile commands, so it takes those of src/Module.cpp.
import json
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import text

root, build, tidy = sys.argv[1], sys.argv[2], sys.argv[3:]
fixtures = [f"{root}/tools/lint/Violations.cpp", f"{root}/tools/lint/include/foundry/Unexported.hpp"]

expected = set()
for path in fixtures:
    for number, line in enumerate(open(path), 1):
        if match := re.search(r"// expect: ([a-z0-9-]+)", line):
            expected.add((path, number, match.group(1)))

model_source = f"{root}/src/Module.cpp"
model = next(entry for entry in json.load(open(f"{build}/compile_commands.json"))
             if os.path.normpath(os.path.join(entry["directory"], entry["file"])) == model_source)
entry = dict(model, file=fixtures[0])
named = {model["file"], model_source}
if "arguments" in entry:
    entry["arguments"] = [fixtures[0] if argument in named else argument for argument in entry["arguments"]]
else:
    entry["command"] = " ".join(fixtures[0] if argument in named else argument for argument in entry["command"].split(" "))

with tempfile.TemporaryDirectory() as database:
    with open(f"{database}/compile_commands.json", "w") as file:
        json.dump([entry], file)
    run = subprocess.run(tidy + ["-p", database, f"--header-filter={root}/tools/lint/", fixtures[0]], capture_output=True, text=True)

found = {(path, int(number), check)
         for path, number, check in re.findall(r"^(/[^:]+):(\d+):\d+: (?:warning|error): .* \[([a-z0-9-]+)(?:,-warnings-as-errors)?\]$", run.stdout, re.M)}
found |= {(path, number, name) for path in fixtures for number, _, name, _ in text.check(path)}
if found != expected:
    for path, number, check in sorted(expected - found):
        print(f"lint: self-test: {path}:{number}: {check} did not fire", file=sys.stderr)
    for path, number, check in sorted(found - expected):
        print(f"lint: self-test: {path}:{number}: unexpected {check}", file=sys.stderr)
    print(run.stdout + run.stderr, file=sys.stderr)
    sys.exit(1)
