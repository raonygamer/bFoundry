# Debug overlay

F2 toggles **Display → FPS Counter** and saves the choice. The top-left number is the game frame rate. With frame generation, the number in parentheses includes the additional frames presented.

**Interface → FPS Counter Size** scales both displays from 0.5× to 3×. F3 toggles **Interface → Frame Statistics** without changing the F2 setting. The menu also works with touch and a controller.

The graph shows the last 120 title frame intervals in milliseconds, newest on the right. P95 is the 95th percentile over the visible samples. The axis expands for slower scenes. Amber bars exceed the 60 Hz frame budget by more than 5%. Red bars exceed the graph range. Generated frames count toward FG only.

CPU shows how many cores bRunner used on average. TITLE shows the title thread’s share of one core. GPU time comes from completed Vulkan frames, smoothed over recent samples. Where available, the GPU percentage and clock are device-wide readings. On supported Adreno devices the two MHz readings show the current clock and its current ceiling. Linux can report CPU and GPU temperatures in Celsius. Android HEAT measures thermal pressure relative to the severe throttling threshold (100%). OS THROTTLE is Android’s reported thermal state. The GPU ceiling can change even when Android reports NONE. Unsupported sensors are omitted.

Launch with `--cheats` to enable F7. Mods can deny access for a session through [DebugMenuAccess](../include/foundry/ui/debug/DebugMenuAccess.hpp). A denial closes the workspace, including pinned tools, and clears active player, camera and enemy overrides. F2 and F3 remain available without the flag. The authenticated HTTP debugger has its own launch options.

F7 switches between gameplay and an interactive workspace. Use the launcher to open a tool or bring one forward. You can leave as many tools open as you need. The game continues running unless you stop it with the instruction debugger.

- Drag a title bar to move a window. Drop it on an edge or corner to dock. Drag the title away to undock. Drag the lower right grip to resize. MAX fills the desktop and FREE restores the floating size.
- F4 switches between editing and WATCH. In WATCH you control the game with all open tools still visible. F7 returns to play with only pinned tools visible. F7 restores the arrangement for this session.
- With SCENE or ENEMIES in front, click outside the panels to pick a box or actor in the world. Escape cancels a placement. Red UNSAFE actions can disrupt the mission. Activate the same row twice to confirm.
- X closes a tool. Escape backs out of the focused tool, closes it at the root and returns to play when no windows remain.
- Click a FILTER field and type part of a name, value or thread ID. Delete clears it. Enter or Escape ends text entry. Use the wheel over a list or navigate its rows with the keyboard or controller.

The [local debugger API](debug-http.md) exposes these tools to scripts. It is off by default.

Opening the workspace plays the front end's expand cue. Selecting a tool uses the short navigation click. The title-thread tools share bFoundry's scene tree and native developer font.

## Functions

Choose **F7 → FUNCTIONS** during ordinary play to inspect the optimized translations. The same browser is available in the independent instruction inspector while the title is stopped. In that mode, **AT EIP** selects the paused instruction and **TO CODE** takes the current row to the breakpoint view. Instruction stops require `--debugger`, which deliberately disables Magnum and translation rules.

Use the filter to search by symbol, hexadecimal guest address or libhat byte pattern such as `sig 55 8B EC ?`. Delete clears the filter. **LIST** includes registered functions and inferred call destinations. CALL shows a candidate followed by its first bytes. Embedded data can look like a call and indirect-only functions can be absent. Signature matches can start inside instructions. Inspect the bytes before emitting code.

