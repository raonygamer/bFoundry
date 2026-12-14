# Native front end coverage

The names below are the Xbox movie keys from [the disc catalog](apt-movies.md). A movie may be present on disc even when the campaign skips it. Keep the game's routing, including the distinction between new and returning profiles. [Page registration and events](front-end-pages.md) describe how to extend a visit.

## Menu pages

| Movie | Screen | Native coverage |
| --- | --- | --- |
| PressStart | Start prompt and legal text | PressStartScene |
| blacktitlemenu, blacktitlemenu2 | Main menus for both profile states | TitleMenuScene |
| OperatorProfile | Name, rank and career totals | OperatorProfileScene |
| MissionModeSelect | Mission selection with scrolling map | MissionSelectScene |
| Difficulty | Difficulty, completion and rewards | DifficultyScene |
| ChooseDifficulty | Difficulty change warning | ChooseDifficultyScene |
| MissionModeSelect2 | Mission information and ratings | MissionReportScene |
| OptionsMenuXbox, PauseMenuOptionXbox | Options at title and in a mission | OptionsMenuScene |
| ControllerSetup, SoundSetupXbox, PictureSetupXbox, ProfileOptions | Setup groups and their nested settings | OptionPageScene |
| ControllerCustomXbox | Xbox layout editor | Native child of ControllerSetup |
| MemCardMessage | Storage prompt and choices | StorageScene |
| MemCardSlots | Profile slots | StorageScene |
| CreateBlackProfile | Operator name and save | StorageScene |
| VirtualKeyboard | Name entry, accents and symbols | VirtualKeyboardScene |
| PauseMenu | Pause actions and current objective | PauseMenuScene |
| PauseMenuObjectives | Objective status and hints | ObjectiveStatusScene |
| ConfirmWarning | Yes and No | ConfirmScene for native requests, Apt for movie requests |
| MissionFailed | Continue, restart and quit | MissionFailedScene |
| MissionComplete | Demo completion message | MissionCompleteScene |
| ResultsEasy, ResultsScreen | Mission results | MissionReportScene |
| Unlocks, UnlockWeapons | Rewards | MissionReportScene |

## Sequences and overlays

| Movie | Function | Native coverage |
| --- | --- | --- |
| LegalScreen, BootSequence | Initial screens | LegalScene, FilmScene |
| IntroCredits, BlackIntroSequence | Intro films and transitions | FilmScene |
| FMVPlayer, Credits | Front end film controls | FilmScene |
| Loading_screen | Loading animation | LoadingScene |
| LoadOverlayEasy, LoadOverlayHard, LoadOverlayBlack | Briefing, targets and hints | BriefingScene |
| ControllerDisconnected | Reconnection prompt | ControllerNoticeScene |
## Gameplay indicators and shared content

HitRing and SniperHUD remain in the game’s HUD. Neither is a front end screen.

Map supplies artwork to MissionModeSelect. Common, CommonXbox, Core, CoreXbox, FEAudio, PAudio and Empty supply shared content or movie slots. They have no independent navigation.
