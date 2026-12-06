# Native menus

BLACK's menus are Apt movies: the front end's pages, the loading screen, the pause menu and the rest ([apt-movies.md](apt-movies.md)). This port replaces them, one at a time, with scenes derived from `ui::widgets::WidgetScene` ([ui-scenes.md](ui-scenes.md)). A ported page loads no movie: its scene draws it, takes its input and calls the game's own code for what the movie's script did.

Pages are ported in the order the game shows them:
1. The loading screen (`Loading_screen`, Loading.bin).
2. PRESS START (`PressStart`) and the boot sequence before it (`BootSequence`).
3. The title menu (`blacktitlemenu` and `blacktitlemenu2`).
4. Then the options pages, mission and difficulty selection, the operator profile, and the rest of the front end.
5. Then the in-mission menus: pause, mission failed, mission complete.

## Taking a movie over

The front end keeps running the page as it does for a movie. Only the movie is left out.

Every movie the front end shows goes into a level through `aptLoadMovie` (0x110760), with the level's path ("_level4") in EAX and the movie's name as the argument:
- the loader, 0x122330, for pages (level 4) and the loading screen (level 5);
- 0x122590, which empties levels 1, 2, 3 and 6;
- the end of a change of the game's state (0x20D360), which loads "Empty" into levels 5 and 6 once the next state is ready. This is where the loading screen ends.

`ui::PageScenes` hooks `aptLoadMovie`'s first instruction. Where a scene is registered for the movie's name (its "_wide" suffix aside), it hands Apt "Empty" in place of the name and pushes the scene. The scene stays until the level loads another movie or the front end goes. If the factory makes no scene, as where the data the scene draws from is not loaded, the movie loads as before.

