# Front end pages

The runtime replaces the front end's movies with native scenes, one page at a time. A replaced page uses nothing of Apt: no movie data, no ActionScript, no scripting layer. It calls the game's natives directly as named `black::` functions, sets the front end's variables as named fields of its layout, and plays sounds by the game's own sound function. All addresses are in the USA `default.xbe`.

## The registry

`FrontEndPageRegistry` (`GetRuntime().GetPages()`) holds a factory per movie name, case ignored, such as `PressStart` or `loading_screen`.

- **Load.** `aptLoadMovie` receives the level's path (`_level4`) in EAX and the movie's name pushed. Where the movie, its `_wide` suffix dropped, has a factory, the registry loads the game's empty movie in its place and pushes the scene the factory makes. The factory gets the name as loaded, in title memory, `_wide` included, for the game's lookups (`FrontEnd::FindMovie`). A factory that makes none leaves the movie to load as before.
- **Bypassed.** While `SetBypassed(true)`, as the debug overlay's NATIVE PAGES sets it, every movie loads as the game has it, for comparing a native page with its movie.
- **Made.** Before the scene shows, the registry publishes `PageSceneMade` with the movie's name and the scene (`GetRuntime().GetEvents()`), for mods to change what it shows.
- **Prepare.** The empty movie has no `PagePrepare` to move `PageState` from 1 to 2 (`RunningPage`). For a page at level 4, the registry calls the scene's `Prepare(frontEnd)` and sets the state itself.
- **Update.** In the front end's update (`FrontEndUpdate`), after the frame's press is in `FrontEnd::Input` and before the page runs, each shown scene gets `FrontEndUpdate(frontEnd)`.
- **Release.** At `0x124487` (`mov eax, [ebp+0x388C]; cmp eax, 1`), with `Leaving` 1 the page has gone. The registry calls `Release()`. A scene that plays out stays shown, and `Leaving` is held at 2 (`PlayingOut`) until its `IsPlayedOut()`, then set back to 1 so the front end loads the next page, as a movie's last frame did. A movie loaded onto a level that already shows one replaces it at once, as Apt replaces a level's movie: its scene is taken off without playing out. The front end reads Main's `_currentframe` as it calls `Release` (`+0x3950`) and, at `0x1245AB`, takes the page as gone at once where that frame is more than 10 short of `_totalframes`, or once Main reaches its last frame; a scene let go that early returns false from `Release()` (`PlaysOut`). The game asks for the title menu twice as it first shows it; the first, let go in its first frames, is gone at once.
- **Take off.** A level's scene goes when another movie loads into that level. A page also goes once the front end stops (`Ready` 0). An overlay such as the loading screen stays while the game's state changes, until the empty movie is loaded into its level.
- **Sounds.** The empty movie supplies no sound exports. `FrontEnd::RegisterMenuSounds` gives the game's `LoadSound` callback (`0x113DE0`) the active bank's scroll number and, on the title screen, the map number. It uses the game's own names from `FrontEnd::SoundNames` (`0x2AC284`).

## Page and menu events

Use [the movie checklist](page-coverage.md) to find each page's name. Subscribe through `GetRuntime().GetEvents()` and retain the returned subscription until the mod stops. The title thread dispatches these events synchronously. Copy values that must survive a callback. Use the page's navigation API to request a transition. Removing a live scene from a callback invalidates the current dispatch.

| Event | Timing and use |
| --- | --- |
| [PageSceneMade](../include/foundry/ui/FrontEndPageRegistry.hpp) | Before the scene joins its level. Edit its initial nodes. |
| [PageSceneOpened](../include/foundry/ui/PageEvents.hpp) | After page preparation or overlay installation. The scene now has the values supplied by the game. |
| [StartPromptChanged](../include/foundry/ui/screens/MenuEvents.hpp) | Once when player selection opens and again when Confirm starts the profile check. |
| [MenuFocusChanged](../include/foundry/ui/screens/MenuEvents.hpp) | A player gesture moved to a different row. Read the previous and new display indices. |
| [MenuCommand](../include/foundry/ui/screens/MenuEvents.hpp) | Before the standard menu handles a direction, Confirm, Back or a footer click. Set Consumed to handle it yourself. Row is empty on reports. |
| [MenuActionFinished](../include/foundry/ui/screens/MenuEvents.hpp) | After the default Confirm or Back handler. Inspect Accepted and the destination before BLACK follows it. Custom handlers and consumed inputs skip this event. |
| [PageSceneLeaving](../include/foundry/ui/PageEvents.hpp) | When the registry detaches a scene, including replacements and shutdown. Its closing animation can still be visible. |

Each nested page gets its own lifecycle within the parent movie slot. Identify a visit by its scene during dispatch. Movie names preserve case. `black::FrontEnd::SamePage` compares them as the game does. Custom scenes outside MenuPageScene use the page lifecycle and can publish their own actions.

## Mission loading and controller notices

[BriefingScene](../include/foundry/ui/screens/BriefingScene.hpp) replaces the three mission overlays on level 6. The game sets the level, target and hint as it starts loading. BriefingBuilding provides the localized text before layout. The Easy variant has no secondary target. The hint uses the same anchor as the progress line in LoadingScene.

[ControllerNoticeScene](../include/foundry/ui/screens/ControllerNoticeScene.hpp) uses [ReplaceOnShow](../include/foundry/ui/FrontEndPageRegistry.hpp) because the game loads the movie before it has a message. This registration accepts hidden overlays. The level's first visibility change to 1 creates the scene, and 0 takes it off. Each visible interval has its own PageSceneMade, PageSceneOpened and PageSceneLeaving notifications. ControllerNoticeBuilding supplies the message after the game formats the controller number. The game manages disconnection and input.

## Film controls and legal text

[LegalScene](../include/foundry/ui/screens/LegalScene.hpp) displays the localized legal notice for the original 90 frame intervals. LegalNoticeFinished exposes its next page. [FilmScene](../include/foundry/ui/screens/FilmScene.hpp) takes the five control movies. The game owns playback. FilmPagePreparing exposes the requested film index, empty for the mission film already selected by the game.

