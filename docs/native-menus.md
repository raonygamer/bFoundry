# Native menus

BLACK's menus are Apt movies: the front end's pages, the loading screen, the pause menu and the rest ([apt-movies.md](apt-movies.md)). This port replaces them, one at a time, with scenes derived from `ui::widgets::WidgetScene` ([ui-scenes.md](ui-scenes.md)). A ported page loads no movie: its scene draws it, takes its input and calls the game's own code for what the movie's script did.

Pages are ported in the order the game shows them:
1. The loading screen (`Loading_screen`, Loading.bin).
2. PRESS START (`PressStart`) and the boot sequence before it (`BootSequence`).
3. The title menu (`blacktitlemenu`).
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
- The front end's transitions work unchanged. A page change calls `Release` on the empty movie, which ignores it. "Empty" has one frame, so the front end moves on at once instead of waiting for the movie to play out.
- The front end calls `Prepare` each update while `PageState` is 1, and starts the page (2) once it returns "true". "Empty" has no `Prepare`, so `PageScenes` sets `PageState` to 2 once the page has loaded.
- The films, which the front end state plays, are not Apt's and go on as before.

The scenes are part of the game's picture: the runtime's canvas draws through the game's own 2D batch (`interface::GameCanvas`), so the game's gamma ramp applies to them as to everything else, the screen fade (`Display::Fade`, 0xD5B0, set by 0x15A8A0) included. 0x176360 builds that ramp (`Display::gammaRamp`, 0x2D68D8) as `min(255, 2.2 · (Brightness + 1) · gain · Fade · (i / 255)^1.2)` for each channel, about twice as bright as linear. D3DDevice_SetGammaRamp (inlined at 0x17643F) copies it into the device. Apt draws at half intensity for that ramp to bring back up, and `MovieClip` draws the movies' colours as Apt does. Measured against the original, the loading screen's steady-state frames agree within 1% in mean brightness, and the title screen's rails within 3%.

## Drawing from the movies' own data

A movie's look and motion are data: its shapes and their texture pages, its sprites' timelines, its text fields. `ui::widgets::MovieClip` plays a movie's main timeline from that data and draws it through the painter. It places, moves, colours and removes clips frame by frame at the movie's rate, and draws between frames as the runtime moves Apt's clips. Apt neither loads nor runs the movie, and no ActionScript runs. What a script did is the scene's to do, as `MovieClip::loop` does for a frame that goes back to a label.

`apt::MovieData` reads the data where the front end keeps its containers loaded (`FrontEnd::Containers`, 0x36B8, which `FrontEnd::findMovie` searches). The container's load turns its tables' offsets into pointers and registers its texture pages, which then have physical addresses. Apt's data is different: it holds offsets from its start until Apt loads the movie into a level. That load makes them pointers, binds each shape to its geometry through the game's callback (0x112B00) and maps each textured mesh onto its page. Apt undoes it all when it releases the movie (0xFC610). `MovieData` reads either form:
- **Pointers:** words below Apt's data's address are offsets from it.
- **Geometry:** an unbound shape holds its own index. The geometry table keys it by that index in decimal, coded in base 40 as the game's resource names are (0xC0C00, `apt::geometryKey`).
- **Texture mapping:** an unmapped mesh maps onto its image. The image table, keyed by the image's index, gives the image's rectangle and page.

Text fields show the game's string for "$NAME" variables, in the game's font the movie's font stands for. The game maps the font name with `Game::fontNamed` (0x13CD0): "ITC Machine Std" is its first font, "Eurostile LT Std" its second.

