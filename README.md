# bFoundry

bFoundry runs **BLACK** as a runtime mod for [bRunner](https://github.com/raonygamer/bRunner). It selects the disc and identifies the game revision, creates the window, graphics, audio and input services, binds the XDK calls and starts the title. It also handles mods and their settings.

This branch uses runtime ABI 3 and mod loader ABI 94.0.0. Use bRunner 1.1.2 or newer for full updater support. Desktop packages carry the matching SDL3 shared library beside bFoundry. Android supplies it with the activity in the APK. Install a newer compatible bFoundry in the mods folder to supersede the bundled copy.

With interpolation active, MONITOR's numeric and refresh rate limits count both real and generated frames. The frame limiter accepts whole source rates, so an odd output limit rounds down by one FPS during 2× generation.

Use `brunner --headless --game=/path/to/game.iso` for unattended simulations. bFoundry opens no window, graphics device, audio device or physical controllers. The title keeps its normal simulation clock, presentation callbacks and silent audio mixing. Headless runs use a 30 FPS limit independent of display settings unless `--uncapped` is explicitly requested. Mods control the game as usual. The flag alone starts no network service.

## What it does

- **Title-specific optimizations.** The runtime recognizes the game's mesh decoder, trigonometric and integer conversion routines, and display code. The output shader applies the display curve. Use `--translation-rules=off` to disable optional CPU optimizations.
- **The game's fixes.** BLACK advances its world a thirtieth of a second each frame. The runtime [advances physics](docs/physics-timing.md) once per game frame, using up to six console intervals (200 ms) of elapsed time per update. It also scales debris, sounds, movement, weapon timing, menus, films and reload blur with the frame clock. It also skips a wait the loader adds for nothing, takes several load steps a frame and serves the sound streams between them, runs queued disc jobs without waiting for the display between them, empties a memory pool as soon as the frames that may use it are drawn, ends a profile message when its work is done, has the game write each disc job before flagging it, and has its sound streams' servicer and the disc thread's stream callbacks take turns. Its disc thread runs on a processor of its own here, and could otherwise run a job half-written or finish a stream's close while the servicer was checking it, which left a level's load, or its speech, waiting forever. Each fix checks the game's code where it changes it and is left out where the code differs, so both the USA and European releases are fixed. bRunner's `--console-timing` keeps the console's timing.
- **Reload lighting.** When BLACK switches the weapon and arms between the two sides of its blur pass, bFoundry refreshes the glow image for one frame. This keeps bright sky from showing through the hand or weapon while preserving the usual glow between transitions.
- **Audio → Mixer** adjusts mission sounds in 5% steps from mute to 200%. At 100% each category follows BLACK’s mix, including its fades and ducking. Adjust your weapons, squad weapons and enemy weapons independently. Radio and dialogue share a slider. Enemy voices have their own. Defaults resets this page without changing SFX or music.
- **Features, as settings ask.** A wider or narrower field of view, and skipping the intro films by default. Press Confirm to skip a mission cinematic even on the first playthrough. Their settings are in `mods/data/bfoundry/settings.json`, which the runtime fills with the defaults it reads:

  ```json
  {
      "display": { "fov": 70 },
      "cinematics": { "skip_intros": true }
  }
  ```

  `display.fov` is the field of view in degrees, from 45 to 140; the console's is 70. Aiming down a sight blends back to the sight's view. The weapon in hand is drawn with the world's field of view for now.
- **[Operator Profile](docs/front-end-pages.md#operator-profile).** View the active profile’s statistics. Mods can extend the report and listen to [page and menu events](docs/front-end-pages.md#page-and-menu-events). See [native coverage](docs/page-coverage.md) for the other screens.
- **[Pause menu](docs/front-end-pages.md#pause-menu).** See the current mission objective, inspect progress and hints under Objectives Status, or open Options. Back and Continue resume the mission. Restart Mission and Quit ask before discarding checkpoint progress.
- **Options from the title and pause menus.** The [native option pages](docs/front-end-pages.md#options) share a catalog with the debug tools. Left and Right adjust values. Confirm opens a child or activates an item. Back restores the previous selection. The title menu also has PROFILE for the game's storage and autosave controls.
  - GENERAL covers language, intro films and pausing when the window loses focus. INPUT covers the game's controls, mouse and keyboard, host controllers and the title's custom Xbox layout. AUDIO controls volumes, output mode and the title's soundtrack settings.
  - DISPLAY holds the FPS counter, colour blind modes and film scaling. MONITOR controls the monitor, mode, resolution, render scale, UI scale, colour depth, vertical sync, HDR, frame limit and brightness. COLOR DEPTH sets the precision of the game's render targets separately from HDR output. The default is 16 bits per channel where supported. Select 8 bits to reduce memory traffic at the cost of possible banding. Changes take effect between frames. The frame limit offers fixed rates, the display's refresh rate, GPU 80%, which paces frames by their measured GPU time so that the graphics card idles a fifth of the time, and no limit. Apply commits pending window changes. CAMERA adjusts the field of view. A mod can populate GRAPHICS under DISPLAY.
  - INTERFACE controls menu motion, speed and the reticle's size. RETICLE SIZE scales the dot in the middle of the screen from 1x to 0.25x in steps of 0.05x. Scalable fonts and smooth icons have independent antialiasing and sharpness controls. The original bitmap and artwork remain visible while their atlases are built.
  - MOD SETTINGS lists [mod contributions](docs/front-end-pages.md#adding-settings) and their nested pages. An empty entry stays gray and navigation skips it. Each ModSettingsPage saves its values under the mod's own data directory.
- **The interface on a wide display.** The menus' row selector reaches the screen's edge and meets the side rails; each page's opening flash and corner markers play over the rows the page shows, the runtime's too; the menus' motion is drawn between the Flash player's frames, at the display's rate. The title screen's opening plays faster, and the menus' animations can be sped up or turned off, each page then opening at once. On a widescreen TV, the HUD keeps its 4:3 proportions, each item at its side of the screen. The player's HUD, the front end's Flash and the runtime's own 2D passes are marked as the interface, which bRunner draws at the window's resolution rather than the scene's, as Blackout Legacy did (`src/interface/`, `src/ui/animation/`).
- **Input.** Open OPTIONS → INPUT from the title or pause menu. Use Q and E or the bumpers to switch tabs. Select a binding, hold up to three controls together and release to assign. Escape cancels. During controller capture, holding the cancel button also cancels. Delete or X clears the selected slot. Left and right switch between primary and alternate desktop bindings. The keyboard tab accepts mouse buttons and wheel input. The controller tab accepts the triggers, extra buttons, and touch gestures alongside the console buttons. Longer combinations have priority over shorter ones. Mod actions can be rebound on both tabs.
  - TOUCHPAD assigns an additional shortcut without removing a button. On controllers reporting touch contacts, bind tap, double tap, hold, two-finger tap or one of four swipes. The mechanical click is separate. Hold actions such as regroup need a sustained press.
  - SETTINGS includes the mouse, walk speed, controller sensitivity and dead zone, vibration, gyro aiming, DualSense adaptive triggers, and BLACK's own controls. Restore defaults applies to the current device section.
  - The game's text names the buttons as bound. its hints and the pickups' prompts show the key or the controller's button, drawn from the prompts' artwork within the game's own text, START is the controller's own start button or ENTER, and the console's storage is the PC's; a key bound to it hides the HUD (`src/interface/prompts/`, `src/interface/artwork/`). The menus' footers show the bound key or button in place of the game's icons, and while the player's HUD shows, the main controls and a DualSense's triggers' resistance are drawn beside it (`src/interface/ControlSurface.cpp`, `src/interface/GameCanvas.cpp`). The HUD's panels for other mods are still to come.
- **The front end's Flash player.** BLACK's menus run on EA's Apt, a Flash player. The runtime names Apt's functions by Apt's own names, which the debug information of another game built on Apt gives (The Sims 2: Castaway, decompiled in [HaydnTrigg/Castaway](https://github.com/HaydnTrigg/Castaway)), and lays out its values and clips in `src/apt/`. Through them it sets and reads ActionScript variables and members, makes strings, calls methods and duplicates clips, as the game's own code does, which the options menus are built on. [docs/apt.md](docs/apt.md) maps where the game meets Apt: its lifecycle, the callbacks the game gives it, the natives and extern variables ActionScript reaches the game through, the methods the game calls in the movies, the page groups and the navigation.
- **Translations.** The runtime's own texts, the options' labels and values among them, show in English, French, German, Italian or Spanish, from `assets/translations/`; GENERAL's LANGUAGE chooses one, or the system's. A text missing in a language falls back through its parent language to English. The game's own text and speech follow where the disc has them: as the game starts, the runtime finds which languages' strings and speech banks the disc carries, sets the game's language to the one chosen, and plays each mission's speech in it, whatever the language of the game's strings. One hook on the game's string lookup shows the runtime's text in place of the game's strings (`src/i18n/`).
- **Scenes of its own.** A stack of native scenes, drawn over the game at the end of each frame with the game's own 2D drawing. Modal scenes take the input from the game, and a scene can hide the Apt menus. Each scene holds a tree of nodes, laid out on a canvas of 1080 lines however large the window, which a canvas scaler sets (by height, by width, expanding, fixed or in pixels) and UI SCALE on DISPLAY shrinks or grows, by length, margin, padding and alignment, transformed, and drawn and arranged by plain data components kept in one array per type (`Stack`, `Fill`, `Text`, `Image` and `Selectable` among them, and a mod's own), with a focus that the controller, the keyboard and the mouse move; a node's drawing is recorded once and kept until it changes, and `NodeBlueprint`s build kinds of node whole. Mods use them through `GetRuntime().GetScenes()` (`src/ui/scene/`, [docs/ui-scenes.md](docs/ui-scenes.md)). The loading screen, PRESS START, title menus, [options](docs/front-end-pages.md#options) and native confirmations use this scene stack. The [front-end registry](docs/front-end-pages.md) keeps the game's movie lifecycle.
- **[Function browser](docs/debug-overlay.md#functions).** With `--cheats`, F7 → FUNCTIONS searches loaded code by symbol, address or byte pattern. Follow branches between the i386 and native code panes, inspect hook and optimizer changes, emit a missing translation or invalidate a function. The stopped inspector can open the same view at EIP.
- **[Debugger commands](docs/debug-http.md#commands-from-mods).** Mods can answer requests of their own over the local debugger.
- **A debug overlay.** Start with `--cheats` to open the workspace with F7. F4 keeps all open tools visible while you play. Use FLAT TEST SCENE inside a campaign mission to test collision and physics. Drag and resize tools, dock them at the edges and pin live readings over gameplay. F6 opens the independent instruction inspector with `--debugger --gpu-threads=1`. The cursor stays available alongside a controller. SETTINGS opens the registered options, including nested controls, rebinding, monitor changes and defaults. The panel starts any of the campaign's missions at any difficulty, from the front end or in a mission, plays, skips, restarts and loops the front end's films, opens any page the front end has loaded, and turns the native pages off to compare them with the game's movies. In a mission it flies a free camera, makes the player invulnerable with endless ammunition, heals them or moves them to the camera, and commands the AI: freezes it, makes it ignore the player, sets characters on each other, carries one in front of the camera, brings or visits it, heals it or takes it out. F8 shows a log console top right and F9 log toasts bottom right, coloured by source: blocks bJIT translates, what Magnum does to them, what the kernel and the game report, and the runtime's and mods' lines ([docs/debug-overlay.md](docs/debug-overlay.md)). An [optional local API](docs/debug-http.md) lets a script inspect and resume a stopped guest.
- **Mods.** It finds the mods in bRunner's mods folder and its `bundled` folder, picks one version of each, orders them by their dependencies and starts them, then stops them in reverse once the game has stopped; those marked `reloadable` start and stop as the user turns them on and off. The [MODS browser](docs/front-end-pages.md#mods-browser) shows installed mods, public mod.io releases and updates as selectable cards. Switch tabs with Q and E or the controller bumpers. Open a card for details or press I on Installed to import a local package.

## Runner updates

bFoundry checks [bRunner releases](https://github.com/raonygamer/bRunner/releases/latest) in the background after Press Start. The offer appears at the title menu only. **Not Now** dismisses it until the next run. **Skip This Version** remembers the exact release. **Don't Show Again** disables the automatic check. **Options → General** lets you turn it back on or check manually, including skipped releases.

**Update Now** verifies the exact native asset against GitHub's SHA-256 digest before installing it. The desktop updater stages the runner and the bundled runtime beside the executable, keeps rollback copies during replacement and restarts with the original arguments. Android requires system approval. If the update cannot be verified or applied, open the release page to install it manually. The mod.io browser remains responsible for individual mod downloads.

## Experimental native renderer

This branch always starts the native renderer. It owns every frame from startup. It allocates no push buffer and creates no NV2A decoder or method worker. A remaining XDK command allocation or raw vertex submission logs the function and guest return addresses and stops the run. The output shader applies gamma, brightness, fades and the accessibility matrix together. Surface headers, vertical blank and resource fences still have XDK dependencies. Native overlays and debugger controls remain available. With `--gpu-threads=0` playback is synchronous. The default is one playback worker. A budget of two still uses a single playback worker. Two pictures can be in flight. If neither slot opens within one simulation tick, the title skips that picture.

The main world list draws lightmapped geometry. The character and first-person lists draw supported skinned meshes with their base textures. The renderer also handles sky, fog, ground cover, glass, projectiles, particles and camera blur. The opening movies, title screen and mission HUD render through the native paths. Mission samples do not establish coverage of every vehicle, menu or cutscene. Mods can register a producer with `graphics::SceneAPI` during startup. Use the debugger's scenario command for mission tests. The [renderer API](docs/renderer-api.md) documents scene submission, graph filters, motion and shader bindings. The asset interface remains a separate proposal.

## Mods

The renderer [schedules scene views](docs/renderer-api.md#scene-scheduling) with the shared frame graph. The native scene API includes [built-in mesh materials](docs/renderer-api.md#built-in-mesh-materials), [optional indexed visibility](docs/renderer-api.md#indexed-visibility), [scene filter registration](docs/renderer-api.md#registering-scene-filters), [compiled colour filters](docs/renderer-api.md#compiled-colour-filters), [on-demand motion vectors](docs/renderer-api.md#motion-vectors), persistent indexed batches, vertex shader storage, native frame targets and ordered scene producers. The [scene API](docs/renderer-api.md) passes the active camera and fog to BLACK and mods. Producers can subscribe to the world, character, first-person, translucent and ground-cover passes. Use the frame recorder and native frame surface in place of the removed GPU and GPUThread services. This branch drops custom model loading, weapon and ammunition registration, expanded actor and physics pools, scene draw callbacks, unit retention, mission script editing and mod networking. Mods using those features require source changes. Rebuild all mods once for loader ABI 94.0.0. The [mod SDK guide](docs/mod-sdk.md) covers service requirements, ownership and migration from ABI 93.0.0. The build reads the unique snake_case manifest namespace into `FOUNDRY_MOD_NAMESPACE` and the loader verifies it before construction.

Link the standalone SDK for [service contracts](docs/mod-sdk.md). Add [BLACK::Symbols](symbols/README.md) to compile known locations into your own mod. Mods can resolve their own new locations and provide features to dependents without a runtime update.

For native mods, link `bFoundry::Engine` and call `auto& context = services.Get<foundry::Native>().Open();` in `OnLoad`. Use `context.Self` for registrations. Its identity belongs to that load of the mod and remains valid through OnUnload. Use `context.Self.Identify("player_state")` at runtime or `constexpr foundry::Identifier State(FOUNDRY_MOD_NAMESPACE, "player_state");` at compile time. Look up other owners' names with `foundry::Identifier("example:player_state")`. Both parts allow up to 64 ASCII lowercase letters, digits and single internal underscores, starting with a letter. Invalid names produce an empty identifier. The SDK hashes the exact bytes of `namespace:name` using 64-bit FNV-1a without a trailing zero.

A mod is a folder in the mods folder with a `mod.json` and its library, named as each system names libraries after the mod's id in PascalCase: `libExampleMod.so` on Linux and `ExampleMod.dll` on Windows for `example-mod`. A mod's build makes both through `foundry_add_mod`, from [cmake/FoundryMod.cmake](cmake/FoundryMod.cmake), which the runtime's build includes:

```cmake
add_library(ExampleMod SHARED src/Mod.cpp)
target_link_libraries(ExampleMod PRIVATE bFoundry::SDK)
foundry_add_mod(ExampleMod
    ID example-mod
    UUID 00000000-0000-4000-8000-000000000001
    NAME Example
    AUTHOR you
    DESCRIPTION "What it does."
    VERSION 1.0.0
    MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/mod.json.in"
)
```

Its `mod.json.in` is the manifest with what the build fills in:

```json
{
  "schema_version": 1,
  "api_version": "@MOD_API_VERSION@",
  "namespace": "example",
  "id": "@MOD_ID@",
  "uuid": "@MOD_UUID@",
  "name": "@MOD_NAME@",
  "version": "@MOD_VERSION@",
  "author": "@MOD_AUTHOR@",
  "description": "@MOD_DESCRIPTION@",
  "executables": @MOD_EXECUTABLES@,
  "dependencies": [{ "id": "bfoundry", "version": "^2.0.0" }],
  "declared_dependencies": ["miniz", "SDL3"],
  "default_enabled": true
}
```

`declared_dependencies` is an optional list of display names. The MODS card lists them under **Libraries** alongside the mod requirements. bFoundry never looks them up, loads them, downloads them or checks their versions. Only `dependencies` affects mod selection and load order.

`executables` names the package's library for each system, as `{ "linux": "lib/linux/amd64/libExampleMod.so", "windows": "lib/windows/amd64/ExampleMod.dll", "android": "lib/android/aarch64/libExampleMod.so" }`. The mod's code gets the same as definitions: `FOUNDRY_MOD_ID`, `FOUNDRY_MOD_UUID`, `FOUNDRY_MOD_NAME`, `FOUNDRY_MOD_AUTHOR`, `FOUNDRY_MOD_DESCRIPTION`, `FOUNDRY_MOD_VERSION` and `FOUNDRY_MOD_LIBRARY` as strings, and `FOUNDRY_MOD_VERSION_MAJOR`, `_MINOR`, `_PATCH` and `FOUNDRY_MOD_API_VERSION` as numbers. A build leaves other platforms intact. Legacy manifests with single filenames still work. Android also accepts a flat Linux entry from an old ARM package.

`api_version` identifies the loader contract in [Mod.hpp](sdk/include/foundry/Mod.hpp). Export a class with `FOUNDRY_MOD`. The loader checks the module's required service revisions before creating its instance. A mod using only service tables can include [FoundryMod.cmake](cmake/FoundryMod.cmake) directly and link the header-only `bFoundry::SDK` target. Use [Native.hpp](include/foundry/Native.hpp) with `bFoundry::Engine` for linked C++ access to the following game facilities.

The game's functions the runtime has inventoried are in namespace `black` ([include/foundry/black/Black.hpp](include/foundry/black/Black.hpp)), by the game's own names where they are known: `black::FrontEnd::Draw`, `black::AptAdvance`, `black::Allocator::Malloc`. Each is found once as the runtime starts, at its place in the release being run where the game's code there is what it expects, and is null otherwise, so that what needs it is left out. A function is a `GFunction<Signature>::Resolved`, called as a `GFunction` is and hooked through `HookGroup` by its own calling convention, with no lookup by name; one whose signature is not known yet, and a variable, is a `GPointer<T>::Resolved`. Their locations and signature evidence live in [the standalone catalogue](symbols/include/black/Symbols.hpp). [Black.cpp](src/black/Black.cpp) binds those descriptions to the engine’s typed declarations.

Mods also find what they work on through `ModContext::Symbols`, the `GSymbolTable` of the game's functions and data at their addresses in the release being run ([include/foundry/GSymbolTable.hpp](include/foundry/GSymbolTable.hpp)), which preserves the original lookup strings. For example, the C++ declaration `black::Allocator::Malloc` is registered as `"Allocator::malloc"`. Each `GSymbol` has one name, such as `Allocator::malloc` or `MoviePlayer::preparePath`, and is found at once by that name or by its address; `GetFunction<R(Args...)>()` and `GetPointer<T>()` give what it is. Symbols are `shared_ptr`s the table holds only weakly: one stays named while the runtime or any mod holds it, so a symbol one mod names, others keep as long as they use it, and it leaves the table as the last lets it go. A name and an address are each one symbol's at a time: defining either again returns the symbol there only where name, address and kind all match.

A mod hooks the game's code through `ModContext::Hooks` ([include/foundry/HookGroup.hpp](include/foundry/HookGroup.hpp)): at an instruction, in place of a function, or after one returns, each by a `GSymbol` or an address. A typed function hook takes the function's signature and gets its arguments as their types, with a `GOriginal` that runs what it replaces, and returns its result:

```cpp
const auto applyDamage = context.Symbols.Function<int(GPointer<Actor>, float)>("Actor::applyDamage");
context.Hooks.HookFunction(applyDamage, [](GOriginal<int(GPointer<Actor>, float)>& original, GPointer<Actor> target, float amount)
{
    return original(target, amount * 2.0f);
}, bjit::guest::CallingConvention::Stdcall);
```

If you already hold a `GSymbol`, call `context.Hooks.HookFunction<Signature>(*symbol, hook, convention)` with the same signature as the hook's `GOriginal`. The overload returns `false` for a data symbol. The runtime removes a mod's hooks when it stops.

Once `OnLoad` has called `services.Get<foundry::Native>().Open()`, a mod works with the game's own code and memory through three types:

- `GPointer<T>` ([include/foundry/GPointer.hpp](include/foundry/GPointer.hpp)) is a pointer as the game stores it, four bytes wide, for the layouts of the game's structures; it reads as a host pointer, converts as one does, `GPointer<T>` to `GPointer<const T>`, and a null one reads as null.
- `GFunction<R(Args...)>` ([include/foundry/GFunction.hpp](include/foundry/GFunction.hpp)) calls a game function, from a hook or from any thread of the mod's own: a thread that is not the game's gets a kernel thread of its own on its first call. An argument it takes in a register is part of its signature, as `InRegister<bjit::guest::Register::ECX, T>`, and passed like the others: `GFunction<GPointer<const char>(InRegister<bjit::guest::Register::ECX, bjit::guest::Address>, std::uint32_t)>` is called as `lookup(table, id)`. A call the game unwinds past throws `TitleCallEnded`, which the hook it was made from catches.
- `GAllocator` ([include/foundry/GAllocator.hpp](include/foundry/GAllocator.hpp)) allocates and frees on the game's heap, through `black::Allocator::Malloc`, `Realloc` and `Free`, for memory the game takes as its own.

A mod gives and reads translated texts through the runtime's `I18n` ([include/foundry/I18n.hpp](include/foundry/I18n.hpp)), `foundry::GetRuntime().GetTexts()`: `Attach(context.ID, context.Directory)` gives it a source for its keys, named after its ID as `my-mod/greeting`, and their translations, from code or from a JSON file in its package, kept until the source is destroyed; `Text`, `Caption` and `Resource` read them in the language shown, and `GetRevision` changes as it does. Patterns name their arguments as `{count}`.

[The player's HUD](docs/hud.md) has its health and weapon panels as native scenes, which mods can restyle, move, replace and add to as the HUD is built.

Mods and the runtime tell each other what happens through events ([include/foundry/events/EventBus.hpp](include/foundry/events/EventBus.hpp)), `foundry::GetRuntime().GetEvents()`. An event derives from `EventOf<T>`, which names it by `T::Name`: the runtime's start with `foundry.`, a mod's with its ID. `Subscribe<T>(handler, order)` returns a `Subscription` that lasts until it is destroyed or reset; handlers of a lower order run first, on the publisher's thread. Any mod publishes its own with `Publish(event)`. The runtime publishes `PageSceneMade` as it makes a scene in place of a front end movie, and `TitleMenuBuilding` ([include/foundry/ui/screens/TitleMenu.hpp](include/foundry/ui/screens/TitleMenu.hpp)) with the title menu's buttons, which handlers add to, take from and reorder. A reloadable mod resets its subscriptions in its `Stop`.

A layout leaves the bytes it does not know as `Padding<Size>` ([include/foundry/Padding.hpp](include/foundry/Padding.hpp)), named `Unknown` and the offset they start at, as `Padding<0x24 - 0x20> Unknown20`.

`Logger` ([include/foundry/Logger.hpp](include/foundry/Logger.hpp)) writes to bRunner's log, each line under the mod's ID: `Logger::Info("loaded {} weapons", count)` gives `my-mod: loaded 3 weapons`, and `Logger::Warn` and `Logger::Error` mark theirs `warning:` and `error:`. `Logger::Debug` traces routine activity that only a debug build of the mod writes. The runtime's own lines go under `runtime`: release builds keep the mod loader's steps (each mod found, the load order, each library loaded and started with its hook count and time) and leave page, menu and font traces to debug builds.

Writes to the game's memory go through bJIT's `store`, so that what bRunner keeps of it, such as textures and vertices, follows.

`enabled.json` in the mods folder stores only the `enabled` map of UUIDs to booleans. The newest installed package for the current platform wins. External copies take precedence on ties. Import skips equal and older versions. When a pack contains upgrades, it keeps the full pack intact. The loader selects a single version of each mod at startup.

`ModContext::Directory` is a read-only [package path](https://github.com/raonygamer/bRunner/blob/dev/include/runner/package/Path.hpp). Open files relative to it with `runner::package::Input` for both loose and archived installations. Keep settings and caches in `DataDirectory`.

A mod with `"reloadable": true` can be enabled and disabled during play. A declared dependency remains resident until its consumers finish unloading. The loader withdraws owned hooks and scene registrations before calling `OnUnload`. It waits for active hooks off the title thread. A timeout retains the instance and its dependencies until shutdown. Release subscriptions, join workers and remove any separately registered callbacks before destruction. A subsequent activation gets a new instance.

A reloadable mod's `"activation"` says when it runs: `"always"`, the default, `"gameplay"`, only while a level is played, or `"frontend"`, only in the menus. It starts as the game gets there and stops as it leaves, and the MODS page shows it as "Waiting for gameplay" or "Waiting for frontend" meanwhile. A mod that is not reloadable can only be `"always"`.

## Building

Run `doxygen Doxyfile` from this directory to check the API documentation. The reference opens at `out/docs/html/index.html`. Missing documentation and invalid references fail the check and appear in `out/docs/warnings.txt`.

Building shaders requires the host tools `glslangValidator` (or `glslang`) and `spirv-val`. Install `glslang-tools` and `spirv-tools` on Ubuntu or use the Vulkan SDK on Windows. Android builds use the tools on the build host. CMake compiles the GLSL in [assets/shaders](assets/shaders) into the runtime package. Players need neither tool.

Linux builds need libcurl and OpenSSL headers (`libcurl4-openssl-dev` and `libssl-dev` on Ubuntu). HTTPS uses `libcurl.so.4` on demand. Runner verification tries system libcrypto first, then the private OpenSSL 3 shared library packaged with its license when available. Neither service is needed to launch a game or import local mods. Windows uses WinHTTP and BCrypt. Android uses the system HTTPS client, MessageDigest and PackageInstaller.

Android and Linux AArch64 builds use NEON for the packed physics passes and the ARM64 decoder from [Capstone](vendor/capstone) for the function browser. Initialize it with `git submodule update --init vendor/capstone` in this checkout. AMD64 builds use Zydis for both panes.

Use **Mods → Installed → Import** to select a trusted `.bmod` or `.bpack` on Linux, Windows or Android. The importer validates the manifests and each entry's checksum. Confirm the change and restart bRunner. A pack can include bFoundry and its dependent mods together. The running copy stays loaded until exit.

To install manually, put the archive directly in `mods/` beside `mods/bundled/`. On Android use `Android/media/dev.raony.brunner/mods/`. The newest version takes precedence. External copies win ties. Keep the bundled runtime for fallback.

Initialize all nested dependencies with `git submodule update --init --recursive`.

The runtime builds with bRunner, as its `packages/bFoundry` submodule, into `bundled/bfoundry@<version>` in the mods folder: `RUNNER_MODS_DIR`'s where it is set, as bRunner's builds set it to its `run/mods`, else `mods` beside bRunner's executable. Mods built with `foundry_add_mod` go to `<id>` in the same folder, and bRunner loads them from `RUNNER_MODS_DIR` too. A package carries a library for each system: a build leaves the other system's in place, so building for Linux and then for Windows into one folder, as bRunner's `tools/package-mods.sh` does, makes a whole package. On its own:

```sh
cmake -S . -B out/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBRUNNER_SOURCE_DIR=/path/to/bRunner
cmake --build out/build -j $(( $(nproc) * 4 / 5 ))
```

Native mods link the `bFoundry::Engine` target, which brings the runtime, bRunner, bJIT and bKRNL headers and shared libraries. The runtime is public: its headers are in `include/foundry/`, what `FOUNDRY_API` marks is exported, and `foundry::GetRuntime()` gives a mod the runtime's parts, as its features, controls and options. A mod may link the libraries of the mods it depends on as well: mods load after those they depend on, so the system's loader finds each library it imports already loaded, by its name.

## Status

The features the runtime had under Blackout Legacy's static recompiler depended on Windows and that recompiler's hooks, and are being rebuilt on bJIT and bRunner. The field of view and skipping the intros are back, the options menus and the interface's layout for a wide display are back. Pausing in the background, the colour blind modes, the FPS counter and the title menu's QUIT are back too. The translations and the input are back, the menus' footers and the controls' overlay with them. Texture replacement and a separate view model field of view remain outside the current feature set.

## License

GPL-3.0-only, see [LICENSE](LICENSE). libhat and nlohmann/json are MIT licensed. The prompts' artwork in `assets/prompts/` is the keyboard's keycaps from Kenney's Input Prompts, CC0, and the controllers' buttons from PromptFont, by Yukari Hafner and Severin Meyer, under the SIL Open Font License 1.1; their licences are beside it. The developer font in `assets/fonts/`, JetBrains Mono, which the runtime's own tools draw natively through bRunner, is under the SIL Open Font License 1.1, its licence beside it.