The player sends FmvHasFinished to its current level. [PageSignal](../include/foundry/ui/PageEvents.hpp) forwards parameterless game notifications to the receiving native scene, excluding the ordinary movie lifecycle. A film page coalesces repeated end signals and emits FilmPageAction at the next available front end update. Its Finished flag distinguishes completion from a skip. Set Consumed to intercept an action. A handler that consumes completion must arrange its own route. Confirm requests a player skip even on the first visit to a mission. The page still waits for the player to finish before sending the completion command.

## Difficulty setting

[ChooseDifficultyScene](../include/foundry/ui/screens/ChooseDifficultyScene.hpp) handles the independent Normal and Hard setting. The campaign still uses DifficultyScene. DifficultySettingBuilding supplies both captions, the warning and Hard availability. DifficultySettingChanged identifies a live preview, the warning, acceptance or restoration of the entry value. MenuFocusChanged identifies the Yes and No buttons while the warning is open.

## Mission information, results and rewards

[MissionReportScene](../include/foundry/ui/screens/MissionReportScene.hpp) uses SetupResults for the selected mission and SetupResults with the current run for the two results movies. BLACK supplies the localized text, numbers and outcome. It also tells the page how to mark objectives through SetObjectiveAppearance. The registry forwards two-integer game calls to native scenes as [PageIntegerCall](../include/foundry/ui/PageEvents.hpp). Its arguments are copied, and the game retains the original call.

Use `MissionReportBuilding` to edit a heading or add and reorder `ReportLine` entries. The two unlock pages receive the same event after FESetupRewardScreen advances the reward list. The page fits the measured report and its prompts together, so extra rows can reduce the maximum effective UI scale.

On results pages, `At` is the frame when a caption appears. Its score starts zooming in at `At - ValueLead`. A negative lead delays the score. On the full report, `FlashLead` controls how far the five strokes lead the caption. Easy flashes each caption as it appears. Both sequences draw the divider as the outcome lands and pulse the outcome until the page closes. [ReportSweep](../include/foundry/ui/screens/ReportSweep.hpp) traces the measured sheet, crossing it for each group on the full report and making one short pass on Easy. All tracks follow menu speed. Turning animations off shows the settled results immediately.

MissionReportLeaving exposes the pending reward and the action chosen at confirmation. Assign an OpenPage or MenuCallback to Action to change that route. The information page also publishes it on Back. An empty action rejects the transition. Without a handler, BLACK starts the mission, shows the next reward or saves the profile.

## Operator Profile

[OperatorProfileScene](../include/foundry/ui/screens/OperatorProfileScene.hpp) uses the game's formatted career statistics. Confirm and Back both return to the title. A mod can subscribe to `OperatorProfileBuilding` to edit the player heading and the ordered snapshot before the report lays out its rows. The stock IDs are `rank`, `completion`, `time`, `headshots`, `weapon`, `enemies` and `shots`. Use a mod-prefixed ID for additions.

```cpp
using namespace foundry::ui::screens;
auto subscription = foundry::GetRuntime().GetEvents().Subscribe<OperatorProfileBuilding>([](OperatorProfileBuilding& profile)
{
    profile.Stats.push_back({ "example/visits", MenuLabel::Caption("example/visits"), MenuLabel::Literal("42") });
});
```

A statistic's `Suffix` blueprint builds a symbol after its value, as a rank's marks, in `SuffixWidth` units the value gives up. The symbol shares the row's highlight, reveal and clip; an overflowing value scrolls beside it ([MenuPageScene::AddRowSuffix](../include/foundry/ui/screens/MenuPageScene.hpp)).

The report uses the standard menu row pitch. Additional statistics inherit the same spacing and scroll with the original rows. The shared heading and section gaps leave room for wrapped text without changing the font size.

## Mission Select

[MissionSelectScene](../include/foundry/ui/screens/MissionSelectScene.hpp) uses [MissionMap](../include/foundry/ui/screens/MissionMap.hpp) inside the moving rails. The scene borrows the map and Common textures from the front end for this visit. The game owns the current level, mission progress, translated name and rating. Confirm follows the selected mission's action. Back returns to the title.

The map advances on the same fractional frame step as the rails. Veblensk and Treneska switch photographs under black in either direction. The position square stays visible during travel. Two ticks lead the outline up and across, then converge at the opposite corner before the grid pulses. Turning animations off shows the selected photograph and completed locator immediately.

- `MissionSelectBuilding` supplies the unlocked campaign choices in navigation order. Remove, reorder or change their actions before the map opens. `Level` is a zero-based campaign index. Values outside the eight known locations are excluded before calling BLACK.
- `MissionPreview` runs after the game's `LevelSelect` updates progress. `Previous` is empty on entry. Edit `Caption` to change the name and rating for this selection.
- Left and Right, Up and Down and the wheel advance one available mission at a time and stop at either end. A click inside the map confirms the current mission. Use `MenuCommand` to intercept these commands and `MenuActionFinished` to observe navigation out of the page.

## Difficulty

[DifficultyScene](../include/foundry/ui/screens/DifficultyScene.hpp) reads the availability count, focus and completion bits independently. On a new game Easy is always available. The game selects the destination on Back and launches the mission on Confirm.

- `DifficultyMenuBuilding` offers the choices and starting button ID. The campaign IDs are `easy`, `normal`, `hard` and `black-ops`. Reordering preserves each row's game index and action. To add a custom button, supply a mod-prefixed ID and a `MenuAction`, and leave its difficulty index empty. A mod's own difficulty sets `Marked` to draw the completion mark the game's rows draw, filled by `Completed`.
- `DifficultyPreview` carries the focused choice and a mutable copy of its description. It runs on entry and focus changes, including pointer selection. Changes to this copy do not affect the save.
- To interpose a loadout screen, replace the button's action during construction and keep its original action to trigger on acceptance. The game consumes the queued choice after the page update. The shared command and result events cover confirmation and cancellation.

## Sounds

Use `PageScene::Play` in a page or `black::FrontEnd::PlayCue` on the title thread. Both resolve the cue against the current sound player on each request. They skip missing players, unloaded banks and cues unavailable in Pause. The game's lower-level `FrontEnd::PlaySound` (`0x11A610`) expects the number in the loaded bank. The same number can mean different things in the two menus.

