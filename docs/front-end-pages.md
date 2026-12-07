# Front end pages

The runtime replaces the front end's movies with native scenes, one page at a time. A replaced page uses nothing of Apt: no movie data, no ActionScript, no scripting layer. It calls the game's natives directly as named `black::` functions, sets the front end's variables as named fields of its layout, and plays sounds by the game's own sound function. All addresses are in the USA `default.xbe`.

## The registry

`FrontEndPageRegistry` (`runtime().pages()`) holds a factory per movie name, case ignored, such as `PressStart` or `loading_screen`.

- **Load.** `aptLoadMovie` receives the level's path (`_level4`) in EAX and the movie's name pushed. Where the movie, its `_wide` suffix dropped, has a factory, the registry loads the game's empty movie in its place and pushes the scene the factory makes. The factory gets the name as loaded, in title memory, `_wide` included, for the game's lookups (`FrontEnd::findMovie`). A factory that makes none leaves the movie to load as before.
- **Made.** Before the scene shows, the registry publishes `PageSceneMade` with the movie's name and the scene (`runtime().events()`), for mods to change what it shows.
- **Prepare.** The empty movie has no `PagePrepare` to move `PageState` from 1 to 2 (`RunningPage`). For a page at level 4, the registry calls the scene's `prepare(frontEnd)` and sets the state itself.
- **Update.** In the front end's update (`FrontEndUpdate`), after the frame's press is in `FrontEnd::Input` and before the page runs, each shown scene gets `frontEndUpdate(frontEnd)`.
- **Release.** At `0x124487` (`mov eax, [ebp+0x388C]; cmp eax, 1`), with `Leaving` 1 the page has gone. The registry calls `release()`. A scene that plays out stays shown, and `Leaving` is held at 2 (`PlayingOut`) until its `playedOut()`, then set back to 1 so the front end loads the next page, as a movie's last frame did. A movie loaded onto a level that already shows one replaces it at once, as Apt replaces a level's movie: its scene is taken off without playing out. The front end reads Main's `_currentframe` as it calls `Release` (`+0x3950`) and, at `0x1245AB`, takes the page as gone at once where that frame is more than 10 short of `_totalframes`, or once Main reaches its last frame; a scene let go that early returns false from `release()` (`playsOut`). The game asks for the title menu twice as it first shows it; the first, let go in its first frames, is gone at once.
- **Take off.** A level's scene goes when another movie loads into that level. A page also goes once the front end stops (`Ready` 0). An overlay such as the loading screen stays while the game's state changes, until the empty movie is loaded into its level.
- **Sounds.** Loading a movie hands the game each of its sounds (`FrontEnd::loadSound`, `0x113DE0`), which keeps the numbers its natives play for `f_scroll` and `f_map`. For a replaced page, the registry calls `loadSound` with the game's own name strings (`FrontEnd::soundNames`, `0x2AC284`) and the numbers below.

## Sounds

`FrontEnd::playSound` (`0x11A610`) formats the number with `%d` and plays the sound of that name on the game's sound player (`0x1489D0`, or `0x148BF0` for the left and right pair). The numbers are FEAudio.awd's, named in `black::FrontEnd::Sound`:

| Number | Sound | The movies' name for it |
|---|---|---|
| 1 | `f_start` | |
| 2 | `f_sc_back` | |
| 3 | `f_confirm` | |
| 4 | `f_back` | SNDBack |
| 5 | `f_colapse` | SNDClose |
| 6 | `f_expand` | SNDOpen, 9 frames after it is started |
| 7 | `f_cancel` | SNDError |
| 8 | `f_proceed` | SNDSelect |
| 9 | `f_map` | SNDMapChange |
| 10 | `f_scroll` | SNDChange, SNDValueChange |

## Timing

A page's movie runs at 33 ms a frame. `PageScene::movieMilliseconds` scales elapsed time by the interface's menu speed. The title screen's opening is boosted as `MenuTiming` boosts it, `elapsed × speed + 5 × min(elapsed, 50)`, but only through its hold, once the rulers have parted (frames 24 to 124): their motion plays at the menu speed. With animations off, openings and closings run through at once, their sounds still playing.

## PRESS START

`PressStartScene`, in place of `PressStart` (FEMain.bin), built in layers. It has the behaviour (layer 1), the still screen (layer 2): the logo, PRESS START and the legal text, over the front end's film, PRESS START's pulse (layer 3), the selector behind it (layer 4), and the rulers, which part to reveal the screen (layer 5). The opening's timing and its sounds come next.