For a page, the loader goes on as before, so:
- `Page` holds the page's own name, and the runtime's other features keep finding the page by it.
- The front end's transitions work unchanged. A page change calls `Release` on the empty movie, which ignores it. "Empty" has one frame, so the front end would move on at once; `PageScenes` holds it while the scene plays out (see below).
- The front end calls `Prepare` each update while `PageState` is 1, and starts the page (2) once it returns "true". "Empty" has no `Prepare`, so `PageScenes` sets `PageState` to 2 once the page has loaded.
- The films, which the front end state plays, are not Apt's and go on as before.
- Apt hands the game each sound of a movie it loads, and of the movies it imports (FEAudio's), through the LoadSound callback (0x113DE0): the sound's number and the name it is exported by ("f_map.wav"). The game keeps the numbers of f_scroll, f_map and p_scroll, which its natives play: `LevelSelect` plays f_map. The empty movie has no sounds, so `PageScenes` hands the game the replaced movie's (`PageScenes::loadSounds`, `black::FrontEnd::loadSound`). Without them, with every page from the start replaced, `LevelSelect` played sound 0, which the bank lacks, and the game read through a null pointer (0xBC898). The boot's memory card message had loaded them until it was replaced too.

The scenes are part of the game's picture: the runtime's canvas draws through the game's own 2D batch (`interface::GameCanvas`), so the game's gamma ramp applies to them as to everything else, the screen fade (`Display::Fade`, 0xD5B0, set by 0x15A8A0) included. 0x176360 builds that ramp (`Display::gammaRamp`, 0x2D68D8) as `min(255, 2.2 · (Brightness + 1) · gain · Fade · (i / 255)^1.2)` for each channel, about twice as bright as linear. D3DDevice_SetGammaRamp (inlined at 0x17643F) copies it into the device. Apt draws at half intensity for that ramp to bring back up, and `MovieClip` draws the movies' colours as Apt does. Measured against the original, the loading screen's steady-state frames agree within 1% in mean brightness, and the title screen's rails within 3%.

## Drawing from the movies' own data

A movie's look and motion are data: its shapes and their texture pages, its sprites' timelines, its text fields. `ui::widgets::MovieClip` plays a movie's main timeline from that data and draws it through the painter. It places, moves, colours and removes clips frame by frame at the movie's rate, and draws between frames as the runtime moves Apt's clips. Apt neither loads nor runs the movie. Of the movie's ActionScript, only the frames' scripts that play, stop and go to frames run (below); what the rest did is the scene's to do.

`apt::MovieData` reads the data where the front end keeps its containers loaded (`FrontEnd::Containers`, 0x36B8, which `FrontEnd::findMovie` searches). The container's load turns its tables' offsets into pointers and registers its texture pages, which then have physical addresses. Apt's data is different: it holds offsets from its start until Apt loads the movie into a level. That load makes them pointers, binds each shape to its geometry through the game's callback (0x112B00) and maps each textured mesh onto its page. Apt undoes it all when it releases the movie (0xFC610). `MovieData` reads either form:
- **Pointers:** words below Apt's data's address are offsets from it.
- **Geometry:** an unbound shape holds its own index. The geometry table keys it by that index in decimal, coded in base 40 as the game's resource names are (0xC0C00, `apt::geometryKey`).
- **Texture mapping:** an unmapped mesh maps onto its image. The image table, keyed by the image's index, gives the image's rectangle and page.

Text fields show the game's string for "$NAME" variables, and for "&NAME" the text the game sets: a pointer to a UTF-16 string in the front end's Strings table (table 3), which the field looks up by the name's hash (0x1184D0, 0x1185B6) and `PageScripts::string` reads. The game sets those as the page asks, as SetCurrentObjectives sets FE_CURRENTOBJECTIVE, and can move the string, so the field reads it again each time it draws. Fields with Multiline (header +0x2C) break at their line breaks, and with WordWrap (+0x30) wrap to their width; the text sits 4 stage units lower than its field's top, where Apt draws it. All are drawn in the game's font the movie's font stands for. The game maps the font name with `Game::fontNamed` (0x13CD0): "ITC Machine Std" is its first font, "Eurostile LT Std" its second.

What else `MovieClip` reads from the data:
- **Colours.** A shape's colours hold 0x80 for full, alpha included. Apt draws shapes and text at half intensity, which the gamma ramp doubles.
- **Mesh kinds.** A mesh's vertex count is its low 16 bits; the high 16 give its kind. Kind 0 is a triangle list. Kind 2 is hairlines, two vertices each, as the rulers in the common movie, drawn one canvas unit across.
- **Imports.** A movie imports characters from others: the common movie's art, the core movie's prompts, FEAudio's sounds. Each import names a file, as "../FEAudio/FEAudio", whose last part is the movie, and the name the movie exports it by (`MovieData::imported`, `exported`; the movie's imports at 0x28, its exports at 0x30). `MovieData::find` names the movie as the front end's findMovie (0x114280) does: the last part of the path, with CorePS2 and CommonPS2 standing for CoreXbox and CommonXbox (its table at 0x2AC274).
- **Sounds.** Frame command 6 starts a sound character (type 6). Its number goes to the game's StartSound, Apt's callback at gAptFuncs + 0x5C (`FrontEnd::playSound`, 0x11A610), which plays the sound named by that number.
- **Scripts.** A frame's script that only plays, stops and goes to frames or labels, of its own timeline or of the clips it names, as `ButtonSelector.gotoAndPlay(11)` or `_root.SNDClose.play()`, runs as Flash runs it (`MovieData::clipScript`, read once per script). `MovieData` decodes the bytecode for that: the pushes of constants (the constant file's values, at 0x18 and 0x1C, and the constant pool), `GetVariable` and `GetMember` for the clip's path, and the clip's `play`, `stop`, `gotoAndPlay` and `gotoAndStop` through `CallMethod`. A goto stops unless a Play follows it. Only the frame a goto reaches runs its script. Other scripts are the scene's to do: `MovieClip::onFrame` runs the scene's code when a clip reaches a frame, and the clips' controls (`play`, `stop`, `goTo`, `moveTo`) do what the scripts' gotoAndPlay and _x did, by the clip's path of instance names ("Main.ButtonSelector"). A clip a script has moved no longer takes the timeline's motion, as in Flash. A script that branches is the scene's too, even where it ends in a stop: PauseMenu's Main stops at frame 29 (Flash's 30) only through one, which `PauseMenuScene` does by `onFrame`, or the page plays on past where it rests.
- **Masks.** A clip placed with a clip depth is a mask. It is not drawn, and what it would clip is drawn whole, as the painter cannot clip yet.

## Pages that run as the movie did

A scene for a page derives from `ui::PageScene`, a `WidgetScene`. `PageScenes` gives it each front end update while it is shown (`PageScene::frontEndUpdate`), after the front end has read the frame's press into `FrontEnd::Input`, as the movie's Update read `FEInputId`. The game's controller handling therefore stays the game's: the player's port and the start press. The scene is not modal, and Back does not close it. A movie's Update takes the press only while `FERelease` is 0.

A page change lets the page go. For a movie, the front end calls its Release where its Main has frames to play (0x124396), which plays Main on into its closing and sets `FERelease` (`FrontEnd::Leaving`, 0x388C) to 2. The front end then waits: the movie's Update sets 1 once Main shows its last frame, and the front end itself goes on where Main was let go more than ten frames before its end, or has gone round past where it was let go (0x1245AB). With 1, it loads the next page (0x124487).

For "Empty" it sets 1 at once. `PageScenes` hooks that check (0x124487, the front end in EBP): with `Leaving` 1, it lets the page's scene go (`PageScene::release`), and while a scene let go has not played out (`playedOut()`), it sets `Leaving` back to 2, so the front end waits for the scene as for the movie. The scene stays shown until it has played out. Input stays held off meanwhile, as the front end reads the press only while `Leaving` is 0 (0x12435F).

## The loading screen

`ui::menus::LoadingScene` stands in for `Loading_screen` at level 5. It is a `MovieClip` of loading_screen, the stage centred in the 4:3 area. The movie's script at frame 69 goes back to the "loop" label, and `MovieClip` runs it. It takes no input.

## PRESS START

`ui::menus::PressStartScene` stands in for `PressStart` at level 4, a `MenuScene` of pressstart: the BLACK logo, the legal text, the rulers and their backdrops from the common movie, and "PRESS START" under the selector, its one button. Beyond the menu's own, it does what the page's script did:
- **PagePrepare.** Sets `FECurrentFmv` to 2, `FELoopFmv` and `FEAllowAttractMode` to 1: the film behind the page, looped, and the attract mode.
- **Main's frame 124 (Flash's 125).** The opening has played. It plays the selector, gives the button its action and calls `ListenForPlayer(0)`, with which the game takes the next start press of any controller as the player's, then stops Main. On Xbox (`FEPlatform`), the action is the `StartBootCheckProfile` native; elsewhere it is the IntroCredits page. Before then, Confirm plays the error sound, which this movie lacks.
- Its opening plays faster, as `MenuTiming` plays the title screen's.