The bank loader stores the channel mode at `SoundPlayer + 0x254` (`0x141D50`). With FEAudio.awd the game looks up a left and right pair (`0x1489D0`). With PAudio.awd it looks up one voice (`0x148BF0`). The PAudio movie in InGameOn.bin exports these six pause cues.

| Cue | Movie export | Title | Pause |
|---|---|---|---|
| Start | | 1 · f_start | — |
| ScBack | | 2 · f_sc_back | — |
| Confirm | | 3 · f_confirm | — |
| Back | SNDBack | 4 · f_back | 6 · p_back |
| Collapse | SNDClose | 5 · f_colapse | 5 · p_collapse |
| Expand | SNDOpen | 6 · f_expand | 2 · p_confirm |
| Cancel | SNDError | 7 · f_cancel | 3 · p_cancel |
| Proceed | SNDSelect | 8 · f_proceed | 1 · p_proceed |
| Map | SNDMapChange | 9 · f_map | — |
| Scroll | SNDChange, also SNDValueChange on the title screen | 10 · f_scroll | 4 · p_scroll |

Option edits normally receive feedback from the menu. Set `OptionRow::PlaysChangeSound` when the callback already plays the click, as BLACK's input and volume setters do. This applies to successful changes in the regular menus and the F7 settings window. It leaves navigation cues and error feedback to the UI.

## Timing

A page's movie runs at 33 ms a frame. `PageScene::MovieMilliseconds` scales elapsed time by the interface's menu speed. The title screen's opening is boosted as `MenuTiming` boosts it, `elapsed × speed + 5 × min(elapsed, 50)`, but only through its hold, once the rulers have parted (frames 24 to 124): their motion plays at the menu speed. With animations off, a menu plays its opening cue on the first active update. A page discarded before that update stays silent. This avoids an extra open and close when BLACK prepares the title menu twice.

## PRESS START

`PressStartScene`, in place of `PressStart` (FEMain.bin), built in layers. It has the behaviour (layer 1), the still screen (layer 2): the logo, PRESS START and the legal text, over the front end's film, PRESS START's pulse (layer 3), the selector behind it (layer 4), and the rulers, which part to reveal the screen (layer 5). The opening's timing and its sounds come next.

The screen keeps the movie's 640×480 stage centred at full picture height. UI SCALE changes the contents inside the opening. The rails, curtains and reveal masks follow the stage throughout the animation.

- **Logo**: two 256x128 halves of the movie's first texture page (`FrontEnd::FindMovie` with the name the factory gets), centred at (186.45, 135.7) and (442.45, 135.7): the left half from the page's lower half, the right from its upper. Apt draws a movie's bitmaps with the texture clamped at its edges (ADDRESSU and ADDRESSV CLAMP, `0xD5050`, set at `0xC676D`), and the runtime's 2D passes do the same (`GameCanvas`): wrapped, filtering would take the opposite edge of each half into it.
- **Layout**: the movie places its pieces by hand, a few units off the stage's centre (the logo 5.5 left, the selector 3 right). The scene centres a frame 505.375 units wide between the resting rails. The logo and legal text keep their vertical alignment and stop growing when they fill the opening at 100%. The prompt and selector box scale together, with the lines extending to both rails.
- **Text fields**: each field's bounds run 2 left and above its origin. Apt sets the text `FieldInset` (2, 6) in from their top left (`0x118764`), and the game lays it across the bounds less 2 at either side, centred, in the menu font (`GetMenuFont`).
  - PRESS START: `$FE_PRESSSTARTTOBEGIN`, size 15, `ff6f917c`, one line; bounds 379 wide, centred, their top at 338.7. Hidden until Main's frame 124. Its sprite (ch19) pulses over 30 frames, looped: each frame's colour transform multiplies by 1 − t and adds t × 254, toward white by frame 9 and back by 24, then holds. The scene keys the same multiply and add on the text's colour transform, by frame, drawn between frames; Apt adds to the colours it draws at half intensity, so the add is halved too.
  - Legal: `$FE_LEGALSCREENTEXT`, size 14, white, wrapping; bounds 514.95 by 40.8, centred, their top at 410.25.
  - **Version credit** sits 2 units below the legal text in the same `Stack`, in white at size 11. It shows `RUNNER {runner version} / FOUNDRY {mod version}` using `runner::Context::RunnerVersion` and the runtime's mod version. The small font lacks a middle dot, so a slash separates them.
- **Strings**: a `$` name is asked of the game's string lookup again each frame (`GameStringText`), as the movie did, so the text follows the language and the device in use: the runtime's rewording (`PromptWording`) makes START the controller's button or ENTER. The lookup keeps a string at one address while it does not change, so the text is set again only when that address does.
- **Selector**: Main's ButtonSelector (ch13) at (3.75, 110.15), its box open from (-176, -13) in it, 350 by 26, its lines 78 long, which stop short of the rails (the menus' rails fix, `MenuRails`, scales them to meet). The scene's `ButtonSelector` spans the frame rail to rail, its box 350 wide centred, its top at 337.85, so its lines end on the rails by layout. It is drawn over the rulers, its lines over their strips, where Main has it under them; PRESS START is drawn over it, in a second layer of what the rulers reveal, cut as the first. The frame's children are stacked by `Transform::Layer`: what is revealed, the rulers, the selector, PRESS START. Main's frame 124 plays it from its next frame to its 9th, where it stops open, on the movie's clock, drawn between frames; with animations off it is open at once. Main's frame 125, as the page is let go, sends it to its 11th, which shows nothing.
- **Rulers**: Main's ruler_ line 2 (d1) and Rolling number& bar (d146), from common, which differ: the second's bar is wider, it has one side strip at 60% to the first's two, two small squares near its top, and its ticks scroll down half as fast as the first's scroll up. Each is drawn as its movie has it (`RulerBlueprint`, `RulerType::Line` and `RulerType::RollingBar`), its ticks scrolling smoothly. The scene stands each at the frame's edge on its side, its rail's (`GetRail()`) edge that faces the page on it and its rail's middle at the stage's. Main moves them across, by frame: in from the right over frames 0 to 11, closed until 17, parted to the sides by 24; let go, together again by 128 and off to the right by 131. The scene moves them by the same keys, from where frame 24 rests them, drawn between frames and held where Main holds them. Their curtains, a dark teal (mesh colours are ABGR: `80101009` is red 9, green 16, blue 16), cover the screen while they are together.
- **Reveal**: Main's mask (d163, the 250 by 30 box, clipping depths 164 to 173: the legal text, PRESS START and the logo) widens with the rulers, between their rails (at frame 11, -6.3 to 8.7 against rails at -6.7 and 9.65), which leaves the rulers' thin strips under what it reveals while they are together. The scene draws the rulers over it instead, so they stay whole, and cuts those to between the rails' edges that face the page (`Transform::Clip`), so they show as the rulers part, at any size.
- **Lines**: the game's text drawing (`0xD7760`) advances a line by the text's size, with no leading. A line feed advances, a carriage return is skipped, and wrapping breaks between words at the field's width. Lines whose top falls below the field's height are not drawn. `Text::WrapWidth` and `Text::MaxHeight` do the same.