The screen is laid out on the movie's 640x480 stage, centred, which UI SCALE sizes. The movie's Main sits at (320.45, 240.7) on it.

- **Logo**: two 256x128 halves of the movie's first texture page (`FrontEnd::findMovie` with the name the factory gets), centred at (186.45, 135.7) and (442.45, 135.7): the left half from the page's lower half, the right from its upper. Apt draws a movie's bitmaps with the texture clamped at its edges (ADDRESSU and ADDRESSV CLAMP, `0xD5050`, set at `0xC676D`), and the runtime's 2D passes do the same (`GameCanvas`): wrapped, filtering would take the opposite edge of each half into it.
- **Layout**: the movie places its pieces by hand, a few units off the stage's centre (the logo 5.5 left, the selector 3 right). The scene lays them out centred across instead, at the movie's heights: a frame as wide as the rulers' rails are apart at rest (505.375), centred on the stage, holds the rulers at its edges, the selector between them and what they reveal.
- **Text fields**: each field's bounds run 2 left and above its origin. Apt sets the text `FieldInset` (2, 6) in from their top left (`0x118764`), and the game lays it across the bounds less 2 at either side, centred, in the menu font (`menuFont`).
  - PRESS START: `$FE_PRESSSTARTTOBEGIN`, size 15, `ff6f917c`, one line; bounds 379 wide, centred, their top at 338.7. Hidden until Main's frame 124. Its sprite (ch19) pulses over 30 frames, looped: each frame's colour transform multiplies by 1 − t and adds t × 254, toward white by frame 9 and back by 24, then holds. The scene keys the same multiply and add on the text's colour transform, by frame, drawn between frames; Apt adds to the colours it draws at half intensity, so the add is halved too.
  - Legal: `$FE_LEGALSCREENTEXT`, size 14, white, wrapping; bounds 514.95 by 40.8, centred, their top at 410.25.
  - Credit, the runtime's own: under the legal text's lines, 2 below, stacked with it (`Stack`), size 11, white: "RUNNER 0.1.0 / FOUNDRY 5.0.0", bRunner's version from `runner::Context::RunnerVersion` and the runtime's from its mod version. The small font has no middle dot, so a slash parts them.
- **Strings**: a `$` name is asked of the game's string lookup again each frame (`GameStringText`), as the movie did, so the text follows the language and the device in use: the runtime's rewording (`PromptWording`) makes START the controller's button or ENTER. The lookup keeps a string at one address while it does not change, so the text is set again only when that address does.
- **Selector**: Main's ButtonSelector (ch13) at (3.75, 110.15), its box open from (-176, -13) in it, 350 by 26, its lines 78 long, which stop short of the rails (the menus' rails fix, `MenuRails`, scales them to meet). The scene's `ButtonSelector` spans the frame rail to rail, its box 350 wide centred, its top at 337.85, so its lines end on the rails by layout. It is drawn over the rulers, its lines over their strips, where Main has it under them; PRESS START is drawn over it, in a second layer of what the rulers reveal, cut as the first. The frame's children are stacked by `Transform::Layer`: what is revealed, the rulers, the selector, PRESS START. Main's frame 124 plays it from its next frame to its 9th, where it stops open, on the movie's clock, drawn between frames; with animations off it is open at once. Main's frame 125, as the page is let go, sends it to its 11th, which shows nothing.
- **Rulers**: Main's ruler_ line 2 (d1) and Rolling number& bar (d146), from common, which differ: the second's bar is wider, it has one side strip at 60% to the first's two, two small squares near its top, and its ticks scroll down half as fast as the first's scroll up. Each is drawn as its movie has it (`RulerBlueprint`, `RulerType::Line` and `RulerType::RollingBar`), its ticks scrolling smoothly. The scene stands each at the frame's edge on its side, its rail's (`rail()`) edge that faces the page on it and its rail's middle at the stage's. Main moves them across, by frame: in from the right over frames 0 to 11, closed until 17, parted to the sides by 24; let go, together again by 128 and off to the right by 131. The scene moves them by the same keys, from where frame 24 rests them, drawn between frames and held where Main holds them. Their curtains, a dark teal (mesh colours are ABGR: `80101009` is red 9, green 16, blue 16), cover the screen while they are together.
- **Reveal**: Main's mask (d163, the 250 by 30 box, clipping depths 164 to 173: the legal text, PRESS START and the logo) widens with the rulers, between their rails (at frame 11, -6.3 to 8.7 against rails at -6.7 and 9.65), which leaves the rulers' thin strips under what it reveals while they are together. The scene draws the rulers over it instead, so they stay whole, and cuts those to between the rails' edges that face the page (`Transform::Clip`), so they show as the rulers part, at any size.
- **Lines**: the game's text drawing (`0xD7760`) advances a line by the text's size, with no leading. A line feed advances, a carriage return is skipped, and wrapping breaks between words at the field's width. Lines whose top falls below the field's height are not drawn. `Text::WrapWidth` and `Text::MaxHeight` do the same.