The natives are called through `PageScripts::call`, which runs them through the game's own dispatcher (0x112F30) as the scripts' `FEFunctionTrigger` did.

## What a page's script did

A movie's script reaches the game in four ways ([apt.md](apt.md)). The scene does each directly:

| The script | The scene |
|---|---|
| A native, through `FEFunctionTrigger` | `PageScripts::call`, which runs the native the page group registered through the game's dispatcher (0x112F30) |
| An extern variable, as `FECurrentFmv` | Writes the field the page group bound, through `PageScripts` (the front end's variable tables) |
| A page change, `FETargetPage` and `FEChangePage` | `FrontEnd::open` |
| A function the front end calls on the movie, as `FmvHasFinished` | `PageScene::called`: `PageScenes` hooks `AptCallFunction` (0x101420, the movie's level in EAX) and hands the call to the scene shown at that level, where the empty movie has no such function |

Text comes from the game's string table by the `$FE_…` names the movies show, through `i18n`, so that it follows the game's language.

## The menu scenes

The front end's pages of buttons share their script: each movie defines BkMenuList and BkMenuButton itself, in a few versions. Most pages have the same one: the title menus, PRESS START, the options pages (OptionsMenuXbox, ControllerSetup, ControllerCustomXbox, SoundSetupXbox, PictureSetupXbox), Difficulty, the results, the memory card pages, ProfileOptions, the unlocks, and the in-mission PauseMenu, PauseMenuObjectives, PauseMenuOptionXbox, MissionFailed and ConfirmWarning. The selection pages (MissionModeSelect, OperatorProfile, CreateBlackProfile, the virtual keyboard and the intro pages) have the same, with traces taken out, and BkValueList for their maps and values; and the boot sequence, the legal screen, the film player, the credits and MissionComplete theirs. `ui::menus::MenuScene` is a port of that version and of the pages' common functions (Prepare, Update, Release). A page derived from it lists its buttons, their links and actions in `prepare`, as the movie's PagePrepare did:
- **Prepare.** Plays SNDOpen from its second frame, then `prepare`.
- **Update.** While the front end runs the page (`Leaving` 0), ProcessInput: Up, Down, Left and Right move the focus along the focus's links, with SNDChange and the selector's Scan; Confirm runs the focus's actions, its native (unless a call waits), its page and its function, with SNDSelect, or SNDError where it had none; Back runs the focus's back native, the page's back native, function and page, with SNDBack or SNDError. Without actions of its own, Confirm runs the page's back function and page. A sound of the focus's own clip plays in place of the page's; one sound plays an update. The SelectPrompt, ConfirmPrompt and BackPrompt flash as the press moves, confirms and goes back.
- **Buttons.** A button's clip highlights by playing from its first frame to its middle (its frame count plus one, halved, from 1), where it stops, and unhighlights by playing on to its end. Either starts from the mirror of where the other has got to.
- **The selector** takes the focus's position, its `_x` and `_y` in the focus's own parent, as the class sets them; on a row the scene adds, the row's origin. While the focus highlights, it goes from where it was to the focus by how far the highlight has played.
- **Release.** Plays Main on into its closing, where the front end waits for it (Main let go in its last ten frames), and the page has played out once Main shows its last frame. Main's frames' scripts play the selector, send it to its closing and play SNDClose.
- **Timing.** The clip plays at the menus' speed (`interface::MenuTiming`); with animations off, the opening and the closing run through at once, each frame's scripts and sounds included.

## The film pages

`ui::menus::FilmPageScene` stands in for the pages that only play a film, once, and show nothing: `BootSequence`, `IntroCredits`, `BlackIntroSequence` and `FMVPlayer`. Their movies place nothing on the stage, and their one button has no clip (BlackIntroSequence names `Main.BlackIntroSequence_Text`, which the movie lacks), so the scene draws nothing over the film. Each is a `MenuScene` with one button, focused, as the page's PagePrepare made it:

| Page | Film (`FECurrentFmv`) | Confirm | `FmvHasFinished` |
|---|---|---|---|
| BootSequence | 1, not looped | the `DebugGoToTitleMenu` native | opens PressStart |
| IntroCredits | 6, not looped | the `SkipIntroCredits` native | opens BlackIntroSequence |
| BlackIntroSequence | 4, not looped | `StartMainMenuSkip`, a function calling that native | `GotoMainMenu`, which calls the `StartMainMenu` native |
| FMVPlayer | none: the game sets the film player's film itself before it loads the page, a mission's (0x20D2FB) or the end credits, 21 (0x208CB2) | the `TriggerFMVDone` native | the `TriggerFMVDone(1)` native |

The `Credits` page (film 21, back to the options) and InGameOn's `MissionComplete` (the demo's "mission complete") are never opened in the retail game: no code names them, and the options pages have no credits entry. The game plays the end credits through FMVPlayer. `Map` has no script; it is art the mission select imports. None of them gets a scene.

The front end calls `FmvHasFinished` on the page's level each update while its film player rests in its done state (`FrontEndState + 0x1F4` 0x37, 0x20F102) or a timer at `+0x218` says so (0x20F132). The film before the page leaves the player done until the page's Prepare asks for its own, so the scene takes the call only once prepared, as the movie's page does.

## The title menu

`ui::menus::TitleMenuScene` stands in for both title menus: `BlackTitleMenu`, for a profile with progress (CONTINUE MISSION to MissionModeSelect, OPTIONS, OPERATOR PROFILE to OperatorProfile), and `BlackTitleMenu2`, without (START MISSION to Difficulty, OPTIONS). OPTIONS opens OptionsMenuXbox on Xbox and OptionsMenu elsewhere. The rows go round, up and down. PagePrepare's variables are PRESS START's.

The runtime's QUIT is part of it: a copy of the last row's clip (`MovieClip::duplicate`) under it by the rows' pitch, following it as it moves (`MovieClip::follow`), showing FE_QUIT (`MovieClip::setVariable`). It and Back open the game's ConfirmWarning page with the title's texts (`ConfirmWarningScene::setTexts`), its NO back to the title menu and YES ending the game (`runner::Presentation::requestExit`).

## ConfirmWarning

`ui::menus::ConfirmWarningScene` stands in for `ConfirmWarning`, the YES and NO under a title and a message (`FE_CONFIRMWARNINGTITLE`'s and the body's '&' strings, at 0x2EC600 and 0x2EC8F8). The focus starts on NO. It answers the `ui::menus::Confirmation` its asker left with the runtime: YES runs its native (the script's `FEConfirmYesGameCode`) or its function, NO and Back open its page (`FEConfirmNoPage`). In a mission, `ConfirmWarningScene::ask` opens it and has the game set its texts through `SetupConfirmWarning` (0x11A660) with the setup the page's script named, as RestartConfirm and QuitConfirm. Asked from the title, it plays the front end's sounds in place of the in-game movie's.

## Operator profile

`ui::menus::OperatorProfileScene` stands in for `OperatorProfile`, the title menu's OPERATOR PROFILE. It calls SetupOperatorProfileStrings, which fills in the player's name, rank and totals, and focuses its one button, `Main.Ok_Text`. The button has no action, so Confirm goes back to the title menu, as Back does.

## Profile options

`ui::menus::ProfileOptionsScene` stands in for `ProfileOptions`, the title options' PROFILE. NEW, LOAD and SAVE call StartNewProfile, StartLoadProfile and StartSaveProfile, which go on to the game's memory card pages. AUTOSAVE is the movie's BkMultiChoiceMenuButton, a BkMenuButton whose ProcessInput gives the press to its BkValueList. The scene does this in `inputTaken`: on autosave, Left goes to ON and Right to OFF, out of the last point and lighting the new one, and calls StartAutosaveSelect with 1 or 0. The game asks before it turns autosave off. The page opens on `FE_MemcardAutosaveOn`'s choice and tells the game of it, as SetMoveFunction did. The rows go round, from NEW, and Back returns to the options.

## Memory card messages

`ui::menus::MemcardMessageScene` stands in for `MemcardMessage`, the game's memory card questions and notices, as the autosave choice asks. It shows up to three options, `FE_MemcardOptionCount`, going round, with the focus on `FE_MemcardOptionSelected`, held to the last. Confirm sets that variable to the option chosen and calls MemcardSelectOption, and Back does nothing. The movie has a set of prompts for each kind of question, `Main.ButtonIconTypes.Type1` to `Type5`, and shows the one `FE_MemcardPrompt` names. Their copies of the CorePS2 prompts are not always named for what they show: Type2's CONFIRM is named `BackPrompt`, which had Apt's legends draw B beside CONFIRM. MenuScene stands a native prompt in for every copy of each prompt (`MovieClip::findImports`), each by the export it is, so CONFIRM shows A. A stand-in hides as a script hides its clip or a clip it is in.

## Memory card slots

`ui::menus::MemcardSlotsScene` stands in for `MemcardSlots`, the profile slots that loading and saving go through. It shows three slots going round, with the focus on `FE_MemcardOptionSelected`. Confirm answers with the slot and Back with 3, each by setting that variable and calling MemcardSelectOption, as SelectSlot1 to 3 and SelectBack did.

## Virtual keyboard

`ui::menus::VirtualKeyboardScene` stands in for `VirtualKeyboard`, where a new profile's name is typed. It starts from `Str_KeyboardIn`, with the cursor at its end and the focus on DONE. The keys are the movie's KeyBoardChar: forty, in four rows, each showing a letter, a symbol or an accented letter as the mode is, and ACCENTS and SYMBOLS switch to their mode and back, the key then reading ALPHABET. A key types what it shows at the cursor, up to 19 characters; SPACE types a space, BACKSPACE takes the character before the cursor out, and the arrows move the cursor. The links are the movie's Setup functions': the rows go round through DONE, ACCENTS, SYMBOLS and BACKSPACE beside them, SPACE under the last row, and the middle bottom row's keys over the arrows. After each change the scene calls `FE_UpdateString` with the name up to the cursor, the size 20 and the name, which sets `FE_KEYBOARD_RESULT` for the page's `Result`. The movie then called `FE_UpdateCursor`, whose answer, `UpdateCursorCallBack`, moved `Cursor` by the width of the name up to the cursor in Eurostile at 20 (0x11EFA0). The scene measures that width itself, as `ui::measure` of the menus' font, and moves the cursor. DONE calls `FE_KeyBoardDone` with the name, and Back sets `FE_MemcardOptionSelected` to 1 and calls MemcardSelectOption.

The scene wants text (`Scene::setWantsText`), so a physical keyboard types while it is shown, as Blackout Legacy's ProfileKeyboard had the movie's own functions type: a letter, a digit or one of the symbol keys' ASCII characters types it, upper case as lower case, Space types a space, Backspace takes one out and Enter is DONE, one character an update. ProfileKeyboard, which drove the movie, is gone. The keys show their symbols as Apt shows text: a leading "_" shows the character after it as it is, so "_&", "__", "_$" and "_#" show "&", "_", "$" and "#" (`MovieClip::textFor`, as 0x11868E). Natives' parameters are UTF-8, as the game decodes them (0xBFD30), so accented names pass whole (`PageScripts::call`).

CreateBlackProfile, ChooseDifficulty and MissionModeSelect2 are in FEMain, but nothing in the game or in the other movies opens them, so they have no scenes.

## Mission select

`ui::menus::MissionModeSelectScene` stands in for `MissionModeSelect`. The selection pages' BkMenuList and BkMenuButton turned out to be MenuScene's version: only their traces differ. What these pages add is the map, the movie's BkValueList and BkValuePoint. A point per level, `Main.Map.Point1` to `8`, is open where its `FELevelUnlocked` flag is 1 or more. Right goes to the next open level and Left to the last, without going round (SetupLinks). As a point takes the focus it does its HighLightAction, SelectMapPage: the last page's point goes out (`MenuScene::unhighlightClip`), and the map plays from its frame for going forward or back to that page, or rests on it. Each of the map's stops calls ChangePage, which lights the page's point (`highlightClip`). The scene does this with `onFrame`, as the stops' scripts call a function of the movie's that MovieClip cannot run, which drops their `stop` too. With the focus it calls `LevelSelect` with the level from 0, which sets the level's name and rating, and plays `SNDValueChange`. The page opens on the last level played, the highest flagged 2, or else on the first. Confirm, on `Main.PressXForInfo`, goes to Difficulty, and Back to the title menu. The map's input runs after the menu's, through `MenuScene::inputTaken`, as the page's Update called ProcessMapInput after ProcessInput.

## Difficulty

`ui::menus::DifficultyScene` stands in for `Difficulty`, after the mission select: easy, normal, hard and black ops. Easy is always open, and each one after it opens once `FE_MissionDifficulty` is past it. Open rows show their text and join the focus's ring, between the last open one and easy. Locked rows show `Locked`, their tick box at half alpha (`MovieClip::setAlpha`, as a script's `_alpha`), and the focus never reaches them. A tick marks each difficulty `FE_MissionDone` has its bit for, from easy's bit 0. The focus starts on `FE_DifficultySelection`, held to the hardest open difficulty, as SetDifficultyPoint did. As a row takes the focus it calls `UpdateDificulty` with its number from 0 (sic, the game's name), which sets the description. Confirm calls `SelectedDifficulty`, and Back `DifficultyBack`.