- **Prepare** (the movie's `PagePrepare`): the second film (`FrontEndState::Film` 2), looped (`LoopFilm` 1), and the attract mode (`FrontEnd::AllowAttractMode` 1). SNDOpen sounds 9 frames in.
- **Opening**: Main's frames up to 124, the hold after the rulers part (24 on) boosted.
- **Opened** (Main's frame 124): `ListenForPlayer("0")` (`0x11A7F0`). It sets `WaitingForStart`, and the game takes the next start press of any controller as the player's.
- **Start**: with Confirm in `FrontEnd::Input`, SNDSelect and `StartBootCheckProfile` (`0x113550`), the button's action on Xbox. Before the opening ends, the movie's Confirm plays SNDError, which its movie does not have, so nothing happens.
- **Release**: SNDClose, then Main's frames 125 to 131.

A native takes the front end's three parameters (`FrontEnd::Parameters`). The scene writes `"0"` into each, as the movie set them, while no script call is pending.

## Menu pages

`MenuPageScene` (`include/foundry/ui/screens/MenuPageScene.hpp`) is what the front end's menu pages built on Main and TextAnim share, the title menus' parts below made general: the rulers, in and out with Main's frames, and the page right of the ruler_ line 2, which it carries. A page gives it a `MenuPageDesign`: the logo (192 by 24: common's at 0.75, Core's, half its size, at 1.5), a title in the game's first font (`GetBigFont`, the movies' "ITC Machine Std", 30), right under the logo, the logo's letters lining up with it, and a text in the menus' font (15), each in its field (the title's confirmwarning's by default, `TitleField`), a node holding the text FieldInset in, wrapped across the field, the title's reaching down to what follows it and the text's to the rows, however many lines it fills, its rows and the one focused first, its prompts (`MenuPrompt`: a `ButtonPromptBlueprint` and its label), which TextAnim brings them in (`MenuTextAnim`): none, the title menus' or the options', whether its markers trace the title with the rows (`MarkersTraceTitle`, the rows alone by default), the ruler on the left, and whose Main moves the rulers (`MenuRulers`): FEMain's title menus', InGameOn's, which brings them in to 177.1 rather than 157.3 and rests the ruler_ line 2 at 237.2 rather than 217.3, the page with it, or the options', nearly InGameOn's (177.3 and 237.3). Overlapping parts share a container that overlays its children, never an absolute node: the title's field holds the title and its flash, the rows' scroll the selector and the rows over it, and the menu's frame the menu and the markers over it. A page's rows stand `RowPitch` apart, 23 by default, a little closer than the movies' 25 (30 on the confirmation's), the selector's box and each row's flash kept within the row where they stand closer than it is high. Up and Down move the focus, wrapping; Confirm (`Confirm(frontEnd, row)`) and Back (`GoBack(frontEnd)`) are the page's, each saying whether it acted, which its sound says (SNDSelect or the back sound, SNDError where it did not). The title menu, options pages and confirmations all use this base class.

## Pause menu

[PauseMenuScene](../include/foundry/ui/screens/PauseMenuScene.hpp) replaces InGameOn's `PauseMenu` on the mission front end. It uses the same MenuPageScene rails, transitions, input and scrolling as Options. The mission supplies the BLACK logo through Core. The current objective sits in a fitted block above the list, so wrapped text moves the rows together with their selector.

The game owns the pause state and loads PseMenu. While `FELoadingPauseMenus` is set the page shows the loading notice and withholds its controls. Each visit calls `SetCurrentObjectives` and copies `&FE_CURRENTOBJECTIVE` from the live group. Continue receives initial focus. Back resumes independently of the selected row.

Mods can subscribe to `ui::screens::PauseMenuBuilding` on the title thread. Edit `Buttons` and the zero-based `Focus` during the callback. The button IDs in order are `continue`, `objectives`, `restart-mission`, `options` and `quit`. Use a mod-prefixed ID with a MenuLabel and an OpenPage or MenuCallback action. Each visit builds a fresh list.

[ObjectiveStatusScene](../include/foundry/ui/screens/ObjectiveStatusScene.hpp) replaces PseMenu's `PauseMenuObjectives`. The target, totals and category counts come from the mission. Moving focus sends the movie's category number to `ChangeObjectiveHint`, including for rows dimmed at the current difficulty. Confirm and Back both return to Pause. Options opens `PauseMenuOptionXbox` through the same front-end page lifecycle.

Restart Mission and Quit call `SetupConfirmWarning` with `RestartConfirm` or `QuitConfirm`. ConfirmScene uses the resulting localized title and checkpoint warning with No focused. Only Yes schedules the corresponding `RestartLevel` or `QuitLevel`. Like `ClosePauseMenu`, these natives unload the page. NativeOption::Queue hands them to BLACK's dispatcher after the page update returns.

## Mission announcements

[MissionBanner](../include/foundry/ui/screens/MissionBanner.hpp) draws the shared impact caption. In the demo's MissionCompleteScene, the success text rebounds twice and the logo follows one frame later at half strength. Both stay on screen until the game changes pages. MissionFailedScene fades the backdrop and brings in the rails before the failure caption disappears. Both scenes publish `MissionBannerShown` once at impact, including when animations are disabled. A mod can clear `Shake` on failure to suppress the impact request.

[MissionFailedBuilding](../include/foundry/ui/screens/MissionFailedScene.hpp) provides the buttons, preferred focus ID and checkpoint availability. Without a checkpoint the page skips Continue in both directions and initially selects Restart Mission. The mission group supplies `ContinueMission`, `RestartMission` and `QuitFromMissionFailed`. The pause group uses different actions for the same warning text. The game remains responsible for changing missions and restoring checkpoints.

## Storage and profile prompts

[StorageScene](../include/foundry/ui/screens/StorageScene.hpp) serves MemCardMessage, MemCardSlots and CreateBlackProfile. The game provides localized messages, slot names, prompt types and an initial choice. A passive disk notice has no buttons. The three profile slots are independent of the message choice count. The name review is separate from the VirtualKeyboard page.

`StorageMenuBuilding` exposes the page, text, buttons, initial focus ID and Back action. Keep the original button and callback together when reordering. IDs are `option-1` through `option-3`, `slot-1` through `slot-3` or `save`. The callback queues `MemcardSelectOption` and stores its original zero-based choice. `StorageSelectionQueued` reports that index, including a slot cancellation (3) or profile creation cancellation (1). It says nothing about the outcome of the disk operation. The game owns validation, saving and transitions.

### Virtual keyboard

[ProfileKeyboard](../include/foundry/ui/screens/ProfileKeyboard.hpp) owns the 43-key directional grid, its three layers and the 19-character edit buffer. [VirtualKeyboardScene](../include/foundry/ui/screens/VirtualKeyboardScene.hpp) draws the keys and device prompts inside the rails. Cursor placement uses the rendered prefix width. The game supplies `Str_KeyboardIn` and still validates the submitted UTF-8 name through `FE_KeyBoardDone`. Back deletes the preceding character while the field contains text. With an empty field it cancels through `MemcardSelectOption`.

`KeyboardBuilding` can set the initial name and focused key. `MenuCommand` and `MenuFocusChanged` use the reading-order key index. `KeyboardEdited` exposes the new name, caret prefix and active mode after each edit. `KeyboardSubmitting` can cancel Done before dispatch. The name is a borrowed view during that event. `MenuActionFinished` reports dispatch success, and the original profile group determines whether to prompt, save or return to editing.

## Options

[OptionsMenuScene](../include/foundry/ui/screens/OptionsMenuScene.hpp) builds the title and pause roots from the runtime's [OptionCatalog](../include/foundry/ui/options/OptionCatalog.hpp). Each entry has a stable ID. A shared page keeps its first title and lowest requested order. Rows at equal priority stay in insertion order. A branch appears when its destination has rows or is marked persistent. Registering the same parent and child again keeps a single link. The same catalog backs F7 and the local debug commands. The commands return the catalog's indices even if some rows are hidden during a mission.

The title front end still loads the ControllerSetup, SoundSetupXbox, PictureSetupXbox and ProfileOptions groups. This lets BLACK keep its profile, sound and input bindings. Their visible pages and the pause settings use [OptionPageScene](../include/foundry/ui/screens/OptionPageScene.hpp), derived from MenuPageScene. Setup callbacks resolve against the active group's native table. The profile commands enter the game's own storage and confirmation flows. Back at the title root invokes StartAutosaveSettings. Back at the pause root returns to PauseMenu.

A nested page calls PageScene::Follow to play out the outgoing scene before presenting its successor in the same movie slot. OptionNavigator closes the parent when entering a child and reopens it on return. Back restores the previous selection. Opened, Closed and Command let a page prepare values, save on exit and handle binding capture before ordinary navigation. The selector and opening flashes follow the visible rows. A long label or value scrolls inside its field when focused.

Use Left and Right for adjustments and Confirm for a link, action or forward step. Apply and Defaults use the current bindings, initially F and R on a keyboard. If a mod supplies a detail page with OptionRow::SetDetails, the selected row offers Settings on the Apply binding. The Xbox layout editor uses the second command for Undo Changes. It uses the game's own checks for duplicate and missing assignments. A preset takes effect immediately. Apply writes a valid edited layout to the custom slot. Back discards unapplied button changes.

On the native title, confirmation and options pages, moving the mouse focuses an available row. Click a caption to confirm, or click the left or right half of an adjustable value to step it down or up. The wheel moves the selection. Right-click goes back. Visible footer commands, including Apply and Defaults, accept clicks. A binding capture takes priority over menu navigation.

MOD SETTINGS stays visible in both Options menus. It is gray and skipped by directional navigation, the wheel and pointer hits when no tab has content for that menu. A title-only contribution does not enable the entry during a mission.

### Adding input actions

Keep one [ModAction](../include/foundry/input/controls/ModAction.hpp) per action for the lifetime of the mod. Pass the runtime settings, the manifest ID, a stable action name and the defaults. The label is a qualified translation key. A key of zero and a physical [button](../include/foundry/input/controls/GamepadLayout.hpp) of -1 mean unbound.

```cpp
foundry::input::ModAction peek(foundry::GetRuntime().GetFeatures().GetSettings(), context.ID, "peek",
                               { "example/peek", foundry::input::DesktopKeys::Code("Q"), 10 });
```

Both INPUT binding pages list registered actions after the built-in controls. Confirm captures a replacement, Escape cancels, and Delete clears a binding. Each device has its own Restore Defaults. Assignments are saved by mod ID and action name.

Call `SetActive` when the gameplay context changes and read `IsHeld` on the title thread. Active actions consume the physical input before BLACK’s mappings, in registration order. If an action becomes inactive while held, BLACK gets that control back on release. Menus and captured input take precedence. Destroying the action removes it from polling and future page opens.

### Fades between scenes

BLACK has one screen fade, which loading, the menus and missions all start: a second in from black, half a second out to it. Its closing fade after a completed mission is another, three seconds long, and takes the sound with it. Both run at the interface's menu speed, so at 2X a level shows a quarter of a second sooner and the report opens after a second and a half. With animations off they run at the highest speed, five times the game's, since a fade also hides the change of scene. [SceneFade](../include/foundry/interface/SceneFade.hpp) scales the steps the game takes and leaves the fades' starts and ends to it.

## Mods browser

[ModsScene](../include/foundry/ui/screens/ModsScene.hpp) opens from Options in the title and pause menus. Its [view](../include/foundry/ui/mods/ModBrowserView.hpp) reuses four cards in a two-column grid. The selected card shows a short description below the grid. Open it for the full description, author, source, version and dependency information. The selection follows the same package across a refresh.

**Installed** works offline. It includes bFoundry and any mods that are switched off. **Browse** lists public releases on mod.io. **Updates** shows newer versions from the profiles configured for installed mods. Opening either online tab starts a background request. Each tab remembers its position.

| Action | Keyboard | Xbox | PlayStation |
| --- | --- | --- | --- |
| Move between cards | Arrows | D-pad | D-pad |
| Change tab or profile section | Q / E | LB / RB | L1 / R1 |
| Open details or confirm | Enter | A | Cross |
| Go back or cancel | Esc | B | Circle |
| Toggle, download or update | T | Y | Triangle |
| Import a local package or refresh online listings | I | X | Square |
| Review a pending restart | R | Start | Options |

Open a card in **Browse** or **Updates** to see **Overview**. The profile opens from the focused card at the configured menu speed. Its icon, title and credits stay in place when switching sections. Back, the available action and scrolling share one footer. With animations off it opens immediately. The overview shows the publisher, current release, date, size, reported platforms and plain-text description. A missing description falls back to the card summary. The package manifest still determines whether the library can run on this host.

Use Left and Right, the bumpers or the section headings to switch between **Overview** and **Files**. The browser fetches file history only on opening Files. It lists scanned revisions returned for this platform, newest first. Each entry shows its version, publication date, size, filename and approved platforms when available. The download action always names the current release. Earlier revisions are for reference. Back returns to the same card and scroll position.

Hover to select a card and click to open it. Scroll long descriptions and package reviews with Up and Down or the mouse wheel. In a confirmation, use Left and Right or click the desired action. Cancel is selected first.

Import accepts local `.bmod` and `.bpack` archives. Downloads always ask twice. First review the author, version and file size before downloading native code. Then review the proposed installation and any changes to other mods. Back cancels without installing. An updated bFoundry takes effect on restart.

### Connecting mod.io

Place `modio.json` in `mods/data/bfoundry/` for a local override. To ship a public configuration in the runtime's assets, pass `-DFOUNDRY_MODIO_CONFIG=/absolute/path/to/modio.json` when configuring each build. Both files use the same format. Replace the example numbers and key with those from your [mod.io game](https://docs.mod.io/restapiref/).

```json
{
  "game_id": 42,
  "api_key": "<32-character public read key>",
  "sources": {
    "7c37cc81-34cb-4d7f-a735-c9ff2c4ae7fd": 51
  }
}
```

Use only the game's read-only API key. Anyone can extract it from a distribution. Keep account tokens and publishing credentials out of these files. Without a configuration, the online tabs display a setup message and local imports remain available.

Each optional `sources` entry maps a lowercase manifest UUID to the numeric **mod profile ID**. Use the stable profile ID across file revisions. The example reserves bFoundry for profile 51. A different profile cannot claim that UUID even on a fresh install. Unmapped profiles can supply new community mods. Updates to existing mods and the runtime require a mapping.

Upload a single mod as a ZIP with `mod.json` at its root and the libraries under the paths named by the manifest. Use the exact manifest version for the published file. The catalog accepts public, free releases with a completed clean scan. It checks the file revision again before downloading and checks the archive's identity and host library before offering installation.

### Adding settings

For settings owned by a mod, create a [ModSettingsPage](../include/foundry/ui/options/ModSettingsPage.hpp) in Start and destroy it in Stop. Keep it alive for the lifetime of the settings. The following example adds a persistent switch and a nested page to MOD SETTINGS. A mod reads the current values with Value or supplies a change listener.

```cpp
using namespace foundry::ui::options;
std::unique_ptr<ModSettingsPage> settings;

void StartSettings(const foundry::ModContext& context)
{
    std::vector<ModSetting> rows = {
        ModSetting::Toggle("enabled", "SHOW TIMER", true),
        ModSetting::Tab("appearance", "APPEARANCE"),
        ModSetting::Range("opacity", "OPACITY", 90, 0, 100, 5, "%"),
    };
    settings = std::make_unique<ModSettingsPage>(context, "TIMER", std::move(rows));
}

void StopSettings()
{
    settings.reset();
}
```

For persistent controls on an existing page, use [SharedPages](../include/foundry/ui/options/SharedPages.hpp) and the ModSettingsPage constructor without a tab title. Page finds or creates the same entry for every contributor. The existing Display branch lists Graphics as soon as it has rows.

```cpp
using namespace foundry::ui::options;
std::unique_ptr<ModSettingsPage> settings;

void StartSettings(const foundry::ModContext& context)
{
    std::vector<ModSetting> rows = {
        ModSetting::Toggle("enabled", "SHOW TIMER", true),
        ModSetting::Range("opacity", "OPACITY", 90, 0, 100, 5, "%"),
    };
    settings = std::make_unique<ModSettingsPage>(context, std::move(rows));
    constexpr auto graphics = pages::Graphics;
    auto page = foundry::GetRuntime().GetOptions().Page(graphics.ID, std::string(graphics.Title), graphics.Order);
    page->Add(settings->MakeRow(0), 30);
    page->Add(settings->MakeLink("TIMER OPTIONS", 1, 2), 31);
}
```

MakeLink groups the specified range and turns tab markers within it into child pages. For an adjustable row with a second settings action, pass the child page to SetDetails on the row. A Progress callback on an action can return a fraction for a bar in the value column or a negative number to show ordinary text.

Closing a shared page saves each contributor's changes and preserves the page's own close handler. Destroy the settings object during Stop to unregister its rows and links. Use Restore(first, end) to reset just one group of settings. Keep the settings object alive while its pages are in use.

### Events and lifetime

Keep each EventBus subscription alive until Stop. Event references are borrowed for the synchronous dispatch. The [catalog events](../include/foundry/ui/options/OptionEvents.hpp) and [menu events](../include/foundry/ui/screens/OptionsMenu.hpp) have different lifetimes.

| Event | When it fires | What handlers receive |
| --- | --- | --- |
| OptionCatalogBuilding | Once after startup mods have started | The live catalog, before the final branch resolution |
| OptionsMenuBuilding | Whenever either root is built | The menu, visible buttons and initial focus. A button with an empty action opens the catalog page matching its ID. |
| OptionPageNotice | Before a native page appears and on explicit acknowledgement | Set a message to show I UNDERSTAND. Back leaves the notice unacknowledged. |
| OptionPageBuilding | After Opened on each visit | The page, mutable row indices and focus. Reordering or removing indices affects this visit only. |
| PageSceneMade | Before each scene enters its movie slot | The owning movie and the new scene, including nested pages |
| OptionActivated | After a navigator accepts an edit or action | The page, catalog row or footer command, and requested direction. Navigating between pages and rejected edits do not emit this event. |

A reloadable mod may start after OptionCatalogBuilding has fired. Register its ModSettingsPage directly in Start. For manual tabs use ModTab and RemoveModTabs with the same mod ID. A subscription only owns its handler. Before unloading, remove all callbacks installed on other pages too. Only change the catalog while affected pages are out of use. Use the view events for per-visit edits.

## Confirmation

`ConfirmScene`, in place of `confirmwarning` (InGameOn.bin) where the runtime asked the confirmation (`Confirmations`): a page asks one with its title, its text, the page to go back to and what YES does, then opens `ConfirmWarning`. The movie has Main alone, no TextAnim: Core's Ruler_Line1 on the left (`RulerType::PlainBar`) and ruler_ line 2 on the right, the rulers as InGameOn's Main moves them, Core's logo at 1.5 (the title menu's size), `&FE_CONFIRMTITLE` under it in "ITC Machine Std" at 30, `&FE_CONFIRMMESSAGE` in "Eurostile LT Std" at 15, both white, then YES and NO 30 apart (23 here, the default), and SELECT and CONFIRM. The scene shows the same, laid out as the title menu, the title from the column and the message where the rows' labels start, each in its field (238 and 299 across), the rows under the message's field, as the movie has them, the selector's box 250 across, as the movie's is, NO focused, with a BACK prompt besides. YES does what was asked; NO and Back open the page that asked. Mods receive `ConfirmationBuilding` before each native question is laid out and may edit the request, including its return page and Yes callback. `MenuActionFinished` reports whether the page accepted the response. When a game movie sets up a warning through its own variables (`FEConfirmYesGameCode`, `FEConfirmNoPage`), the original confirmation movie still handles it.

## Title menu

`TitleMenuScene`, a `MenuPageScene`, in place of `blacktitlemenu` (FEMain.bin), shown to a profile that has played, and `blacktitlemenu2`, shown to a new one. One scene serves both, with the set of buttons the movie's `PagePrepare` makes. It is built in layers; it has the behaviour (layer 1), the still screen (layer 2), the rulers, in and out, carrying the rest (layer 3), the selector and the focused row's highlight (layer 4), and the opening and closing (layer 5).

- **Buttons** (`include/foundry/ui/screens/TitleMenu.hpp`), top to bottom, each with an ID, a label and an action:
  - `blacktitlemenu`: `continue-mission` (`$FE_CONTINUEMISSION`, page `MissionModeSelect`), `options` (`$FE_OPTIONS`, `OptionsMenuXbox`), `operator-profile` (`$FE_OPERATORPROFILE`, `OperatorProfile`).
  - `blacktitlemenu2`: `start-mission` (`$FE_STARTMISSION`, page `Difficulty`), `options`.
  - Then `quit` (`$FE_QUIT`), on both, which asks the confirmation with `$FE_QUIT` and the game's "are you sure you want to quit?" (`MenuLabel::GameString(0x50756353)`: the string tables keep strings by ID only, and no code or movie names this one; `FE_QUITWARNING`, which `SetupConfirmWarning('QuitConfirm')` sets, is the mission's, "all checkpoint progress will be lost"); its YES asks bRunner to end the run (`Presentation::RequestExit`), its NO goes back to the title menu.
  - A label is a game string, a runtime or mod text, or literal text. An action opens a page, or is a callback, which calls the game through named `black::` functions and says whether it acted.