- Teal addresses in LIST have cached entries. Select one to view its reachable i386 instructions. FOLLOW visits the direct target of a selected call or jump. BACK returns to the previous visit.
- Click either instruction column to select its counterpart. A rule covering multiple guest instructions shares a single host range. The guest byte header starts each group in the host column. Wheel movement scrolls the column under the pointer. A narrow window switches to LIST, i386 and a host tab labeled AMD64 or AArch64. The AArch64 view advances four bytes per instruction and shows unknown encodings as `.word`.
- **DIFF** compares the selected block. A minus sign marks a removed instruction and a plus sign marks an insertion. Expand long removals inline. Click DIFF again to see the cached instructions with host addresses. Hover over an insertion to see its address.
- Turquoise **T1** shows the i386 rewrite. Blue **T2** and gold **RULE** compare plain native lowering after T1 with the cached output. T2 changes how bJIT emits host code, so the plain version is generated on demand. It never runs. A shared rule compares against all the rows it replaced.
- **HOOK** shows callback setup in pink. **BIND** marks host dispatch, **WATCH** a patch point and **PROBE** a debugger check. Numbered hook labels describe current registrations. A block’s other annotations record decisions when it was translated. Toggle DISPATCH to ORIGINAL to prefer an already cached CallOriginal block.
- Changing blocks replaces the temporary comparison. Turning off DIFF or hiding the window releases it. A pinned window stays live while visible.
- REFRESH rereads code and bindings. EMIT translates missing reachable blocks without running them. INVALIDATE requires a second click and retires both variants at the visited instruction addresses. Active threads can regenerate code immediately. A guest thread already inside a retired block can finish it.