## The pause menu

`ui::menus::PauseMenuScene` stands in for `PauseMenu`: CONTINUE, OBJECTIVES STATUS, RESTART MISSION, OPTIONS and QUIT, going round, under the current objective. It calls SetCurrentObjectives as it opens. CONTINUE and Back call ClosePauseMenu (0x1234B0); OBJECTIVES STATUS opens PauseMenuObjectives; OPTIONS opens PauseMenuOptionXbox on Xbox and PauseMenuOption elsewhere; RESTART MISSION and QUIT ask ConfirmWarning, whose YES calls RestartLevel (0x124250) or QuitLevel (0x124850) and whose NO comes back. While the game still loads the pause menus' other pages (`FELoadingPauseMenus`, FrontEnd+0x3920, cleared at 0x1209A4), it shows the loading message in place of the selector and prompts, as the page's ShowLoadingMessage and HideLoadingMessage did.

## Objectives status

`ui::menus::ObjectivesScene` stands in for `PauseMenuObjectives`: the secondary, blackmail, intel, recon and armament objectives, going round, the focus starting on blackmail. Each calls ChangeObjectiveHint with its number, from 1, as it takes the focus (BkMenuButton's `selectFunction` and `selectValue`, `MenuScene::Button::HighlightNative`), which shows its hint. It calls SetCurrentObjectives as it opens, which fills in the target and the ratings. By `FEDiffMode`, as SetMostVisible and SetDestructVisible did: on 1 the objectives but the secondary show Complete and the secondary Not Applicable, on 2 all show Complete, otherwise all Not Applicable. Back returns to PauseMenu.

## Mission failed

`ui::menus::MissionFailedScene` stands in for `MissionFailed`. CONTINUE shows where `FE_LevelAllowContinue` lets it, its disabled art otherwise, and the focus starts on it or on RESTART MISSION. At Main's frame 39 it shakes the screen (the `Shake` native, as the script's `_root.ScreenShake`), and at frame 60 gives the buttons their actions: ContinueMission, and RESTART MISSION and QUIT through ConfirmWarning (RestartMission and QuitFromMissionFailed), as SetupButtons did.