- **Mods**: as it is made, each time the front end loads it, the scene publishes `TitleMenuBuilding` with its buttons and the set, and keeps what the handlers leave: they add, take away and reorder buttons, and set the one focused first.
- **Prepare**: the second film, looped, and the attract mode, as PRESS START. SNDOpen sounds 9 frames in.
- **Input**, from the page's first frame until it is let go or a page is asked for, as the movies' `BkMenuList.ProcessInput`:
  - Up and Down move the focus through the buttons, wrapping, with SNDChange; Left and Right have no neighbours.
  - Confirm does the focused button's action: SNDSelect where it acted, SNDError where it did not.
  - Back quits, as `quit` does, with the back sound; the prompts are SELECT, CONFIRM and QUIT, on Back's button.
- **Pages**: an action that opens a page asks the front end for it (`FrontEnd::Open`, `TargetPage` and `Requested`, as the movies' `FETargetPage` and `FEChangePage`), and the front end runs the transition and loads the page, which is a movie until it has a scene.
- **Release**: SNDClose, then Main's frames 30 to 39, from frame 29, where it stopped open.

- **Layout** (layer 2) uses the centred 640×480 movie stage at full picture height. Main's frame 29 sets the resting positions. The page extends from the back of the right rail to the screen edge, with 36 stage units above and 12 below. Its column uses a bounded canvas inside that frame. UI SCALE changes the logo, headings, rows, selector box and prompts together, up to the width the page can fit. A vertical `Stack` grows the menu down from the top and the prompts up from the bottom. The column starts `RulerBlueprint::ContentInset` (30) scaled units from the rail, with the logo another 6.3 in. The selector lines span the full page width at every scale.
  - **Logo**: `g_BLACK_Logo`, from the front end's shared `common` movie (Common.bin), not the page's own: one 256x32 shape showing its image 21, `BLACK_Logo.tif`, the top eighth of common's only texture page, mapped whole, at half intensity. Main draws it at 0.75, 192x24, the scene a little in from the column, at its top. The scene finds the page through `FrontEnd::FindMovie`, whose name must be in title memory: no string of the game's holds `common`, so the scene keeps a copy of it, made once in the game's heap (`TexturePage(std::string_view, …)`).
  - **Rows**: a vertical `Stack` of the buttons, 67 under the logo, each row 25 high, as the movie's fields are apart, indented so that their labels start where the prompts' do. A left-aligned field's text starts 4 in from its bounds: Apt's `FieldInset`, then the 2 the game's layout keeps at either side of the bounds, which a centred field, as PRESS START's, does not show. Each label is size 15, `ff6f917c` at half intensity, laid out by its capitals (`Text::Capitals`), centred down its row, as the selector and flashes are. A game string is asked again each frame; a runtime or mod text is set again as the texts change. Mods' rows lay themselves out with the rest. The rows' view takes what the menu has left, down to a row's height above the prompts, and cuts the rows there: with more than fit, it shows as many as do and scrolls a row at a time to keep the focus in it, gliding there with the selector, by the focused row's highlight (`InterpSelector`), Up and Down still wrapping, the list scrolling back to its top as Down wraps.
  - **Prompts**: under a fill, at the column's foot, a vertical `Stack` of `ButtonPromptBlueprint`s, 22 apart, closer than Control_Prompt_SELECT_Ver and Control_Prompt_CONFIRM (corexbox) are, 28, for the device's larger glyphs, their glyphs centred down at 404 and 431.9: select and confirm, the device's glyphs, their labels `$FE_SELECT` and `$FE_CONFIRM`, size 15, white at half intensity, from 285.5, the glyphs white. The glyphs stand as the front end's footers had them (`MenuArtwork`): 20 across, 4 before the label, centred down on the middle of its capitals (`Text::Capitals`).

- **Rulers** (layer 3): Main's, open, at its frame 29, both at the left: its Rolling number& bar (d1) at (120.6, 245.3) and its ruler_ line 2 (d5) at (217.3, 227.95), each standing on its own side of the window between their rails (`RulerBlueprint`), through which the film shows as it is, their curtains hanging out to either side, the menu's over the right one. The scene lays out the window between the rails' edges that face it (70.3 to 227.35) and stands the rulers at its sides, their points as far down as Main has them, under the rest. Their ticks scroll as the movie's do. Main moves them by frame: in from the right over frames 0 to 11, held until 20, parted to the left by 29, where they rest; let go, back off to the right by 39. The scene moves them from their rest by the same keys, drawn between frames, both across and down (the ruler_ line 2 settles 1.5 down as it comes in). Main moves the logo, TextAnim and the prompts across with the ruler_ line 2, each within a few units of it (TextAnim, still hidden then, 20 more while the rulers part); the scene carries the column across by the ruler_ line 2's keys.

- **Highlight** (layer 4): each button's clip (`BkMenuButton`'s movieClip, 19 frames), the label's node in its row. Its frames 1 to 10 scale it around the row's left middle up to 1.1 and take its colour to white, each multiplying by 1 − t and adding t × 254; it stops on its 10th (`HighlightFrame`, (19 + 1) / 2). `UnHighLight` plays frames 11 to 19 back to its first, where it stops again. Each starts from the frame across from the one it is on where the other was playing, as the movie's do. The focused row is highlighted from the page's first frame (`SetFocusButton`).
- **Selector**: Main's ButtonSelector, common's `Button_Selector_Animation`, a different clip from PRESS START's: its box 250 by 26, its bars 2 wide, its left line from the ruler_ line 2's rail's back, the page's edge, to the box (`ButtonSelector::Clip::Menu`). The scene lays it out on the focused row (`LockSelectorPos`), an absolute child of the rows, so it scrolls and is carried with them: centred down the row, its box from 5 left of the row, to frame the label, its right line running to the screen's edge (`BoxLeft`). It is drawn under the rows. Main's frame 29 opens it over its frames 1 to 9; frame 30, as the page is let go, sends it to its 11th, which shows nothing.
  - As the focus moves (`ChangeFocusButton`), the old row is let go, the new one highlighted, the selector's Scan, a white box over its own, flashes over 10 frames, and the selector glides from where it stood to the new row by the new clip's frame over its 10th (`InterpSelector`), then stands on it.