- **Prepare** (the movie's `PagePrepare`): the second film (`FrontEndState::Film` 2), looped (`LoopFilm` 1), and the attract mode (`FrontEnd::AllowAttractMode` 1). SNDOpen sounds 9 frames in.
- **Opening**: Main's frames up to 124, the hold after the rulers part (24 on) boosted.
- **Opened** (Main's frame 124): `ListenForPlayer("0")` (`0x11A7F0`). It sets `WaitingForStart`, and the game takes the next start press of any controller as the player's.
- **Start**: with Confirm in `FrontEnd::Input`, SNDSelect and `StartBootCheckProfile` (`0x113550`), the button's action on Xbox. Before the opening ends, the movie's Confirm plays SNDError, which its movie does not have, so nothing happens.
- **Release**: SNDClose, then Main's frames 125 to 131.

A native takes the front end's three parameters (`FrontEnd::Parameters`). The scene writes `"0"` into each, as the movie set them, while no script call is pending.

## Menu pages

`MenuPageScene` (`src/ui/screens/MenuPageScene.hpp`) is what the front end's menu pages built on Main and TextAnim share, the title menus' parts below made general: the rulers, in and out with Main's frames, and the page right of the ruler_ line 2, which it carries. A page gives it a `MenuPageDesign`: its heading (the logo, a title in the logo's place, or none), a text under it wrapped to the selector's box, its rows and the one focused first, and its prompts (`MenuPrompt`: a `ButtonPromptBlueprint` and its label). Up and Down move the focus, wrapping; Confirm (`confirm(frontEnd, row)`) and Back (`goBack(frontEnd)`) are the page's, each saying whether it acted, which its sound says (SNDSelect or the back sound, SNDError where it did not). The title menu and the confirmation are built on it; the options pages are to come.

## Confirmation

`ConfirmScene`, in place of `confirmwarning` (InGameOn.bin) where the runtime asked the confirmation (`Confirmations`): a page asks one with its title, its text, the page to go back to and what YES does, then opens `ConfirmWarning`. The scene shows the title in the heading, the text under it, YES and NO, NO focused, and the SELECT, CONFIRM and BACK prompts. YES does what was asked; NO and Back open the page that asked. Where nothing was asked, as for the pause menu's quit and restart, which set up the movie through its own variables (`FEConfirmYesGameCode`, `FEConfirmNoPage`), the movie shows as before.

## Title menu

`TitleMenuScene`, a `MenuPageScene`, in place of `blacktitlemenu` (FEMain.bin), shown to a profile that has played, and `blacktitlemenu2`, shown to a new one. One scene serves both, with the set of buttons the movie's `PagePrepare` makes. It is built in layers; it has the behaviour (layer 1), the still screen (layer 2), the rulers, in and out, carrying the rest (layer 3), the selector and the focused row's highlight (layer 4), and the opening and closing (layer 5).

- **Buttons** (`include/foundry/ui/screens/TitleMenu.hpp`), top to bottom, each with an ID, a label and an action:
  - `blacktitlemenu`: `continue-mission` (`$FE_CONTINUEMISSION`, page `MissionModeSelect`), `options` (`$FE_OPTIONS`, `OptionsMenuXbox`), `operator-profile` (`$FE_OPERATORPROFILE`, `OperatorProfile`).
  - `blacktitlemenu2`: `start-mission` (`$FE_STARTMISSION`, page `Difficulty`), `options`.
  - Then `quit` (`$FE_QUIT`), on both, which asks the confirmation with the game's quit texts (`$FE_QUIT`, `$FE_QUITWARNING`, as `SetupConfirmWarning('QuitConfirm')` sets them, `0x11A660`); its YES asks bRunner to end the run (`Presentation::requestExit`), its NO goes back to the title menu.
  - A label is a game string, a runtime or mod text, or literal text. An action opens a page, or is a callback, which calls the game through named `black::` functions and says whether it acted.
- **Mods**: as it is made, each time the front end loads it, the scene publishes `TitleMenuBuilding` with its buttons and the set, and keeps what the handlers leave: they add, take away and reorder buttons, and set the one focused first.
- **Prepare**: the second film, looped, and the attract mode, as PRESS START. SNDOpen sounds 9 frames in.
- **Input**, from the page's first frame until it is let go or a page is asked for, as the movies' `BkMenuList.ProcessInput`:
  - Up and Down move the focus through the buttons, wrapping, with SNDChange; Left and Right have no neighbours.
  - Confirm does the focused button's action: SNDSelect where it acted, SNDError where it did not.
  - Back quits, as `quit` does, with the back sound; the prompts are SELECT, CONFIRM and QUIT, on Back's button.
- **Pages**: an action that opens a page asks the front end for it (`FrontEnd::open`, `TargetPage` and `Requested`, as the movies' `FETargetPage` and `FEChangePage`), and the front end runs the transition and loads the page, which is a movie until it has a scene.
- **Release**: SNDClose, then Main's frames 30 to 39, from frame 29, where it stopped open.

- **Layout** (layer 2): on the movie's 640x480 stage, centred, which UI SCALE sizes, laid out from Main at frame 29, open, and TextAnim at its last frame. Everything but the rulers stands in a page that runs from the ruler_ line 2's rail's back at rest, its edge on the curtain's side, to the screen's right edge, its column where the ruler has its content, `RulerBlueprint::ContentInset` (30) in from there, so nothing of the page draws over the rail, which the ruler carries: a vertical `Stack` of the menu, the logo with the rows under it, from the top, 36 down the stage, growing down, and the prompts, from the bottom, 20 up from the stage's foot, growing up. The prompts' glyphs start at the column, the logo 6.3 in from it.
  - **Logo**: `g_BLACK_Logo`, from the front end's shared `common` movie (Common.bin), not the page's own: one 256x32 shape showing its image 21, `BLACK_Logo.tif`, the top eighth of common's only texture page, mapped whole, at half intensity. Main draws it at 0.75, 192x24, the scene a little in from the column, at its top. The scene finds the page through `FrontEnd::findMovie`, whose name must be in title memory: no string of the game's holds `common`, so the scene keeps a copy of it, made once in the game's heap (`texturePage(std::string_view, …)`).
  - **Rows**: a vertical `Stack` of the buttons, 67 under the logo, each row 25 high, as the movie's fields are apart, indented so that their labels start where the prompts' do. A left-aligned field's text starts 4 in from its bounds: Apt's `FieldInset`, then the 2 the game's layout keeps at either side of the bounds, which a centred field, as PRESS START's, does not show. Each label is size 15, `ff6f917c` at half intensity, laid out by its capitals (`Text::Capitals`), centred down its row, as the selector and flashes are. A game string is asked again each frame; a runtime or mod text is set again as the texts change. Mods' rows lay themselves out with the rest. The rows' view takes what the menu has left, down to a row's height above the prompts, and cuts the rows there: with more than fit, it shows as many as do and scrolls a row at a time to keep the focus in it, gliding there with the selector, by the focused row's highlight (`InterpSelector`), Up and Down still wrapping, the list scrolling back to its top as Down wraps.
  - **Prompts**: under a fill, at the column's foot, a vertical `Stack` of `ButtonPromptBlueprint`s, 28 apart, as Control_Prompt_SELECT_Ver and Control_Prompt_CONFIRM (corexbox) are, their glyphs centred down at 404 and 431.9: select and confirm, the device's glyphs, their labels `$FE_SELECT` and `$FE_CONFIRM`, size 15, white at half intensity, from 285.5, the glyphs white. The glyphs stand as the front end's footers had them (`MenuArtwork`): 20 across, 4 before the label, centred down on the middle of its capitals (`Text::Capitals`).

- **Rulers** (layer 3): Main's, open, at its frame 29, both at the left: its Rolling number& bar (d1) at (120.6, 245.3) and its ruler_ line 2 (d5) at (217.3, 227.95), each standing on its own side of the window between their rails (`RulerBlueprint`), through which the film shows as it is, their curtains hanging out to either side, the menu's over the right one. The scene lays out the window between the rails' edges that face it (70.3 to 227.35) and stands the rulers at its sides, their points as far down as Main has them, under the rest. Their ticks scroll as the movie's do. Main moves them by frame: in from the right over frames 0 to 11, held until 20, parted to the left by 29, where they rest; let go, back off to the right by 39. The scene moves them from their rest by the same keys, drawn between frames, both across and down (the ruler_ line 2 settles 1.5 down as it comes in). Main moves the logo, TextAnim and the prompts across with the ruler_ line 2, each within a few units of it (TextAnim, still hidden then, 20 more while the rulers part); the scene carries the column across by the ruler_ line 2's keys.

- **Highlight** (layer 4): each button's clip (`BkMenuButton`'s movieClip, 19 frames), the label's node in its row. Its frames 1 to 10 scale it around the row's left middle up to 1.1 and take its colour to white, each multiplying by 1 − t and adding t × 254; it stops on its 10th (`HighlightFrame`, (19 + 1) / 2). `UnHighLight` plays frames 11 to 19 back to its first, where it stops again. Each starts from the frame across from the one it is on where the other was playing, as the movie's do. The focused row is highlighted from the page's first frame (`SetFocusButton`).
- **Selector**: Main's ButtonSelector, common's `Button_Selector_Animation`, a different clip from PRESS START's: its box 250 by 26, its bars 2 wide, its left line from the ruler_ line 2's rail's back, the page's edge, to the box (`ButtonSelector::Clip::Menu`). The scene lays it out on the focused row (`LockSelectorPos`), an absolute child of the rows, so it scrolls and is carried with them: centred down the row, its box from 5 left of the row, to frame the label, its right line running to the screen's edge (`BoxLeft`). It is drawn under the rows. Main's frame 29 opens it over its frames 1 to 9; frame 30, as the page is let go, sends it to its 11th, which shows nothing.
  - As the focus moves (`ChangeFocusButton`), the old row is let go, the new one highlighted, the selector's Scan, a white box over its own, flashes over 10 frames, and the selector glides from where it stood to the new row by the new clip's frame over its 10th (`InterpSelector`), then stands on it.

- **Opening** (layer 5): Main has no fade: the logo and the prompts are carried in with the ruler_ line 2, and TextAnim, 95 frames, plays from the page's first frame, on past Main's stop at 29, let go or not:
  - Its markers (d13 and d15), a white dash 10 by 2 and one 2 by 10, trace a box around the rows from frame 23 to 57, the first along its top from the right, then down its left, the second down its right, then along its bottom from the right; they flicker until 61 and are gone at 62. The scene takes from the movie's paths only how far along each side a dash is, and places the dashes around the flashes of the rows shown, each dash's inner edge on theirs, as the interface did (`MenuSweepAxis`), so they trace as many rows as show.
  - Each row shows at once, the top one at frame 43 and each next 3 frames later, with its flash over it (ch17): a white box laid out in the row where the selector's box would be on it, as the interface aligned it (`alignFlash`), held at 1, 0.3, 1, 0.3, 1, 1, 0.75, 0.5, 0.25 and 0 by frame, over the row and not scaled with its highlight.
  - The selector opens at Main's frame 29, over the first row before its text shows, as the movie has it.
- **Closing**: Main's frames 30 to 39 carry the page off to the right with the rulers; the selector is gone at once. With animations off, the page opens and closes at once.

`blacktitlemenu2` places the same pieces some 31 to 42 units right of `blacktitlemenu`'s, unevenly (logo 31, prompts 32, rows 35, rulers 37 to 42): by hand, not by design. Both sets are laid out as `blacktitlemenu`, with its ruler keys.

## The loading screen

`LoadingScene`, in place of `loading_screen` at level 5; see [ui-scenes.md](ui-scenes.md). Its bullet and glint are on the movie's first texture page. That page is the game's, not Apt's: the front end loads Loading.bin whole into its containers (`fixes/ContainerLayout.hpp`), with the pages already its Direct3D textures, and its LoadTexture callback (`0x112B60`) only hands Apt an image's page. The scene asks the game's own lookup, `FrontEnd::findMovie` (`0x114280`, stdcall, the name in EAX), with the name its factory gets, and takes the page from what it returns.

## Without Apt

Hooking `aptLoadMovie` to load the empty movie in a page's place is accepted while some pages are still movies. Once every page is native, Apt is not started at all, and the scenes hold the page control and the film player themselves.
