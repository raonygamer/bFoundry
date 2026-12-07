# Debug overlay

F7 opens and closes the debug overlay, and Back (Escape) closes it too. It is a scene of the runtime's own (`src/ui/debug/DebugOverlay.cpp`), on the overlay layer (`SceneLayer::Overlay`), so the pages the front end pushes while it is open stay under it. It is modal while open: the game reads no input, the mouse shows, and its rows are focused by the pointer, selected by a click and scrolled by the wheel, or moved through with the keys or a controller.

It is drawn as the front end's menus are, smaller: a panel on the left in the curtains' dark teal, a rail of ruler ticks along its edge, rows in the menus' green, the focused one white under the menus' selector. Its text is the developer font, JetBrains Mono, drawn natively (see [ui-scenes.md](ui-scenes.md)), or the game's font where that is missing.

At its top, the page the front end shows, NATIVE where a runtime scene stands in for its movie, MOVIE where the game's movie shows, and the page asked for while a transition runs; and the film playing, by its number in the film table and its file name, with the player's state.

## FILMS

The front end's film player, while the front end runs (not in a mission):

- **STOP** stops the film (`FrontEndState::Film` 0).
- **SKIP** ends it, as a press does (`FilmPlayer::Skip`).
- **RESTART** starts the film started last again.
- **LOOP** turns looping on or off (`LoopFilm`). The update hands it to a film as it starts it (0x20EE8B), so it applies from the next film started.
- Then each film of the table (`black::FrontEnd::films`, 0x29D9C0), by number and name, the region's and language's parts left out: selecting one starts it. The state's update starts `Film` wherever it differs from the film it started last (`StartedFilm`, 0x20ED20); a film that is already started is stopped for a frame first. Film 2 is a menu background the update picks at random. The film playing is tagged PLAYING, the menus' backgrounds BACKGROUND.

## PAGES

- **NATIVE PAGES** turns the native pages on or off (`FrontEndPageRegistry::setBypassed`). Off, every movie loads as the game has it, for comparing a native page with its movie. It applies from the next page loaded.
- Then each movie of the containers the front end has loaded (`FrontEnd::Containers`) that it can show as its page. The shared movies, the sounds and the overlays (core, common, feaudio, loading_screen and the like) are left out. Selecting one asks the front end for it (`FrontEnd::open`), as a page's script does, and the front end runs the transition. The page shown is tagged SHOWN, a page with a native scene NATIVE. The containers are the ones the front end has now: FEMain's pages in the front end, InGameOn's and PseMenu's in the pause menu. The movies are named as the containers name them, in lower case.

Opening a page out of its order skips what the page before it would have set up, as the profile a page expects. It is a debugging aid: a page that needs that state may show it missing.
