# Debug overlay

F7 opens and closes the debug overlay, and Back (Escape) closes it too. It is a scene of the runtime's own (`src/ui/debug/DebugOverlay.cpp`), on the overlay layer (`SceneLayer::Overlay`), so the pages the front end pushes while it is open stay under it. It is modal while focused: the game reads no input, the mouse shows, and its rows are focused by the pointer, selected by a click and scrolled by the wheel, or moved through with the keys or a controller. A click outside its panel leaves it shown, dimmed, and gives the input back to the game (`Scene::setInteractive(false)`, not modal): the mouse turns the view again, and Escape pauses the game. F7 then focuses it again, and F7 while it is focused closes it.

It sounds as the front end's menus do, with the game's own sounds (`FrontEnd::playSound`): f_expand as it opens and f_colapse as it closes, f_scroll as the focus moves, f_map as a tab is chosen, and f_proceed where a row acts or f_cancel where it cannot. They play where the game's sound player is there (`FrontEnd::soundSystem`, which `playSound` reads unchecked).

It is drawn as the front end's menus are, smaller: a panel on the left in the curtains' dark teal, a rail of ruler ticks along its edge, rows in the menus' green, the focused one white under the menus' selector. Its text is the developer font, JetBrains Mono, drawn natively (see [ui-scenes.md](ui-scenes.md)), or the game's font where that is missing.

At its top, what the game is in: the front end, a mission (its name, level, stage and difficulty) or a load between them; the page the front end shows, NATIVE where a runtime scene stands in for its movie, MOVIE where the game's movie shows, and the page asked for while a transition runs; and the film playing, by its number in the film table and its file name, with the player's state.

Under them, a notice says why the last row could not act.

## MISSIONS

The tab it opens on.

- **DIFFICULTY** steps through EASY, NORMAL, HARD and BLACK OPS (`Game::Difficulty`, 0x2014C), for the next mission started.
- Then the campaign's eight missions, in the game's order (`Mission::levels`, 0x288648), by number and name, the one being played tagged PLAYING. Selecting one starts it from its first stage, whether it is unlocked or not, and closes the overlay, as Blackout Legacy's debug panel did: it sets the level, stage 1 and the byte StartNewMission sets (`Game::Level`, `Stage`, `NewMission`, 0x2020C to 0x2020E), then, in the front end, runs StartNewMission past its level 0 (`Mission::startNew`, 0x20DE00), which plays the level's opening film through the FMVPlayer page and then loads it; in a mission, runs the pause menu's RESTART (`Mission::restart`, 0x124190), which loads it at once. Not before PRESS START has taken a controller (`Input::map`), while the front end changes pages, or during a load. Starting one discards the run being played.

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
