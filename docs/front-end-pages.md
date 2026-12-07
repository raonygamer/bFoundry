# Front end pages

The runtime replaces the front end's movies with native scenes, one page at a time. A replaced page uses nothing of Apt: no movie data, no ActionScript, no scripting layer. It calls the game's natives directly as named `black::` functions, sets the front end's variables as named fields of its layout, and plays sounds by the game's own sound function. All addresses are in the USA `default.xbe`.

## The registry

`FrontEndPageRegistry` (`runtime().pages()`) holds a factory per movie name, case ignored, such as `PressStart` or `loading_screen`.

- **Load.** `aptLoadMovie` receives the level's path (`_level4`) in EAX and the movie's name pushed. Where the movie, its `_wide` suffix dropped, has a factory, the registry loads the game's empty movie in its place and pushes the scene the factory makes. A factory that makes none leaves the movie to load as before.
- **Prepare.** The empty movie has no `PagePrepare` to move `PageState` from 1 to 2 (`RunningPage`). For a page at level 4, the registry calls the scene's `prepare(frontEnd)` and sets the state itself.
- **Update.** In the front end's update (`FrontEndUpdate`), after the frame's press is in `FrontEnd::Input` and before the page runs, each shown scene gets `frontEndUpdate(frontEnd)`.
- **Release.** At `0x124487` (`mov eax, [ebp+0x388C]; cmp eax, 1`), with `Leaving` 1 the page has gone. The registry calls `release()`. A scene that plays out stays shown, and `Leaving` is held at 2 (`PlayingOut`) until its `playedOut()`, then set back to 1 so the front end loads the next page, as a movie's last frame did.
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

A page's movie runs at 33 ms a frame. `PageScene::movieMilliseconds` scales elapsed time by the interface's menu speed. The title screen's opening is boosted as `MenuTiming` boosts it: `elapsed × speed + 5 × min(elapsed, 50)`. With animations off, openings and closings run through at once, their sounds still playing.

## PRESS START

`PressStartScene`, in place of `PressStart` (FEMain.bin). Layer 1 is behaviour only: it draws nothing, so the front end's film shows through.

- **Prepare** (the movie's `PagePrepare`): the second film (`FrontEndState::Film` 2), looped (`LoopFilm` 1), and the attract mode (`FrontEnd::AllowAttractMode` 1). SNDOpen sounds 9 frames in.
- **Opening**: Main's frames up to 124, boosted.
- **Opened** (Main's frame 124): `ListenForPlayer("0")` (`0x11A7F0`). It sets `WaitingForStart`, and the game takes the next start press of any controller as the player's.
- **Start**: with Confirm in `FrontEnd::Input`, SNDSelect and `StartBootCheckProfile` (`0x113550`), the button's action on Xbox. Before the opening ends, the movie's Confirm plays SNDError, which its movie does not have, so nothing happens.
- **Release**: SNDClose, then Main's frames 125 to 131.

A native takes the front end's three parameters (`FrontEnd::Parameters`). The scene writes `"0"` into each, as the movie set them, while no script call is pending.

## The loading screen

`LoadingScene`, in place of `loading_screen` at level 5; see [ui-scenes.md](ui-scenes.md). Its bullet and glint are on the movie's first texture page. That page is the game's, not Apt's: the front end loads Loading.bin whole into its containers (`fixes/ContainerLayout.hpp`), with the pages already its Direct3D textures, and its LoadTexture callback (`0x112B60`) only hands Apt an image's page. The scene asks the game's own lookup, `FrontEnd::findMovie` (`0x114280`, stdcall, the name in EAX), for the game's own name for the movie, `"Loading_screen"` (`0x28E61C`), and takes the page from what it returns.

## Without Apt

Hooking `aptLoadMovie` to load the empty movie in a page's place is accepted while some pages are still movies. Once every page is native, Apt is not started at all, and the scenes hold the page control and the film player themselves.