- **Opening** (layer 5): Main has no fade: the logo and the prompts are carried in with the ruler_ line 2, and TextAnim, 95 frames, plays from the page's first frame, on past Main's stop at 29, let go or not:
  - Its markers (d13 and d15), a white dash 10 by 2 and one 2 by 10, trace a box around the rows from frame 23 to 57, the first along its top from the right, then down its left, the second down its right, then along its bottom from the right; they flicker until 61 and are gone at 62. The scene takes from the movie's paths only how far along each side a dash is, and places the dashes around the flashes of the rows shown, each dash's inner edge on theirs, as the interface did (`MenuSweepAxis`), so they trace as many rows as show.
  - Each row shows at once, the top one at frame 43 and each next 3 frames later, with its flash over it (ch17): a white box laid out in the row where the selector's box would be on it, as the interface aligned it (`AlignFlash`), held at 1, 0.3, 1, 0.3, 1, 1, 0.75, 0.5, 0.25 and 0 by frame, over the row and not scaled with its highlight.
  - The selector opens at Main's frame 29, over the first row before its text shows, as the movie has it.
- **Closing**: Main's frames 30 to 39 carry the page off to the right with the rulers; the selector is gone at once. With animations off, the page opens and closes at once.

`blacktitlemenu2` places the same pieces some 31 to 42 units right of `blacktitlemenu`'s, unevenly (logo 31, prompts 32, rows 35, rulers 37 to 42): by hand, not by design. Both sets are laid out as `blacktitlemenu`, with its ruler keys.

## The loading screen

`LoadingScene`, in place of `loading_screen` at level 5; see [ui-scenes.md](ui-scenes.md). Its bullet and glint are on the movie's first texture page. That page is the game's, not Apt's: the front end loads Loading.bin whole into its containers (`black/Container.hpp`), with the pages already its Direct3D textures, and its LoadTexture callback (`0x112B60`) only hands Apt an image's page. The scene asks the game's own lookup, `FrontEnd::FindMovie` (`0x114280`, stdcall, the name in EAX), with the name its factory gets, and takes the page from what it returns.

## Without Apt

The registry currently uses the game’s empty movie for native pages. Shared movie slots, gameplay indicators and script-originated confirmations still use Apt. The [coverage table](page-coverage.md) distinguishes these from the navigable pages.
