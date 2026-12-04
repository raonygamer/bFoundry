# Blackout Runtime

Runtime provides the baseline PC integration and the C++23 mod SDK for the Blackout recompilation of **BLACK**. The baseline installs in `mods/bundled/blackout-runtime/`. It appears as one always-active module in the Mods menu. The host discovers providers by their `is_runtime` manifest property and negotiates `BlackoutQueryRuntime`. A newer compatible external copy can be selected from `mods/`. [Blackout](https://github.com/raonygamer/blackout)

Runtime supports bootstrap ABIs 2 through 6, and 8. ABI 8 takes HDR grading, render target resampling and gamepad touchpad detection from Runtime, through newer versions of the host services, so an ABI 7 host keeps the Runtime it shipped with. ABI 3 hands physical ports and device activity to Runtime Input. ABI 4 gives Runtime ownership of shared settings. ABI 5 uses explicit input reservations during rebinding. ABI 6 forwards native window messages and physical gamepad reports to Runtime. ABI 7 supplies full-precision physical button pressures for controller rebinding. Runtime owns button selection and its trigger threshold. Runtime owns desktop key mapping, cursor handling, and raw mouse input.

The host calls startup and shutdown. Runtime registers its frame, native menu input, timeline and draw hooks through the mod API. Its localization subsystem selects the retail text language at game initialization and the speech bank for each mission when the game builds its filenames. Cinematic timing and skip requests run on the original film player’s update. Runtime applies cinematic framing to the destination rectangle prepared by the retail movie renderer. Mods continue to use mod API version 2. Runtime 2.7 publishes the optional `guest.probes.1` service for callbacks that run before a translated instruction block.

Enabling **Pause on Focus Loss** suspends the guest at presentation and holds the audio device and vertical-blank clock until focus returns. Mods with their own media clocks can acquire `blackout::PlaybackStateService` from `<blackout/PlaybackState.hpp>`. Compare `revision()` across samples to detect a pause and resume between updates. An odd revision means playback is currently suspended.

## Subsystems

| Source | Responsibility |
| --- | --- |
| `src/runtime/` | Lifecycle, dependencies, registration ownership, guest hooks and callbacks, package import, Mods menu |
| `src/core/`, `src/symbols/` | Guest memory utilities and named functions for supported images |
| `src/ui/`, `src/interface/` | Native menu construction and animation, settings contributions, HUD presentation |
| `src/input/`, `src/audio/`, `src/display/` | Controller and keyboard input, adaptive triggers, audio and display configuration |
| `src/simulation/` | Frame timing and rate-independent movement, physics, debris and weapon updates |
| `src/i18n/`, `src/truetype/` | Localization contributions and selection, registered fonts and native text integration |
| `src/decoders/`, `src/cinematics/` | Hardware video decoding, audio decoding and native cinematic playback integration |
| `src/textures/` | Texture packs, replacement sources and dumping |
| `src/preview/` | The window beside the graphics settings: the game's own world while paused, and levels read from the disc and drawn with Direct3D 12 |

## Player settings

On ABI 4 and later hosts, the first launch imports `black.toml` into `data/mods/blackout-runtime/settings.json`. Runtime subsequently loads the JSON file. With an ABI 2 or 3 host, the host continues to supply its existing preference storage.


Under **Options → Interface**, Menu Animations controls page transitions. Animations Speed ranges from 1× to 5× and becomes available when transitions are enabled. Text settings are on the Text page. Optional mods can contribute their own Interface pages. Under **Display**, Monitor controls the output and render resolution, VSync, HDR, frame limit and brightness, which stays the game’s own profile setting and takes the place of the slider on the title menu’s Display page. Monitor, display mode and output resolution take effect on Apply. If the saved monitor is disconnected at startup, Runtime uses the primary monitor. Camera controls world and viewmodel FOV. On Display and the pages under it, the opening beside the menu widens into a view of a room or street from the disc's levels: the sheets around it darken, the options move right and their selector narrows. NEXT VIEW (V, or the controller button its prompt shows) fades to the next one. The view follows multisampling and texture filtering as they change. The optional Graphics mod adds its own page under Display.

Runtime Interface loads custom menu pointer artwork from `cursor.png` or `cursor.dds` beside `BLACK.exe`. Runtime packages can supply the same filenames under `assets/`. The executable directory takes precedence. Image decoding uses Windows Imaging Component, so supported DDS encodings depend on the platform codec. The visible artwork scales with the presented frame height, and the system pointer is used when artwork is unavailable.

Gyro aiming can run continuously or only while aiming. Gyro Aim Gain scales gyro motion while aiming and leaves stick input independent. The controller settings also provide per-axis inversion, sensitivity down to 0.01 and stick deadzones in 0.01 steps. On DualSense, the adaptive trigger settings can drive recoil back across the weapon’s firing point.

Runtime draws controller and keyboard artwork through BLACK’s native 2D renderer. It positions native HUD sprites using each component’s safe-area anchor and adjusts atlas sampling at the active render resolution. Pickup prompts follow the game’s text layout, and menu legends use the positions of their Flash captions. Mods can contribute HUD layers through `blackout::HUDLayer`. Runtime draws them in service-name order.

## Mod development

`python tools/new_mod.py my-mod` creates a buildable mod with its own saved options page. The same tool, template and headers ship in the `mod-sdk` folder beside the game. [Getting started](https://github.com/raonygamer/blackout/tree/main/docs/modding/getting-started.md)

Declare a required manifest dependency on `blackout-runtime` with a compatible version range such as `^2.0.0`. Include headers from `<blackout/*.hpp>` and acquire the service required for each operation. Existing service names such as `blackout-i18n.localization.1` identify APIs independently of package IDs.

Runtime applies world and viewmodel FOV through the retail camera and draw-list hooks. A mod that submits geometry can use `blackout::RasterViewsService` to scope a draw group, XY projection scale and near-depth plane on the guest drawing thread. Restore the state returned by `exchange()` when the draw ends.

Optional mods keep their settings in tabs of their own under **Options → MOD SETTINGS** through `blackout::ModSettingsPage` or `blackout::ModSettingsMenuService`; pages hold saved settings, buttons, status lines and progress bars, and can be split into further tabs. `<blackout/Textures.hpp>` publishes texture folders, sources that make images in code, tables of replacement files, a catalog of the disc's textures with what the game's materials use each for, and dumps of the originals. The renderer asks Runtime about the textures it draws, and file and image work runs on Runtime's texture thread. [Textures](https://github.com/raonygamer/blackout/tree/main/docs/modding/textures.md)

Use `blackout::Cinematics::registerReplacement` to associate a retail movie path with a file under your own module’s `assets/`. The registration belongs to the calling mod. Runtime selects the highest priority and breaks ties by ascending mod ID. The optional Enhanced FMVs package provides the official replacement catalog. [Optional modules](https://github.com/raonygamer/blackout-mods)

The SDK exposes guest pointers, guest allocation, typed function calls, scoped hooks, and guest-callable host callbacks. The modding guide includes an end-to-end example and explains registration and lifetime rules. [Modding guide](https://github.com/raonygamer/blackout/tree/main/docs/modding) · [Localization](docs/localization.md) · [Fonts](docs/fonts.md)

## Building

Runtime builds as an independent CMake project or as the baseline module in Blackout. To cross-build on Linux with a Windows SDK produced by xwin, set `XWIN_ROOT` and run the following commands from this checkout.

```sh
cmake -S . -B out/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/toolchains/xwin.cmake"
cmake --build out/build --target blackout-runtime --parallel 2
```

CMake downloads pinned third-party sources and binary SDKs. The Linux VA-API companion also needs an x86-64 Linux C++23 compiler. For a Windows build, supply a matching prebuilt companion with `BLACKOUT_LINUX_COMPANION`. The versioned `.bmod` includes the PE module, ELF companion, FFmpeg libraries for both platforms, ICU, licenses and baseline assets. Replacement movies are supplied by asset-owning mods.

### Cinematic playback test

In a standalone Runtime build, build the `blackout-movie-playback-test` target. Place its executable beside the libraries from the extracted Runtime package and pass the extracted Enhanced FMVs directory as its only argument. The test uses the packaged movies and requires a working hardware decoder. It checks frame delivery to mod-owned pixel memory, D3D12 presentation where available, and the retail movie callbacks for start, rewind, end of playback and early release.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
