# bFoundry

bFoundry is the runtime of [bRunner](https://github.com/raonygamer/bRunner)'s mods for **BLACK**. bRunner loads it from its mods folder before the game runs; it fixes what the game assumed of the original Xbox, then loads the other mods, which build on it. Its code is in namespace `foundry`.

## What it does

- **The game's fixes.** BLACK advances its world a thirtieth of a second each frame. The runtime gives its clock the time each frame took, capped at the console's, and scales what the game counts per frame, so that physics, debris, sounds, weapons, movement, the menus, the films and the reload blur keep the console's speed at any frame rate. It also skips a wait the loader adds for nothing, shortens the profile messages' hold, has the game write each disc job before flagging it, and has its sound streams' servicer and the disc thread's stream callbacks take turns. Its disc thread runs on a processor of its own here, and could otherwise run a job half-written or finish a stream's close while the servicer was checking it, which left a level's load, or its speech, waiting forever. Each fix checks the game's code where it changes it and is left out where the code differs, so both the USA and European releases are fixed. bRunner's `--console-timing` keeps the console's timing.
- **Features, as settings ask.** A wider or narrower field of view, and skipping the intro films. Their settings are in `mods/data/bfoundry/settings.json`, which the runtime fills with the defaults it reads:

  ```json
  {
      "display": { "fov": 70 },
      "cinematics": { "skip_intros": false }
  }
  ```

  `display.fov` is the field of view in degrees, from 45 to 140; the console's is 70. Aiming down a sight blends back to the sight's view. The weapon in hand is drawn with the world's field of view for now.
- **Its options in the game's menus.** The options are laid out as Blackout Legacy laid them out: features and mods add rows to shared pages by id (`include/foundry/ui/options/SharedPages.hpp`), each row at its order, and a page under another shows as a link on it once it has rows. The title menu's options page has an entry for each: GENERAL (skipping the intro films, pausing while the window is in the background, and the language) ahead of the game's own entries, INTERFACE (the menus' animations and their speed, and TEXT: SCALABLE FONTS, which traces the game's two bitmap fonts into outlines with Potrace, builds them into TrueType faces kept as Big.ttf and Small.ttf in the runtime's data folder (the small face takes its ©, ® and ™ from the big font's, which its own bitmap draws too small to trace) and read with FreeType, and has bRunner draw each glyph's pixels through a material that integrates its outline's coverage over the output pixel, artwork keeping its pixels; AA STRENGTH, from 0% to 200%, and SHARPNESS STRENGTH, from 0% to 100%, in steps of 25%; and GLYPH SPACING, side bearings measured from each letter's visible edges, as Blackout Legacy had them (`src/text/`); ICONS: SMOOTH ICONS, which builds the prompts' artwork into a chain of levels, the largest from its 128-pixel masks, and has bRunner draw each icon's pixels through a material that averages taps over the pixel's footprint at the level their spacing asks for, with AA STRENGTH, from 0% to 200%, and SHARPNESS STRENGTH, from 0% to 100% (`src/interface/artwork/IconFiltering.cpp`)) and, in both menus, INPUT (the game's crouch toggle, look inversion and vibration, then the mouse and keyboard and the controller), AUDIO (the game's sound and music volumes, then AUDIO OUTPUT: automatic, mono, 2.0 stereo or 5.1 surround) and DISPLAY, the runtime's own pages in place of the game's setup pages, which the title menu no longer opens; DISPLAY's links open over the options page and return to it (an FPS counter in the top left corner, the rate to a tenth, drawn with the game's own 2D text over everything else, the runtime's scenes included, a colour blind mode for protanopia, deuteranopia or tritanopia, FMV SCALE, which on a widescreen TV shows the films filling its width or at 4:3, the publishers' logos staying 4:3 and the menus' backgrounds widening to 16:9 (`src/cinematics/FilmFrame.cpp`), MONITOR with the display the window is on, its mode (fullscreen, borderless or windowed) and resolution, which wait for APPLY, the render scale, from 20% to 200% of the window's height, above the console's resolution keeping the game's glow and blur as wide and as bright as Blackout Legacy did, by having bRunner average a box of taps where a pass shrinks or blurs a target (`src/display/PostProcessSampling.cpp`), UI SCALE, from 50% to 125%, how large the runtime's own scenes draw, vertical sync, HDR output, which lifts the game's highlights toward the display's peak as Blackout Legacy did (NOT SUPPORTED where the display shows no HDR), the frame rate's limit (a rate, the display's refresh rate, or none) and the game's own brightness, with DEFAULTS for all of them (`src/display/`), and CAMERA with the field of view), and the title menu has a QUIT, and QUIT on Back, which asks with a native confirmation, the game's quit texts in it, and ends the game through bRunner; the pause menu's options page gets them the same way, though only the title menu's has been tried in game so far. The pages' screens are being rebuilt on the runtime's own scenes (below), not on the game's movies; until then the runtime's options do not show in the game's menus, and each keeps the value saved in settings.json. A row can open a page of its own. A row that cannot change now takes no presses. MOD SETTINGS is listed below the game's entries whether or not a mod has settings: each mod's tab is made with `ModSettingsPage` (`include/foundry/ui/options/ModSettingsPage.hpp`), whose toggles, ranges, choices, buttons, status lines and sub-pages are kept in settings.json in the mod's data folder.
- **The interface on a wide display.** The menus' row selector reaches the screen's edge and meets the side rails; each page's opening flash and corner markers play over the rows the page shows, the runtime's too; the menus' motion is drawn between the Flash player's frames, at the display's rate. The title screen's opening plays faster, and the menus' animations can be sped up or turned off, each page then opening at once. On a widescreen TV, the HUD keeps its 4:3 proportions, each item at its side of the screen. The player's HUD, the front end's Flash and the runtime's own 2D passes are marked as the interface, which bRunner draws at the window's resolution rather than the scene's, as Blackout Legacy did (`src/interface/`, `src/ui/animation/`).
- **Input.** The keyboard and mouse play as the console's first controller, with keys bound by where they sit and labelled as the user's layout prints them, and the mouse turning the view; the host's controllers stand on the console's ports, with their buttons rebound, their sticks' dead zone and sensitivity, rumble, gyro aiming, and a DualSense's adaptive triggers for each weapon. In the menus the mouse points and clicks, and the profile's name is typed on the keyboard. INPUT, which the game's CONTROLLER SETUP is renamed to, sets them: the pause menu's entry, which takes the pause page's TOGGLE CROUCH, INVERT LOOK and VIBRATION, as the title menu's CONTROLLER SETUP has them, and rows on the title menu's CONTROLLER SETUP page, open MOUSE AND KEYBOARD (the mouse's settings, the keys bound, which a press then the key binds, Delete clears, and Escape cancels) and CONTROLLER (its settings, the adaptive triggers, the buttons bound, the gyro), each with RESTORE DEFAULTS (`src/input/`). The game's text names the buttons as bound: its hints and the pickups' prompts show the key or the controller's button, drawn from the prompts' artwork within the game's own text, START is the controller's own start button or ENTER, and the console's storage is the PC's; a key bound to it hides the HUD (`src/interface/prompts/`, `src/interface/artwork/`). The menus' footers show the bound key or button in place of the game's icons, and while the player's HUD shows, the main controls and a DualSense's triggers' resistance are drawn beside it (`src/interface/ControlSurface.cpp`, `src/interface/GameCanvas.cpp`). The HUD's panels for other mods are still to come.
- **The front end's Flash player.** BLACK's menus run on EA's Apt, a Flash player. The runtime names Apt's functions by Apt's own names, which the debug information of another game built on Apt gives (The Sims 2: Castaway, decompiled in [HaydnTrigg/Castaway](https://github.com/HaydnTrigg/Castaway)), and lays out its values and clips in `src/apt/`. Through them it sets and reads ActionScript variables and members, makes strings, calls methods and duplicates clips, as the game's own code does, which the options menus are built on. [docs/apt.md](docs/apt.md) maps where the game meets Apt: its lifecycle, the callbacks the game gives it, the natives and extern variables ActionScript reaches the game through, the methods the game calls in the movies, the page groups and the navigation.
- **Translations.** The runtime's own texts, the options' labels and values among them, show in English, French, German, Italian or Spanish, from `assets/translations/`; GENERAL's LANGUAGE chooses one, or the system's. A text missing in a language falls back through its parent language to English. The game's own text and speech follow where the disc has them: as the game starts, the runtime finds which languages' strings and speech banks the disc carries, sets the game's language to the one chosen, and plays each mission's speech in it, whatever the language of the game's strings. One hook on the game's string lookup shows the runtime's text in place of the game's strings (`src/i18n/`).
- **Scenes of its own.** A stack of native scenes, drawn over the game at the end of each frame with the game's own 2D drawing. Modal scenes take the input from the game, and a scene can hide the Apt menus. Each scene holds a tree of nodes, laid out on a canvas of 1080 lines however large the window, which a canvas scaler sets (by height, by width, expanding, fixed or in pixels) and UI SCALE on DISPLAY shrinks or grows, by length, margin, padding and alignment, transformed, and drawn and arranged by plain data components kept in one array per type (`Stack`, `Fill`, `Text`, `Image` and `Selectable` among them, and a mod's own), with a focus that the controller, the keyboard and the mouse move; a node's drawing is recorded once and kept until it changes, and `NodeBlueprint`s build kinds of node whole. Mods use them through `GetRuntime().GetScenes()` (`src/ui/scene/`, [docs/ui-scenes.md](docs/ui-scenes.md)). The screens are being rebuilt on it, natively and laid out for the display's shape; each in place of one of the front end's movies through `GetRuntime().GetPages()`, which use no Apt and call the game's own functions ([docs/front-end-pages.md](docs/front-end-pages.md)): the loading screen, and PRESS START's behaviour and still screen so far (`src/ui/screens/`).
- **A debug overlay.** F7 opens a panel over everything, drawn as the menus are but smaller, with their sounds, in JetBrains Mono drawn natively through bRunner: it starts any of the campaign's missions at any difficulty, from the front end or in a mission, plays, skips, restarts and loops the front end's films, opens any page the front end has loaded, and turns the native pages off to compare them with the game's movies. In a mission it flies a free camera, makes the player invulnerable with endless ammunition, heals them or moves them to the camera, and commands the AI: freezes it, makes it ignore the player, sets characters on each other, carries one in front of the camera, brings or visits it, heals it, arms it with another weapon or takes it out. F8 shows a log console top right and F9 log toasts bottom right, coloured by source: blocks bJIT translates, what Magnum does to them, what the kernel and the game report, and the runtime's and mods' lines ([docs/debug-overlay.md](docs/debug-overlay.md)).
- **Mods.** It finds the mods in bRunner's mods folder and its `bundled` folder, picks one version of each, orders them by their dependencies and starts them, then stops them in reverse once the game has stopped; those marked `reloadable` start and stop as the user turns them on and off. MODS, where the user turns mods on and off, imports a `.bmod` or `.bpack` chosen in the system's file dialog, read on a thread of its own (`src/mods/ModImports.cpp`), and restarts the game through bRunner, is being rebuilt on the runtime's own scenes; the mods' choices are kept meanwhile.

## Mods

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
  "api_version": @MOD_API_VERSION@,
  "id": "@MOD_ID@",
  "uuid": "@MOD_UUID@",
  "name": "@MOD_NAME@",
  "version": "@MOD_VERSION@",
  "author": "@MOD_AUTHOR@",
  "description": "@MOD_DESCRIPTION@",
  "executables": @MOD_EXECUTABLES@,
  "dependencies": [{ "id": "bfoundry", "version": "^5.0.0" }],
  "default_enabled": true
}
```

`executables` names the package's library for each system, as `{ "linux": "libExampleMod.so", "windows": "ExampleMod.dll" }`. The mod's code gets the same as definitions: `FOUNDRY_MOD_ID`, `FOUNDRY_MOD_UUID`, `FOUNDRY_MOD_NAME`, `FOUNDRY_MOD_AUTHOR`, `FOUNDRY_MOD_DESCRIPTION`, `FOUNDRY_MOD_VERSION` and `FOUNDRY_MOD_LIBRARY` as strings, and `FOUNDRY_MOD_VERSION_MAJOR`, `_MINOR`, `_PATCH` and `FOUNDRY_MOD_API_VERSION` as numbers. A build removes the libraries of earlier builds from the package.

`api_version` is the mod ABI, `ModABIVersion` in [include/foundry/Mod.hpp](include/foundry/Mod.hpp): the library exports `FoundryQueryMod`, and its `Start` gets a `ModContext` with bRunner's `runner::Context`, the mod's `HookGroup`, and its view of the symbol table. Mods built for an earlier ABI need porting; those for the `X86Context` API (`api_version` 2) need rewriting on this one.

The game's functions the runtime has inventoried are in namespace `black` ([include/foundry/black/Black.hpp](include/foundry/black/Black.hpp)), by the game's own names where they are known: `black::FrontEnd::Draw`, `black::AptAdvance`, `black::Allocator::Malloc`. Each is found once as the runtime starts, at its place in the release being run where the game's code there is what it expects, and is null otherwise, so that what needs it is left out. A function is a `GFunction<Signature>::Resolved`, called as a `GFunction` is and hooked through `HookGroup` by its own calling convention, with no lookup by name; one whose signature is not known yet, and a variable, is a `GPointer<T>::Resolved`. Their places, code and evidence are in [src/black/Black.cpp](src/black/Black.cpp).

Mods also find what they work on through `ModContext::Symbols`, the `GSymbolTable` of the game's functions and data at their addresses in the release being run ([include/foundry/GSymbolTable.hpp](include/foundry/GSymbolTable.hpp)), which preserves the original lookup strings. For example, the C++ declaration `black::Allocator::Malloc` is registered as `"Allocator::malloc"`. Each `GSymbol` has one name, such as `Allocator::malloc` or `MoviePlayer::preparePath`, and is found at once by that name or by its address; `GetFunction<R(Args...)>()` and `GetPointer<T>()` give what it is. Symbols are `shared_ptr`s the table holds only weakly: one stays named while the runtime or any mod holds it, so a symbol one mod names, others keep as long as they use it, and it leaves the table as the last lets it go. A name and an address are each one symbol's at a time: defining either again returns the symbol there only where name, address and kind all match.

A mod hooks the game's code through `ModContext::Hooks` ([include/foundry/HookGroup.hpp](include/foundry/HookGroup.hpp)): at an instruction, in place of a function, or after one returns, each by a `GSymbol` or an address. A typed function hook takes the function's signature and gets its arguments as their types, with a `GOriginal` that runs what it replaces, and returns its result:

```cpp
const auto applyDamage = context.Symbols.Function<int(GPointer<Actor>, float)>("Actor::applyDamage");
context.Hooks.HookFunction(applyDamage, [](GOriginal<int(GPointer<Actor>, float)>& original, GPointer<Actor> target, float amount)
{
    return original(target, amount * 2.0f);
}, bjit::guest::CallingConvention::Stdcall);
```

Its hooks are removed once it stops.

Once its `Start` has called `foundry::Mod::Initialize(context)`, a mod works with the game's own code and memory through three types:

- `GPointer<T>` ([include/foundry/GPointer.hpp](include/foundry/GPointer.hpp)) is a pointer as the game stores it, four bytes wide, for the layouts of the game's structures; it reads as a host pointer, converts as one does, `GPointer<T>` to `GPointer<const T>`, and a null one reads as null.
- `GFunction<R(Args...)>` ([include/foundry/GFunction.hpp](include/foundry/GFunction.hpp)) calls a game function, from a hook or from any thread of the mod's own: a thread that is not the game's gets a kernel thread of its own on its first call. An argument it takes in a register is part of its signature, as `InRegister<bjit::guest::Register::ECX, T>`, and passed like the others: `GFunction<GPointer<const char>(InRegister<bjit::guest::Register::ECX, bjit::guest::Address>, std::uint32_t)>` is called as `lookup(table, id)`. A call the game unwinds past throws `TitleCallEnded`, which the hook it was made from catches.
- `GAllocator` ([include/foundry/GAllocator.hpp](include/foundry/GAllocator.hpp)) allocates and frees on the game's heap, through `black::Allocator::Malloc`, `Realloc` and `Free`, for memory the game takes as its own.

A mod gives and reads translated texts through the runtime's `I18n` ([include/foundry/I18n.hpp](include/foundry/I18n.hpp)), `foundry::GetRuntime().GetTexts()`: `Attach(context.ID, context.Directory)` gives it a source for its keys, named after its ID as `my-mod/greeting`, and their translations, from code or from a JSON file in its package, kept until the source is destroyed; `Text`, `Caption` and `Resource` read them in the language shown, and `GetRevision` changes as it does. Patterns name their arguments as `{count}`.

Mods and the runtime tell each other what happens through events ([include/foundry/events/EventBus.hpp](include/foundry/events/EventBus.hpp)), `foundry::GetRuntime().GetEvents()`. An event derives from `EventOf<T>`, which names it by `T::Name`: the runtime's start with `foundry.`, a mod's with its ID. `Subscribe<T>(handler, order)` returns a `Subscription` that lasts until it is destroyed or reset; handlers of a lower order run first, on the publisher's thread. Any mod publishes its own with `Publish(event)`. The runtime publishes `PageSceneMade` as it makes a scene in place of a front end movie, and `TitleMenuBuilding` ([include/foundry/ui/screens/TitleMenu.hpp](include/foundry/ui/screens/TitleMenu.hpp)) with the title menu's buttons, which handlers add to, take from and reorder. A reloadable mod resets its subscriptions in its `Stop`.

A layout leaves the bytes it does not know as `Padding<Size>` ([include/foundry/Padding.hpp](include/foundry/Padding.hpp)), named `Unknown` and the offset they start at, as `Padding<0x24 - 0x20> Unknown20`.

`Logger` ([include/foundry/Logger.hpp](include/foundry/Logger.hpp)) writes to bRunner's log, each line under the mod's ID: `Logger::Info("loaded {} weapons", count)` gives `my-mod: loaded 3 weapons`, and `Logger::Warn` and `Logger::Error` mark theirs `warning:` and `error:`. The runtime's own lines go under `runtime`.

Writes to the game's memory go through bJIT's `store`, so that what bRunner keeps of it, such as textures and vertices, follows.

`enabled.json` in the mods folder holds the user's choices: `enabled`, by UUID, and `versions`, the version to load where several are installed.

A mod whose manifest has `"reloadable": true` starts as soon as the user turns it on and stops as soon as they turn it off, without restarting the game, where what it needs is loaded or reloadable too and no loaded mod names it. Once it has stopped, its library is closed, on a thread of its own, after bJIT has seen every game thread leave its hooks and the system lets it go; otherwise the library stays until the game exits and the mod waits for the next run. Such a mod's `Stop` leaves nothing that runs its code: it destroys its `ModSettingsPage`, its `I18n` sources and its event subscriptions, joins its threads, and takes back what it handed the runtime or bRunner. Its hooks and symbols go by themselves. A library loaded again starts with its state anew.

A reloadable mod's `"activation"` says when it runs: `"always"`, the default, `"gameplay"`, only while a level is played, or `"frontend"`, only in the menus. It starts as the game gets there and stops as it leaves, and the MODS page shows it as "Waiting for gameplay" or "Waiting for frontend" meanwhile. A mod that is not reloadable can only be `"always"`.

## Building

The runtime builds with bRunner, as its `packages/bFoundry` submodule, into `bundled/bfoundry` in the mods folder: `RUNNER_MODS_DIR`'s where it is set, as bRunner's builds set it to its `run/mods`, else `mods` beside bRunner's executable. Mods built with `foundry_add_mod` go to `<id>` in the same folder, and bRunner loads them from `RUNNER_MODS_DIR` too. A package carries a library for each system: a build leaves the other system's in place, so building for Linux and then for Windows into one folder, as bRunner's `tools/package-mods.sh` does, makes a whole package. On its own:

```sh
cmake -S . -B out/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBRUNNER_SOURCE_DIR=/path/to/bRunner
cmake --build out/build -j $(( $(nproc) * 4 / 5 ))
```

Mods link the `bFoundry::SDK` target, which brings the runtime's, bRunner's and bJIT's headers and shared libraries. The runtime is public: its headers are in `include/foundry/`, what `FOUNDRY_API` marks is exported, and `foundry::GetRuntime()` gives a mod the runtime's parts, as its features, controls and options. A mod may link the libraries of the mods it depends on as well: mods load after those they depend on, so the system's loader finds each library it imports already loaded, by its name.

## Status

The features the runtime had under Blackout Legacy's static recompiler depended on Windows and that recompiler's hooks, and are being rebuilt on bJIT and bRunner. The field of view and skipping the intros are back, the options menus and the interface's layout for a wide display are back. Pausing in the background, the colour blind modes, the FPS counter and the title menu's QUIT are back too. The translations and the input are back, the menus' footers and the controls' overlay with them. Still to come: the text options, fonts, textures, and the view model's own field of view, which needs bRunner to draw the weapon with a projection of its own.

## License

GPL-3.0-only, see [LICENSE](LICENSE). libhat and nlohmann/json are MIT licensed. The prompts' artwork in `assets/prompts/` is the keyboard's keycaps from Kenney's Input Prompts, CC0, and the controllers' buttons from PromptFont, by Yukari Hafner and Severin Meyer, under the SIL Open Font License 1.1; their licences are beside it. The developer font in `assets/fonts/`, JetBrains Mono, which the runtime's own tools draw natively through bRunner, is under the SIL Open Font License 1.1, its licence beside it.
