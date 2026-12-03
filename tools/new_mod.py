"""Creates a new Blackout mod project from the SDK's template.

    python new_mod.py my-mod --name "My Mod" --author "Your name"
"""
import argparse
import re
import sys
import uuid
from pathlib import Path

SDK = Path(__file__).resolve().parent.parent
ID = re.compile(r'[a-z](?:[a-z0-9]|-(?=[a-z0-9])){0,63}')


def main():
    parser = argparse.ArgumentParser(description='Create a new Blackout mod project.')
    parser.add_argument('id', help='lowercase letters, digits and single hyphens, such as my-mod')
    parser.add_argument('--name', help='the name shown in the Mods menu')
    parser.add_argument('--author', default='Unknown')
    parser.add_argument('--out', type=Path, help='the folder to create, by default ./<id>')
    options = parser.parse_args()
    if not ID.fullmatch(options.id) or len(options.id) > 64:
        parser.error('the ID takes up to 64 lowercase letters, digits and single hyphens, beginning with a letter')
    name = options.name or options.id.replace('-', ' ').title()
    for value in (name, options.author):
        if any(character in value for character in '"\\') or not value.isprintable():
            parser.error('names cannot contain quotes, backslashes or control characters')
    target = options.out or Path(options.id)
    if target.exists() and any(target.iterdir()):
        sys.exit(f'{target} already holds files')
    template = SDK / 'templates/mod'
    values = {
        '@MOD_ID@': options.id,
        '@MOD_UUID@': str(uuid.uuid4()),
        '@MOD_NAME@': name,
        '@MOD_TITLE@': name.upper(),
        '@MOD_AUTHOR@': options.author,
        '@BLACKOUT_SDK@': SDK.as_posix(),
    }
    for source in sorted(template.rglob('*')):
        if not source.is_file():
            continue
        text = source.read_text(encoding='utf-8')
        for token, value in values.items():
            text = text.replace(token, value)
        destination = target / source.relative_to(template)
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(text, encoding='utf-8')
    # guidance for Claude Code and Codex, opened in the new project
    skill = (SDK / 'templates/skill/SKILL.md').read_text(encoding='utf-8').replace('@BLACKOUT_SDK@', SDK.as_posix())
    for assistant in ('.claude', '.agents'):
        destination = target / assistant / 'skills/blackout-mod/SKILL.md'
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(skill, encoding='utf-8')
    print(f'Created {target}. Build it with:')
    print(f'    cmake -S {target} -B {target}/build -G Ninja -DCMAKE_BUILD_TYPE=Release')
    print(f'    cmake --build {target}/build')
    print(f'Then import {target}/build/{options.id}@1.0.0.bmod from Options > Mods > Import.')


if __name__ == '__main__':
    main()