## The options menus

`ui::menus::OptionsScene` stands in for both options pages, the title menu's `OptionsMenuXbox` and the pause menu's `PauseMenuOptionXbox`, so the runtime's pages are drawn one way in both. The movie plays the page's frame, title and prompts. Its own rows are hidden (TextAnim's four, or Main's toggles and volumes), and the runtime's rows (`parts::MenuRow`) hang from where the movie has its first row (`MovieClip::pin`), at the movie's pitch (25 and 27). The title's rows show as TextAnim shows its own, from its frame 46, one every 3 frames.
- **Rows.** The menu's rows are the catalog's pages on that menu; the title's also has PROFILE, the game's ProfileOptions, at its order. The game's settings are rows of the runtime's pages: crouch toggle, look inversion and vibration lead INPUT, and the sound and music volumes lead AUDIO, each through the variable and native the page's script used (`options/GameRows.hpp`). The title menu's own setup pages are no longer opened.
- **Pages.** A page's row shows the options page again with the page's rows and its title in the movie's (`MovieClip::setText`). Back returns to the row it was opened from (`OptionsNavigation`, kept by the runtime across the reloads). Left and Right change a value, Confirm presses it, and links open their pages the same way. Rows that cannot change are greyed. The rows scroll with the focus, eight at a time, and the values end inside the selector's right tick.
- **Leaving.** Back from the menu's own rows does what the script did: the title's saves the settings (`StartAutosaveSettings`), the pause menu's returns to PauseMenu.
- **Commands.** A page's APPLY and DEFAULTS show right of BACK, APPLY above, as `parts::Prompt`s on the movie's BACK prompt. They are dimmed while they cannot run and run as their key or button goes down (`options::OptionControls`). A focused row with its own settings puts SETTINGS in APPLY's place.
- **Full-screen pages.** A page with a `Scene` factory, as MODS, pushes its scene over the menu.
- **The preview.** In the pause menu, while DISPLAY, GRAPHICS or a page under them shows, the page opens a window onto the paused world, as Blackout Legacy's preview did: over 0.35 s, the curtains (Main's depths 1 and 8) go to 4.5% and 53% of the canvas's width and their translucent sheets darken (`MovieClip::adjust`), the rest of the stage moves over by as much as the right curtain is short of the window, and the values stay by the selector's right end.