What else `MovieClip` reads from the data:
- **Colours.** A shape's colours hold 0x80 for full, alpha included. Apt draws shapes and text at half intensity, which the gamma ramp doubles.
- **Mesh kinds.** A mesh's vertex count is its low 16 bits; the high 16 give its kind. Kind 0 is a triangle list. Kind 2 is hairlines, two vertices each, as the rulers in the common movie, drawn one canvas unit across.
- **Imports.** A movie imports characters from others: the common movie's art, FEAudio's sounds. Each import names a file, as "../FEAudio/FEAudio", whose last part is the movie, and the name the movie exports it by (`MovieData::imported`, `exported`; the movie's imports at 0x28, its exports at 0x30).
- **Sounds.** Frame command 6 starts a sound character (type 6). Its number goes to the game's StartSound, Apt's callback at gAptFuncs + 0x5C (`FrontEnd::playSound`, 0x11A610), which plays the sound named by that number.
- **Scripts.** A frame's script that only stops, plays or goes to a frame or a label (`MovieData::timelineScript`) runs as Flash runs it: a goto stops unless a Play follows it. Only the frame a goto reaches runs its script. Other scripts are the scene's to do: `MovieClip::onFrame` runs the scene's code when a clip reaches a frame, and the clips' controls (`play`, `stop`, `goTo`, `moveTo`) do what the scripts' gotoAndPlay and _x did, by the clip's path of instance names ("Main.ButtonSelector"). A clip a script has moved no longer takes the timeline's motion, as in Flash.
- **Masks.** A clip placed with a clip depth is a mask. It is not drawn, and what it would clip is drawn whole, as the painter cannot clip yet.

## Pages that run as the movie did

A scene for a page derives from `ui::PageScene`, a `WidgetScene`. `PageScenes` gives it each front end update while it is shown (`PageScene::frontEndUpdate`), after the front end has read the frame's press into `FrontEnd::Input`, as the movie's Update read `FEInputId`. The game's controller handling therefore stays the game's: the player's port and the start press. The scene is not modal, and Back does not close it. A movie's Update takes the press only while `FERelease` is 0.

When the level loads another movie, the page is let go, as the front end calls the movie's Release. A scene that plays out (`PageScene::release`) stays shown under what comes next until `playedOut()`. The original waited for the movie's closing before loading the next page (`FERelease` 2, then 1 once Main's last frame shows). Here the closing overlaps the next page's opening.

## The loading screen

`ui::menus::LoadingScene` stands in for `Loading_screen` at level 5. It is a `MovieClip` of loading_screen, the stage centred in the 4:3 area. The movie's script at frame 69 goes back to the "loop" label, and `MovieClip` runs it. It takes no input.

## PRESS START

`ui::menus::PressStartScene` stands in for `PressStart` at level 4, a `MovieClip` of pressstart: the BLACK logo, the legal text, the rulers and their backdrops from the common movie, and "PRESS START" under the selector. It does what the page's script did:
- **Prepare and PagePrepare.** Plays SNDOpen from its second frame. Sets `FECurrentFmv` to 2, `FELoopFmv` and `FEAllowAttractMode` to 1: the film behind the page, looped, and the attract mode.
- **Each update.** Keeps the selector on its button (LockSelectorPos).
- **Main's frame 124 (Flash's 125).** The opening has played. It plays the selector, gives the press its action and calls `ListenForPlayer(0)`, with which the game takes the next start press of any controller as the player's, then stops Main. On Xbox (`FEPlatform`), the action is the `StartBootCheckProfile` native; elsewhere it is the IntroCredits page.
- **Confirm.** Runs the action, unless a native call is still pending, and plays SNDSelect. Before the action is set, the movie plays its error sound, which this movie lacks.
- **Release.** Plays Main on into its closing. Main's frame 125 sends the selector to its closing and plays SNDClose.

The natives are called through `PageScripts::call`, which runs them through the game's own dispatcher (0x112F30) as the scripts' `FEFunctionTrigger` did.

## What a page's script did

A movie's script reaches the game in four ways ([apt.md](apt.md)). The scene does each directly:

| The script | The scene |
|---|---|
| A native, through `FEFunctionTrigger` | `PageScripts::call`, which runs the native the page group registered through the game's dispatcher (0x112F30) |
| An extern variable, as `FECurrentFmv` | Writes the field the page group bound, through `PageScripts` (the front end's variable tables) |
| A page change, `FETargetPage` and `FEChangePage` | `FrontEnd::open` |
| A function the front end calls on the movie, as `FmvHasFinished` | Watches the state the front end decides it from, as the film player's |

Text comes from the game's string table by the `$FE_…` names the movies show, through `i18n`, so that it follows the game's language.

## The menu scenes

`ui::menus::MenuScene` is the base of the menus that look alike: the title menu, the options pages and the selection pages. It draws what those movies share:
- **The rails:** the two vertical lines with tick marks at the sides of the 4:3 area, which reach the screen's edges on a wide TV, as the runtime already places them (`interface/`, `ui/animation/`).
- **The header:** the BLACK logo and the page's title.
- **The list:** rows of text at the menus' size, with the selector, a bar with end caps that reaches the rail, on the focused row. Rows can be dimmed and disabled.
- **The prompts:** SELECT, CONFIRM and BACK at the bottom, from the controller or keyboard in use, with the runtime's prompt artwork.
- **The opening and closing animations**, timed as the movies' are and following the INTERFACE options (animations on or off, and their speed).

A page derived from `MenuScene` lists its rows and says what each does. Pages that look different, such as PRESS START, the loading screen, the map and the virtual keyboard, derive from `WidgetScene` directly.

## The menus' art

The movies' bitmaps, such as the BLACK logo, are in texture pages inside the front end's containers. The container's load registers them, and `MovieClip` draws them through `Painter::texturedTriangle` with no copy. The pages and most other movies have no texture pages of their own: they import their artwork from the core and common movies. `MovieClip` follows the imports. The core movies' names differ from the imports': "../CorePS2/CorePS2" is the core movie the front end has loaded, corexbox on Xbox. That mapping comes with the first page that imports from it.

## Verification

Each page is compared with the movie it replaces. Screenshots of both are taken at the same moments, in headless gamescope driven by the virtual pad (`out/tools/test/pad-run.sh`). The comparison covers what the page does to the game (the variables and natives, and where it leads) as well as how it looks.