The [local debugger API](debug-http.md#function-lookup-and-translation-history) documents search syntax, control-flow limits and the same operations for scripts.

## CPU

In an ordinary run, select Magnum T1, Magnum T2 and each translation rule independently. These session choices affect new translations. REBUILD CACHED CODE asks for confirmation before retiring all active translations. Code already running may finish. Old blocks remain allocated until exit, so prefer targeted invalidation for repeated experiments.

HOOKS lists registrations by owner and guest address. Managed hooks from started mods appear first. Toggling one preserves its place in the registration order. The callback remains owned by the mod even while disabled. Internal and unmanaged hooks are read-only here. Mods can use `GetRuntime().GetMods().GetHookOwner(id)` and `SetHookEnabled(id, enabled)` on the title thread.

For instruction stops, start with `--debugger --gpu-threads=2`. Open INSTRUCTION DEBUGGER for a running view or press F6 to request a stop on all threads from anywhere. The inspector also opens on a breakpoint. The window loop draws the inspector over the last completed game frame while the title is stopped. STATE, CODE, DETAILS and SYSTEM open independently. Move, dock, resize and close these windows as needed. Space hides all tools for an unobstructed view. The stepping keys still work. Press Space again or click to restore the tools. F5, F7 or Escape resumes all threads and returns to the previous view.

Use Up and Down or click a thread. PENDING beside H and an address means the thread is in a host call. It can stop when it returns to the guest. RUN ONE can release a thread another is waiting for. F11 steps into a call, F10 steps over, and Shift+F11 steps out. Select the instruction rate and press PACE to run the selected thread slowly.

GO TO ADDRESS accepts a hexadecimal guest address. Press Enter to show the code there or Escape to cancel entry. Scroll down over CODE to decode later instructions and up to revisit the boundaries you passed. Click an instruction to add a global breakpoint. Amber markers apply to all threads. Magenta markers come from a breakpoint scoped to the selected thread. Clicking a marked instruction clears that thread’s point first, then the global one. FOLLOW restores the view at EIP. The amber register values changed since the preceding stop on that thread.

DETAILS has three views.

- SIMD shows XMM in hexadecimal, highest lane first. On AMD64, ST rows show the x87 values and their physical MMX aliases. On AArch64 the translator uses separate scalar and vector registers and does not reconstruct x87 tags.
- MEMORY reads seven words starting at the paused ESP. Select a stack slot or enter a guest address to watch a word independently of the stack. Click a watch to remove it. The values show the same four bytes as hexadecimal and as a float. A mark highlights recent changes. Other threads can still write these addresses.
- BLOCKS captures the current dispatch entries in address order. ORIG marks guest code reached through `CallOriginal`. It focuses the translation containing the stopped host instruction when available. Scroll over the list or use the arrows. Select a block to disassemble it. INVALIDATE ENTRY retires translations covering that address, so future calls translate it again. Code already executing can finish. Use REFRESH to see later translations.

## SYSTEM

SYSTEM, THREADS and the independent CPU inspector share one sampler. THREADS lists every thread in the process, including driver and overlay workers. Magenta names identify threads that registered their role with bRunner. The title, main, render and NV2A threads stay at the top when scrolling as space permits. CPU is measured in logical cores, so 200% means two full cores. Short intervals can be noisy because thread CPU counters advance in OS ticks. RAM is the process resident set. BLACK's CRT heap shows segment and large-block storage separately from the process. Occupied bytes include allocator overhead. The figure excludes memory allocated directly by the engine outside that heap.

Mods can include `<foundry/debug/Performance.hpp>` and call `GetRuntime().GetPerformance().GetLatest()` on any thread during the runtime's lifetime. This returns the last immutable sample immediately and requests fresh counters when due. It returns null on first use. History spans up to 30 seconds with at most four readings per second. Unavailable readings leave gaps. No OS enumeration runs when nobody requests samples.

## PHYSICS

Turn on RECORD SOLVER to capture each dynamics update, including with normal release translations. Recording continues when F7 closes. Turn recording off to detach the hook. PREVIOUS STEP stops the recorder and browses back through the last 240 updates. NEXT STEP advances through the recording. Neither control changes the simulation. Restarting recording follows the newest step.

Use SOLVER TABLE to cycle through active bodies, contacts and joints. Scroll to read more rows. PROJECTION switches between X/Y and Z/Y. The white dots are active bodies. Green links join constrained bodies, including sleeping ragdolls. Amber crosses mark the first point of each contact and the lines show its normal. The projection fits the recorded bodies, or just the joint endpoints in the joints view.

The game tests candidate pairs before emitting zero or more contacts per pair. The recorder copies the world-space points at the end of collision detection before the solver overwrites them. MOVE and TURN are magnitudes per step. Compare them with the displayed duration when varying frame rate. Addresses identify objects within one sample and the game can reuse them.

Mods can include `<foundry/debug/MissionTools.hpp>` and call `GetRuntime().GetMissionTools().GetPhysics()`. Call `Start()` and `Stop()` on the title thread. `GetStep(ago)` returns an independent immutable copy on any thread, empty outside the recorded range. Each sample retains up to 256 active bodies, 128 joints and 512 contacts, alongside the complete counts. The recorder does no work in the solver while disabled.

## SETTINGS

Open a category with Enter, controller Confirm or a click. Left and right adjust the selected value. You can also click the left or right half of a value between arrows. Monitor changes await Apply. Defaults and rebinding use their page's own handlers. Leaving a page calls its save and release callback, including when closing F7. The list comes from the runtime option catalog and includes registered mod pages.

## Calling the tools

Mods can call these operations on the title thread with F7 closed. For example, this function checks that a campaign mission can start before discarding the current run.

```cpp
#include <foundry/Runtime.hpp>
#include <foundry/debug/MissionTools.hpp>

foundry::debug::MissionStatus StartLevel(std::uint8_t level)
{
    return foundry::GetRuntime().GetMissionTools().StartMission(level);
}
```

[MissionTools](../include/foundry/debug/MissionTools.hpp) also exposes the player, camera, enemies, difficulty and [film controller](../include/foundry/debug/FilmControl.hpp). A repeated film request waits for a stopped frame even if the initiating scene closes. Use [FrontEnd](../include/foundry/black/FrontEnd.hpp) to enumerate and open loaded pages. Construct an [OptionNavigator](../include/foundry/ui/options/OptionNavigator.hpp) over `GetRuntime().GetOptions()` to visit the same settings from a mod. Keep the visit on the title thread and close it before releasing the mod. Pass the current row and command each frame during rebinding, including frames with no new button press.

## MISSIONS

Choose a campaign mission or a registered layout once PRESS START has selected a controller.

- **DIFFICULTY** steps through EASY, NORMAL, HARD and BLACK OPS (`Game::Difficulty`, 0x2014C), for the next mission started.
- Then the campaign's eight missions, in the game's order (`Mission::Levels`, 0x288648), by number and name, the one being played tagged PLAYING. Selecting one starts it from its first stage, whether it is unlocked or not, and closes the overlay, as Blackout Legacy's debug panel did: it sets the level, stage 1 and the byte StartNewMission sets (`Game::Level`, `Stage`, `NewMission`, 0x2020C to 0x2020E), then, in the front end, runs StartNewMission past its level 0 (`Mission::StartNew`, 0x20DE00), which plays the level's opening film through the FMVPlayer page and then loads it; in a mission, runs the pause menu's RESTART (`Mission::Restart`, 0x124190), which loads it at once. Not before PRESS START has taken a controller (`Input::Map`), while the front end changes pages, or during a load. Starting one discards the run being played.

### Checkerboard

Choose **9 Checkerboard** for a 24 × 24 metre test level with one-metre squares. It starts through the restart path, bypassing the campaign intro. The player starts at (0, 0, −4) facing positive Z. The car and metal prop are original objects. The steps, obstacles and boundary walls are test fixtures. **CLEAR FIXTURES** leaves the floor and original objects in place.

bFoundry retains Veblensk's sky, resource dictionaries and disc ID 0. It rebuilds the first geometry and stage buffers before relocation. The city sectors, emitters and mission event list are removed. The ground uses two collision faces. Two unlinked character templates remain available through ENEMIES. The runtime supplies the checkerboard draw and solver floor. The disc, eight campaign entries and profile layout are unchanged. When switching between the test and retail layouts, the loader discards the previous layout's cached buffers.

On the title thread a mod can register a layout through [LevelRegistry](../include/foundry/debug/LevelRegistry.hpp). The definition is copied. Allocate an unused ID from 10 through 254 and check the result. ID 9 is built in.

```cpp
auto& levels = foundry::GetRuntime().GetMissionTools().GetLevels();
foundry::debug::Level layout = { 10, "Drop test", 0, {}, {} };
layout.Boxes.push_back({ { 0.f, 3.f, 2.f }, { .5f, .5f, .5f }, false });
const bool registered = levels.Register(std::move(layout));
```

Use resource ID 0 for the stripped layout. Other valid disc IDs create an elevated test platform with that mission still running. Centres and pickup positions are relative to the floor. Supply up to 23 boxes and 32 pickups. Call `levels.Unregister(10)` after leaving the layout. Removing a pending or active layout fails.

### Inspecting unit files

Build target `bUnit` in the bRunner build. Run the following from its bin directory with an extracted copy of your own disc.

```sh
./bUnit inspect "$level/Unit_01.bin"
./bUnit inspect "$level/stg_0001/StUnit01.bin"
./bUnit flat "$level" ./checkerboard
```

Set `level` to the extracted `levels/level_00` directory. Inspection accepts version 24 unit headers and version 3 stages. The flat command requires the supported original pair and a new directory. It emits geometry and stage data for inspection, with two authored props. Playing the layout also requires the original resources and the runtime. The in-game loader builds the pair in memory and reserves extra prop slots automatically.

## PLAYER

What the debug overlay does to the player in a mission (`foundry::debug::MissionTools`, `src/debug/`), on the title's thread at the end of each frame:

- **FREE CAMERA** flies the world's camera away from the player (`debug::FreeCamera`). Turning it on gives the input back to the game, the overlay left shown, so that it flies at once: the mouse turns it, W, A, S and D move it, Space and Ctrl raise and lower it, and Shift makes it four times faster. Meanwhile the player's controls hold still (`ControllerPorts::Capturer::FreeCamera`), the mouse's motion turns the camera, not the player's view (`DesktopWindow::SetDiverted`), and the weapon in hand is not drawn. It flies after the camera's own update (`GameCamera::Update`, 0xD2F40), which goes on, by rewriting its frame, while the display's camera looks through the player's (`Display::Camera` targets `Camera::View`, with `Camera::Active` set). It lands, back on the player, when turned off, and wherever the camera is not the player's, as when the level changes. While the overlay or another scene takes the input, it holds still. F7 focuses the overlay again.
- **CAMERA SPEED** steps through 2, 4, 8, 16, 32 and 64 metres a second.
- **MOVE TO CAMERA** puts the player's feet 1.7 m below the camera, facing where it looks, as the game's scripts place characters (`Character::Place`, 0x1CCCA0), and lands it.
- **INVULNERABLE** keeps the player's flag that ignores damage (`Character::Invulnerable`, +0x8F2) set.
- **ENDLESS AMMO** holds the weapon in hand's rounds at the most it has had.
- **HEAL** gives the player back the most health they have had, which its tag shows with their health now.

POSITION can mark the current pose, recall it in the same area or change elevation. HEALTH sets a fraction of the highest health observed for this player. CAMERA SPEED selects a flight speed from the dropdown.

## ENEMIES

Click a character in the world while this panel is focused to inspect it. Use the placement action and click again to move it. The nearest test fixture blocks picking through it.

The characters the AI runs in the mission, the squad's and the enemies' (`debug::EnemyDirector`): its 16 brains (`AIManager::Current`, 0x2D1988), each named by its index and the character it runs.

- **SPAWN ENEMY** offers one independent spawn point per enemy type in the loaded mission. Choose a type to place it six metres ahead, facing the camera. The new actor opens in the existing character controls. The game continues running during selection.
- On the title thread, `EnemyDirector::GetSpawns()` returns all standalone sources. Pass a source to `Spawn` for camera placement or `SpawnAt` for world coordinates and yaw in radians. Both return an optional zero-based brain slot. `Move` repositions it and `Remove` requests cleanup at the next game update. Slots can be reused. Discard sources and slots when leaving the mission.
- Creation uses the game's character factory and leaves the script's actor pointer and remaining count alone. Full pools, unavailable symbols, squad records and linked encounters cannot be used for debug spawns.
- **FREEZE ALL** stops every character the AI runs thinking, aiming and firing: their brains' thinking (`AIBrain::Think`, 0x1E5F70) is skipped and their trigger let go, but for a character dying or leaving, which still needs it.
- **AI IGNORES ME** scores the player below any target (`TargetRecord::Score`, 0x193CF0), so that the enemies leave the player alone, but where a target set says otherwise.
- **REMOVE ALL ENEMIES** takes every enemy out of the level, as the level's scripts do (`AIBrain::Remove`); the squad stays.
- Then each character, its tag its health, how it fires, and FROZEN or CARRIED. Selecting one shows its rows; the first goes back.
  - **TARGETS** shows who it goes after: ME, another character, A POINT the level marks, or NOBODY.
  - **FREEZE** freezes it alone.
  - **CARRY** holds it 5 m in front of the camera each frame, facing it, and gives the input back to the game, so that looking around, or flying, carries it; turned off, it drops.
  - **BRING HERE** puts it 6 m ahead of the camera, facing it, on the player's floor, or below the camera while it flies.
  - **GO TO** puts the player 4 m short of it, looking as the camera does.
  - **HEAL** gives it the health of a new character, 100.
  - **SET TARGET** steps through its own choice, the player and each other character: the target set is scored above any other, and added to its targets (`AIBrain::Remember`, 0x1A7930), which it otherwise refuses for a member of its own side, for as long as the target lives. Characters can be set on each other.
  - **REMOVE** takes it out of the level.
  - **WEAPON** rows arm it with each weapon the game knows (`WeaponDatabase`, 0x2D12D0), by the game's numbering; the one held is tagged HELD. As the game's own swap does (0x1E88B9): the weapon's model first (`Character::SetWeaponModel`, 0x1C5CD0), then its weapon instance given back (`WeaponInstance::Release`, 0x1C2A30) and made the other weapon in place (`WeaponInstance::Initialize`, 0x1C9FA0), loaded as the weapon is given. A weapon whose model the level has not loaded is refused, and the character keeps its own. How it fires is the AI's choice, which may keep the way it fired before.

What is set for a character is forgotten once another character takes its brain, and a target set once the target dies.

## FILMS

The front end's film player, while the front end runs (not in a mission):

- **STOP** stops the film (`FrontEndState::Film` 0).
- **SKIP** ends it, as a press does (`FilmPlayer::Skip`).
- **RESTART** starts the film started last again.
- **LOOP** turns looping on or off (`LoopFilm`). The update hands it to a film as it starts it (0x20EE8B), so it applies from the next film started.
- Then each film of the table (`black::FrontEnd::Films`, 0x29D9C0), by number and name, the region's and language's parts left out: selecting one starts it. The state's update starts `Film` wherever it differs from the film it started last (`StartedFilm`, 0x20ED20); a film that is already started is stopped for a frame first. Film 2 is a menu background the update picks at random. The film playing is tagged PLAYING, the menus' backgrounds BACKGROUND.

## PAGES

- **NATIVE PAGES** turns the native pages on or off (`FrontEndPageRegistry::SetBypassed`). Off, every movie loads as the game has it, for comparing a native page with its movie. It applies from the next page loaded.
- Then each movie of the containers the front end has loaded (`FrontEnd::Containers`) that it can show as its page. The shared movies, the sounds and the overlays (core, common, feaudio, loading_screen and the like) are left out. Selecting one asks the front end for it (`FrontEnd::Open`), as a page's script does, and the front end runs the transition. The page shown is tagged SHOWN, a page with a native scene NATIVE. The containers are the ones the front end has now: FEMain's pages in the front end, InGameOn's and PseMenu's in the pause menu. The movies are named as the containers name them, in lower case.

Opening a page out of its order skips what the page before it would have set up, as the profile a page expects. It is a debugging aid: a page that needs that state may show it missing.

## The log overlays

F8 and F9 show and hide two overlays of bRunner's log feed (`runner::Context::Logs`, `runner::LogFeed`), which bRunner fills with its own lines, the runtime's and the mods', bJIT's and bKRNL's (`src/ui/debug/LogOverlays.cpp`). Both are scenes on the overlay layer that leave the game the input: neither is modal nor interactive, and they show over the debug overlay, the menus and gameplay alike.

- **F8, the log console**, top right: the feed's last 30 lines, newest at the bottom, each with the seconds since bRunner started, its tag and its text, cut to the panel's width. Opened, it shows what the feed still holds (its last 1024 lines) before what comes next.
- **F9, the log toasts**, bottom right: a note for each line as it comes, with a bar and a tag in its colour. bJIT's and bKRNL's lines come in kinds, many at a time: a line of a kind whose note had a line less than 0.75 seconds ago joins that note, which counts them (`bJIT jit x412`) and shows the last. bRunner's and the mods' lines each make a note of their own. A note fades in, then out over the last of the 4 seconds after its last line; only the last 8 stay. Debug builds start with them shown. So does a bFoundry built differently from bRunner, one debug and the other release, with `runtime: debug build loaded by release bRunner` as the first line.

The lines are coloured by where they come from (`LogStyle`), as `--log` colours them on a terminal:

| Tag | Lines | Colour |
| --- | --- | --- |
| bJIT jit | blocks bJIT translates | cyan |
| Magnum | what bJIT's optimizer does to them | magenta |
| bJIT drop | translations dropped | amber |
| bJIT link | exits linked (not asked for by the overlays) | blue |
| title | the game's debug output | green |
| bKRNL | the kernel's warnings, the game's exceptions | red |
| threads, memory, files, sections | what the game asks the kernel for | light blue, cyan, yellow, magenta |
| bRunner | bRunner's own | white |
| the mod's name | the runtime's and the mods' (`foundry`, ...) | mint; amber for warnings, red for errors |

bJIT's and bKRNL's categories other than the game's debug output and the kernel's warnings cost the libraries their work, so the feed has them only while asked for: either overlay asks for bJIT's translations, Magnum's work and drops, and all of bKRNL's (`WatchedJITLogs`, `WatchedKernelLogs`) while it shows, and releases them when hidden. Only what the build has comes: release builds leave bJIT's log and bKRNL's other categories out unless configured with `-DBJIT_LOGGING=ON` and `-DBKRNL_LOGGING=ON`, and the console then says so.

## SCENE

Enter a mission and choose FLAT TEST SCENE to create a 24 by 24 metre platform 24 metres above the current position. Clear existing tests first. The grid has one metre spacing. The mission stays loaded, including its AI, scripts and surrounding geometry. Choose a position with clearance. The platform returns you to its centre after a fall. CLEAR AND RETURN removes test shapes and restores the starting position.

Open MOUSE and choose SELECT, FIXED BOX, DYNAMIC BOX or MOVE SELECTED. Click the test floor or a box. DISTANCE determines placement in empty space. CUBE WIDTH sets the size. BOX HEADING turns new cubes in 5° steps through the distinct orientations of a square. Moving or resetting a box preserves its starting angle. Selected boxes turn pink. MOVE IN FRONT OF CAMERA sets a new reset pose. RESET EXPERIMENT replays the drop. The scene accepts 24 fixtures including the floor, subject to solver capacity.

On Checkerboard, MOUSE also offers CAR and METAL PROP. Click a surface to place one. Three spare instances of each model are available at a time. CLEAR PLACED PROPS releases those instances for reuse. The [pointer inventory](prop-pools.md) explains why the editor reserves the slots during load.

PICKUP and EQUIPMENT use the mission's pickup manager. Missing first-person resources can be supplied by another mission on the same disc when the required files and model are available. A failed request leaves the current equipment in place.

In a campaign mission, LOAD SPARE and UNLOAD SPARE operate on the other streaming buffer. Its unit must have the opposite parity to the current unit. TELEPORT TO SPAWN requires a resident unit. Visit the current unit again to release the spare. RESTART AT UNIT discards the current run. These operations can bypass mission triggers.

PHYSICS can overlay velocity arrows, joint links and contact normals on the game. Velocity shows displacement over a quarter second at the captured rate. Amber arrows indicate the contact normal. Turn on RECORD SOLVER to follow live motion again after browsing the trace. The guides use the mission camera, test against world depth when available and draw before the viewmodel and HUD.

Mods can call `GetRuntime().GetMissionTools().GetScene()` on the title thread. `Add` expects centre coordinates and half extents in metres. Its optional fourth argument is yaw in radians, positive from +Z towards +X. See the [angled seam experiment](physics-timing.md#angled-seam) for a reproducible fixture. A nonzero return value is the handle for `GetBoxes`, `Move` and `Remove`. Keep the handle only for this experiment. Handles expire when the solver changes. `Start`, `Reset` and `Clear` operate on the same scene as F7.

## Adding a mod tab

Own a `foundry::ui::debug::DebugTab` subclass in the mod. Construct it during startup on the title thread and destroy it before unloading the mod. F7 uses the caption as the launcher and renders the same searchable rows as the built-in tools.

```cpp
#include <foundry/ui/debug/DebugTab.hpp>

class Measurements final : public foundry::ui::debug::DebugTab
{
public:
    Measurements() : DebugTab("METRICS") {}

    Page Describe(Path path) const override
    {
        if (path.empty())
            return { "Choose a group", { { 1, Kind::Subtab, "SAMPLES", "" } } };
        return { "Left or right changes the interval", {
            { 2, Kind::Adjust, "INTERVAL", std::to_string(interval) }
        } };
    }

    bool Change(Path path, Key row, int direction) override
    {
        if (path.size() != 1 || path[0] != 1 || row != 2)
            return false;
        interval = direction < 0 ? 1 : 2;
        return true;
    }

private:
    unsigned interval = 1;
};
```

Use unique, stable keys within each page. Subtabs append their key to the path. Back removes the last key. Confirmation passes zero to `Change`, left passes −1 and right passes +1. An action accepts confirmation, while an info row only displays text. Revalidate the path after a level change. Call `Refresh()` on the title thread when external state changes. The workspace refreshes after each edit automatically. Keep file access and long work out of the callbacks.