## MODS

`ui::mods::ModsScene` is the MODS page, laid out as Blackout Legacy laid it: a list of eight rows at the left (the mod's name, and RUNTIME, ON or OFF), the focused mod's details beside it in ten lines, and the commands' legends under them, over the ruler panel's dark sheet across the whole canvas. It is opaque over the film behind the menus and modal, and fades in and out over 0.3 s at the menus' speed. T or Y turns the focused mod on or off; Confirm moves the focus to its command, where Up and Down scroll the details; I or X imports a package, with a dialog to accept what replaces installed mods, paged with Left and Right; while a change waits for the next run, R or Black restarts the game after a dialog. Its text is `parts::MenuRowView`s in the rows' green, tinted and sized as legacy tinted its copies of the row, and its legends' glyphs `parts::PromptGlyph`s.

## Parts

The menus are built of parts a mod can use too, in `include/foundry/ui/parts/`: each a `widgets::NodeTemplate` that constructs a widget tree ([ui-scenes.md](ui-scenes.md#templates)).
- **`parts::Selector`**: the bar behind the focused row, a tick at each end and a rail out from each, as the movies' Button_Selector_Animation (Core sprite 13) draws it, without the movie. Its `SelectorShape` lays the parts out from its `SelectorMeasures` and how far open it is (`Open`, 0 to 1): the bar's width, the ticks' spread and height and the lines' opacity follow the movie's keys at its frames 1 to 9. With `FitToEdge`, the bar reaches out so that the right rail reaches the canvas's edge, as long as the left one, as the runtime fits the movies' selectors to a widescreen display. It animates Appear (opening, over 8 frames at 30 a second), Scan (the flash across the bar as the focus moves, frames 4 to 11) and Disappear.

- **`parts::MenuRow`**: a row's label from its origin and its value ending at `Right`, in the menus' font at size 15 in the rows' green at half intensity. Highlighted, it grows by a tenth and goes to white over 9 frames, as the movies' buttons do. Where label and value do not fit, the value keeps at least 45% of the room, and the text that does not fit scrolls across and back while the row is highlighted. A row that cannot change is greyed.
- **`parts::Prompt`**: a button's prompt as the movies' Control_Prompt clips draw it: the glyph centred on the origin and the caption at (18, -5.4) in white. Its glyph (`PromptGlyph`) is an image of the prompts' artwork (`Painter::image`), which its owner sets as the player's controller or keyboard changes (`interface::MenuLegends::image`). It plays Flash, the glyph growing by 30% and back over 9 frames, as the movies' prompts do as their button is pressed.

`MenuScene` stands a Prompt in for each of the movie's prompts, found by the name CorePS2 exports them by (`MovieClip::findImported`), as some movies leave theirs unnamed: SELECT for the pad, CONFIRM for A or Enter and BACK for B or Escape. Its caption is the movie's text. A stand-in is drawn as faded and tinted as its clip.

`MenuScene` draws a Selector where the movie's ButtonSelector clip is (`MovieClip::standIn`): the clip is not drawn, and the widget takes its position and scale each frame, so the movie's motion and the scene's `moveSelector` still carry it. It shows at once as the page is prepared and opens there.

## The menus' art

The movies' bitmaps, such as the BLACK logo, are in texture pages inside the front end's containers. The container's load registers them, and `MovieClip` draws them through `Painter::texturedTriangle` with no copy. The pages and most other movies have no texture pages of their own: they import their artwork from the core and common movies. `MovieClip` follows the imports, the core movie's as the front end names it (CorePS2 for CoreXbox).

## Verification

Each page is compared with the movie it replaces. Screenshots of both are taken at the same moments, in headless gamescope driven by the virtual pad (`out/tools/test/pad-run.sh`). The comparison covers what the page does to the game (the variables and natives, and where it leads) as well as how it looks.
