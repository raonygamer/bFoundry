# The CONVENTIONS.md rules that are in the source's text rather than in what it compiles
# to, which clang-tidy cannot see: python3 text.py <file...> prints each breach as
# clang-tidy does, and exits 1 where there are any.
import re
import sys

# Type name{...}: a variable initialized with braces without " = ". A type whose constructor
# is explicit takes parentheses instead, as std::chrono's, so that the rule needs no types.
Braced = re.compile(
    r"^\s*(?:(?:static|constexpr|constinit|const|inline|thread_local|mutable)\s+)*"
    r"(?!(?:return|struct|class|enum|namespace|union|using|case|else|do|try)\b)"
    r"[A-Za-z_][\w:]*(?:<[^;{}]*>)?(?:::\w+)*[&*]*\s+([A-Za-z_]\w*)\{(?!\s*$)")
# A log's message, its first literal.
Log = re.compile(r"Logger::(?:info|warn|error|debug|trace)\(\s*\"((?:[^\"\\]|\\.)*)\"", re.S)
# Its subsystem's tag: a lowercase tag and a colon, or a bracketed one.
Tag = re.compile(r"^(?:[a-z0-9][a-z0-9 _./-]*: |\[[^\]]+\] )")
# Words that carry nothing in a log.
Prose = re.compile(r"\b(?:the|a|an|its|their|his|her)\b", re.I)


def check(path):
    text = open(path, encoding="utf-8").read()
    for number, line in enumerate(text.split("\n"), 1):
        if Braced.match(line):
            yield number, line.index("{") + 1, "text-braced-initialization", "initialize a variable with ' = ' before its braces, or parentheses for an explicit constructor"
    for match in Log.finditer(text):
        number = text.count("\n", 0, match.start()) + 1
        column = match.start() - text.rfind("\n", 0, match.start())
        message = match.group(1)
        if not Tag.match(message):
            yield number, column, "text-log-tag", "a log starts with its subsystem's lowercase tag, as 'mods: '"
        elif Prose.search(Tag.sub("", message, count=1)):
            yield number, column, "text-log-prose", "a log names things without articles or possessives"


if __name__ == "__main__":
    breaches = 0
    for path in sys.argv[1:]:
        for number, column, name, message in check(path):
            print(f"{path}:{number}:{column}: error: {message} [{name}]")
            breaches += 1
    sys.exit(1 if breaches else 0)
