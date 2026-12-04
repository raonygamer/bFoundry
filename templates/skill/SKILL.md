---
name: blackout-mod
description: Create, change, build or debug a native C++ mod for Blackout, the PC recompilation of BLACK. Use for anything touching mod.json, BlackoutLoad, the blackout SDK headers, mod settings pages, HUD layers, hooks, probes or .bmod packages.
---

# Blackout mods

A mod is a Windows x64 DLL plus `mod.json`, written in C++23 against header-only SDK interfaces.

## Locate the SDK and read before writing

The SDK folder is `@BLACKOUT_SDK@` (the `BLACKOUT_SDK` cache variable in `CMakeLists.txt`). The guide is in its `docs/` folder, also at https://github.com/raonygamer/blackout-legacy/tree/main/docs/modding. Headers are in `include/blackout/`.

Read the page for the task, and the closest example in `docs/examples/`:

| Task | Page | Example |
| --- | --- | --- |
| New mod | getting-started.md | hello-settings |
| Manifest, build file | project-and-manifest.md | |
| Events, threads, unload | lifecycle.md | |
| Options page, saved data | settings-and-data.md | hello-settings |
| Text, movies, fonts | translations-and-assets.md | movie-pack |
| Drawing, keys | hud-and-input.md | level-timer |
| Texture packs, dumping, upscaling | textures.md | texture-swap |
| Sharing between mods | services.md | session-clock, session-report |
| Game memory | game-memory.md | guest-callback |
| Changing game behaviour | hooks.md | no-reload-blur, guest-callback |
| Failures | troubleshooting.md | |

Check every interface against its header. Do not invent SDK names.

## Workflow

1. New project: `python <sdk>/tools/new_mod.py <id> --name "Name"`.
2. Build: `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`, then `cmake --build build`. On Linux add `-DCMAKE_TOOLCHAIN_FILE=<sdk>/cmake/toolchains/xwin.cmake` with `XWIN_ROOT` set.
3. Install: import `build/<id>@<version>.bmod` from Options > Mods > Import, or copy `build/mods/<id>/` into the game's `mods/` folder while the game is closed.
4. Verify in the game and in `logs/black.log`. A successful build alone does not show the mod works. Say what you could not try.

## Rules

- Start `BlackoutLoad` with `blackout::compatible(api)` and return false when something required is missing.
- Call `blackout::bindGuestMemory(*api)` before using guest pointers.
- Never guess guest addresses or layouts. Use ones verified for the executable and check `GuestSHA1` from `game.image.1` first.
- Refer to guest functions by a name found with `findSymbol`. Name one that has no symbol once with `registerSymbol` instead of repeating its address.
- Declare shared menu categories such as `blackout::GraphicsCategory` in every mod that adds to them.
- Guest pointers are `GPointer<T>`, guest structures use fixed-width fields and explicit padding, and memory the game keeps comes from `GAllocator`.
- Events, drawing, input and menu callbacks run on different threads. Share state through atomics or a mutex and keep callbacks short.
- Published tables need static storage. Hold services in `ServiceRef` and reset long-lived ones in `BlackoutUnload`.
- Keep `uuid` and setting keys stable. Raise `version` for each release and the dependency range when using newer SDK features.
- Prefer the highest-level tool that works: a service, then a probe, then a hook, then a patch.
- Ship only files the author may distribute. Never package game files.
- Ask before changing the player's installation, saves or enabled mods, and do not close a running game.

## Style

Match the project. The official mods use PascalCase types and public data, camelCase member and namespaced functions, `m_` and `s_` prefixes, lowercase namespaces, and snake_case JSON keys.
