# Blackout Runtime

The runtime of [bRunner](https://github.com/raonygamer/bRunner)'s mods for **BLACK**. bRunner loads it from its mods folder before the game runs; it fixes what the game assumed of the original Xbox, then loads the other mods.

## What it does

- **The game's fixes.** BLACK advances its world a thirtieth of a second each frame. The runtime gives its clock the time each frame took, capped at the console's, and scales what the game counts per frame, so that physics, debris, sounds, weapons, movement, the menus, the films and the reload blur keep the console's speed at any frame rate. It also skips a wait the loader adds for nothing and shortens the profile messages' hold. Each fix checks the game's code where it changes it and is left out where the code differs, so both the USA and European releases are fixed. bRunner's `--console-timing` keeps the console's timing.
- **Mods.** It finds the mods in bRunner's mods folder and its `bundled` folder, picks one version of each, orders them by their dependencies and starts them, then stops them in reverse once the game has stopped.

## Mods

A mod is a folder in the mods folder with a `mod.json` and its library, `mod.so` on Linux or `mod.dll` on Windows:

```json
{
  "schema_version": 1,
  "api_version": 3,
  "id": "example-mod",
  "uuid": "00000000-0000-4000-8000-000000000001",
  "name": "Example",
  "version": "1.0.0",
  "author": "you",
  "description": "What it does.",
  "os": ["linux", "windows"],
  "dependencies": [{ "id": "blackout-runtime", "version": "^3.0.0" }],
  "default_enabled": true
}
```

`os` lists the systems the package has a library for; a manifest without it is one made for Windows. `api_version` 3 is the mod ABI in [include/blackout/Mod.hpp](include/blackout/Mod.hpp): the library exports `BlackoutQueryMod`, and its `Start` gets a `ModContext` with bRunner's `RunnerContext`, through which it hooks and calls the game with bJIT, and a registry of services mods offer each other. Mods built for the earlier `X86Context` API (`api_version` 2) need porting.

`enabled.json` in the mods folder holds the user's choices: `enabled`, by UUID, and `versions`, the version to load where several are installed.

## Building

The runtime builds with bRunner, as its `packages/blackout-runtime` submodule, into `mods/bundled/blackout-runtime` beside bRunner's executable. On its own:

```sh
cmake -S . -B out/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBRUNNER_SOURCE_DIR=/path/to/bRunner
cmake --build out/build -j $(( $(nproc) * 4 / 5 ))
```

Mods link the `blackout::ModSDK` target, which brings bRunner's and bJIT's headers and bJIT's shared library.

## Status

The features the runtime had under Blackout Legacy's static recompiler (menus, input, display options, fonts, textures, cinematics) depended on Windows and that recompiler's hooks, and are being rebuilt on bJIT and bRunner.

## License

GPL-3.0-only, see [LICENSE](LICENSE). libhat and nlohmann/json are MIT licensed.
