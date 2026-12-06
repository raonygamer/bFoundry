# BLACK and Apt

This document maps where BLACK's own code meets EA's Apt, the Flash player that plays the front end, the pause and loading screens, the sniper scope and the hit ring. All addresses are in the USA `default.xbe`. [apt-movies.md](apt-movies.md) lists the movies themselves and what each one's ActionScript does with the game.

Each function or variable named in `black` (`include/foundry/black/Black.hpp`) is given by that name below. The others are given by address.

Apt's names come from Castaway's DWARF data (`dwarf/split/dev/Tsc5/src/target/external/apt/`, `game_unity.cpp`).

## Apt itself

- **Version:** Apt-0.19.02, built Fri Apr 8 14:47:02 2005. `AptGetVersion` returns it; the text is at 0x2942E4.
- **Core:** 0xE1A00–0x112600. This covers the action interpreter, values, strings, loading, display and advance.
- **Object model:** about 0x18080–0x1F800. Two places in that range are not Apt's:
  - 0x17F00–0x18010 are the game's movie-slot helpers.
  - 0x19F20 is a shared-pointer release that the game also calls.

The game's side of the boundary starts at about 0x112600.

## Lifecycle

| When | Code | What |
|---|---|---|
| Front-end start | `FrontEnd::startApt` 0x121FC0 | Calls 0x115CE0. Then `installAptFuncs` (0x121CB0) fills `gAptFuncs`. Then `AptAllocatorInitialize(0x8000, 0x2000, 0x8000, 0x2000)`. Then `AptInitialize`, which copies the 0x3C-byte `AptInitParmsT` to 0x2AEA3C and keeps `&gAptFuncs` at 0x2F4304. |
| Each update | 0x124625 | `AptAdvance(ms)`. |
| Each render | `FrontEnd::draw` 0x121E60 | `AptDisplay` at 0x121EC1, inside the game's Draw2D begin/end. Each game state's render calls it. |
| Level unload | 0x122280 | `AptCallFunction("Destruct")` on the level's target, then `AptAdvance(0)`, then `aptLoadMovie("Empty")` into the level. |
| Front-end stop | `FrontEnd::stopApt` 0x122210 | Clears the four extern-variable tables at FE+0x13A8 (stride 0x8C4, each with 0x1146F0), then `AptShutdown(0)`, then a tail jump to `AptAllocatorShutdown`. |

Movies are loaded into levels (`_level%d`; the target of level n is FE+0x38BF+n×10) by `aptLoadMovie` (0x110760), which has 21 callers.

The movies come from the game's asset database, under "Flash" (0x2901DC) and "Flash_Loc" (0x28FA70). They are not files on the disc.

On a widescreen TV (the byte at Display+0xC), `FrontEnd::findMovie` first tries "%s_wide" (0x293270) (code at 0x122421–0x12244F).

## The callbacks: `gAptFuncs` (0x562B58)

`foundry::apt::UserFunctions` is Castaway's `AptUserFunctions` without its last field (`pfnCustomSavedInputHandler`): 42 entries, 0xA8 bytes. `installAptFuncs` (0x121CB0) fills it in.

| Off | Callback | BLACK's | Note |
|---|---|---|---|
| 0x00 | MemAlloc | 0x114260 | Allocates from FE+0xE98 |
| 0x04 | MemFree | 0x114240 | |
| 0x08 | MemFreeSize | 0x114220 | |
| 0x0C | AssertFail | 0x112C50 | |
| 0x10 | SetBackgroundColour | 0x115610 | |
| 0x14 | DebugPrint | 0x112C40 | |
| 0x18 | DebugAddSavedInput | 0x112C30 | |
| 0x1C | DebugSetScreenGrabPending | 0x112C20 | |
| 0x20 | LoadAnimation | 0x121C30 | `FrontEnd::findMovie`, then `AptCompleteAnimationAsyncLoad` |
| 0x24 | FreeAnimation | 0x112C10 | |
| 0x28 | FreeConstantTable | 0x112C00 | |
| 0x2C | LoadAnimationCompleted | 0x112BD0 | |
| 0x30 | Command | 0x112BC0 | Returns at once |
| 0x34 | LoadVariables | 0x112BB0 | |
| 0x38 | LoadVariablesNULL | 0x112BA0 | |
| 0x3C | SetExternVariable | 0x114050 | The extern-variable bridge, below |
| 0x40 | GetExternVariable | 0x11EC50 | The extern-variable bridge, below |
| 0x44 | SendVariables | 0x112B90 | |
| 0x48 | AllocateString | 0x118A20 | |
| 0x4C | DeallocateString | 0x114030 | |
| 0x50 | DrawString | 0x121BC0 | The front end's text |
| 0x54 | LoadSound | 0x113DE0 | |
| 0x58 | FreeSound | 0x112A20 | |
| 0x5C | StartSound | 0x11A610 | |
| 0x60 | StartSoundStream | 0x112A10 | |
| 0x64 | LoadTexture | 0x112B60 | |
| 0x68 | FreeTexture | 0x112B50 | |
| 0x6C | BindTexture | 0x113EF0 | |
| 0x70 | LoadRenderingUnit | 0x112B00 | |
| 0x74 | FreeRenderingUnit | 0x112AF0 | |
| 0x78 | SetVertexMatrix | 0x113E70 | |
| 0x7C | SetColourTransform | 0x118990 | |
| 0x80 | DrawRenderingUnit | 0x121B50 | Into the game's 2D batch |
| 0x84 | CustomControlRender | 0x112AE0 | |
| 0x88 | CustomControlUpdate | 0x112AD0 | |
| 0x8C | PointHitTest | 0x112AC0 | |
| 0x90 | GetRealTimeClock | 0x112AB0 | |
| 0x94 | GetBytesTotal | 0x112AA0 | |
| 0x98 | GetBytesLoaded | 0x112A90 | |
| 0x9C | UninitializedVarAccess | 0x112A50 | |
| 0xA0 | GetStageHeight | 0x112A40 | Returns the float at 0x295CBC |
| 0xA4 | GetStageWidth | 0x112A30 | Returns the float at 0x295CBC |

Everything that draws (textures, rendering units, matrices, colour transforms and strings) goes through these callbacks. They are where a native UI would take over the drawing, without Apt's movies changing.

## From ActionScript to the game

### Natives

ActionScript does not call natives directly. A movie sets `externObject.FEFunctionTrigger = 1`, `FEFunctionName` and `FEFunctionParam1` to `FEFunctionParam3`. These are extern variables the front end binds to its own fields at 0x114A10:

| Field | Variable | What |
|---|---|---|
| FE+0x4 | | The natives: 0x6E entries of (name hash, function) |
| FE+0x374 | FEFunctionTrigger | 1 while a call waits |
| FE+0x378 | FEFunctionName | 32 characters |
| FE+0x398, +0x3D4, +0x410 | FEFunctionParam1 to 3 | 60 characters each; the setter writes at most 31 |

The front end (`[0x2D199C]`, null in a mission) runs the call in its update, after `AptAdvance`: 0x112F30, called at 0x12465C and 0x1246CA with ESI = FE+4. Where the trigger is 1, it hashes the name with the game's name hash (0xBF2A0, `game::nameHash`), calls the matching function as cdecl `fn(FE+0x398)`, and clears the trigger, the name and the parameters. An unregistered name is cleared without a call. One call runs per update.

`FrontEnd::registerNative` (0x112FC0) takes the name in ECX and the function pushed. There are 77 registrations, made by the enter of a page group or of the front-end state. The memcard group's enter (0x120A70) writes its own into the table without it (MemcardSelectOption, StartAutosaveSelect, StartAutosaveSettings, StartAutosaveChallenge, StartAutosaveProfile, StartBootCheckProfile, StartSaveProfile, StartLoadProfile, StartNewProfile, FE_KeyBoardDone, FE_UpdateCursor, FE_UpdateString), and its leave (0x116440) clears them.

| Registered by | Natives |
|---|---|
| 0x114D00 | TriggerFMVDone 0x112650 |
| 0x114DE0 | FESetLanguage 0x114D20 |
| 0x117590 | ChangeDifficulty 0x113720, SelectDifficulty 0x113710, LeaveDifficultyMenu 0x1136D0 |
| 0x119850 | SetupRankingLadder 0x112720 |
| 0x119AB0 | ChangePictureOutputType 0x119A10, SetGammaLevel 0x119970 |
| 0x11A120 | ToggleInvertLook 0x119F50, ToggleCrouchOnOff 0x119EC0, ToggleVibration 0x119DD0, SetSfxValue 0x11A080, SetMusicValue 0x119FE0 |
| 0x11A310 | Set480p 0x118410, Unset480p 0x1183E0, Start480pTest 0x11A2C0, Unset480pAndFinish 0x118390, Set60Hz 0x118370, Unset60Hz 0x118340, Start60HzTest 0x11A280, SucceedTest 0x1139C0, SucceedTestAndFinish 0x113970, DebugGoToTitleMenu 0x112860 |
| 0x11A820 | ListenForPlayer 0x11A7F0 |
| 0x11AD50 | FEKillBookSelect 0x11AD00 |
| 0x11C0A0 | FESetupRewardScreen 0x11C0A0 |
| 0x11CA90 | SetupOperatorProfileStrings 0x11C480 |
| 0x11DEC0 | ChangeSoundOutputType 0x11DDA0, SetSfxValue 0x11DCF0, SetMusicValue 0x11DC40, ChangeSoundtrack 0x11B0D0, ChangePlayMode 0x11AFE0 |
| 0x11F120 | SetupResults 0x11F120 |
| 0x1204D0 | ToggleInvertLook 0x119D60, ToggleCrouchOnOff 0x119CF0, ToggleVibration 0x119C00, SetControllerTypeToCustom 0x11E210, ChangeControllerType 0x11E120, ChangeButtonAction 0x120390, ConfirmCustom 0x113740, LaunchCustom 0x11E110, RevertControllerConfig 0x120370 |
| 0x122690 | SetupConfirmWarning 0x11A660 |
| 0x1232D0 | SetupObjectives 0x11ED00, CloseObjectivesScreen 0x1231F0 |
| 0x123660 | RestartChallenge 0x1235C0, SetupChallengeResultsSucceeded 0x11D270, SetupChallengeResultsFailed 0x11D130 |
| 0x1237E0 | ChallengeLevelSelect 0x11EA00, SelectChallengeHeadCount 0x11D8B0, SelectChallengeGunRun 0x11D740, SelectChallengeKillingTime 0x11D4F0, StartChallenge 0x1237E0 |
| 0x124710 | DemoMode_StartDemo 0x1132E0, DemoMode_QuitDemo 0x1246E0, DemoMode_PostTitleScreen 0x1132A0 |
| 0x124810 | RestartMission 0x124190, ContinueMission 0x1240D0, QuitFromMissionFailed 0x124750 |
| 0x124920 | SetCurrentObjectives 0x11E280, ClosePauseMenu 0x1234B0, RestartLevel 0x124250, QuitLevel 0x124850, ChangeObjectiveHint 0x11B730 |
| 0x124F30 | LevelSelect 0x11B890, MissionModeSelect_StartLevel 0x124CF0, UpdateDificulty 0x11B7F0, SelectedDifficulty 0x124F00, DifficultyBack 0x1138F0 |
| `FrontEndState::enter` 0x20F280 | StartGame 0x20DE00, StartMainMenu 0x1F8EE0, SkipIntroCredits 0x1F8E70, StartMainMenuSkip 0x1F8F00, StartVideo 0x1F8C10, StartVideoPage 0x1F8DB0, StartNewMission 0x20DEF0 |

Two groups register their own ToggleInvertLook, ToggleCrouchOnOff, ToggleVibration, SetSfxValue and SetMusicValue: the options pages register one set and the in-game pages the other.

### Extern variables

ActionScript reads and writes `FE…` and `HUD…` variables through GetExternVariable and SetExternVariable. The prefix "HUD" (0x2901EC) goes to the HUD; the two-character prefix at 0x293254 goes to the front end's table.

The callbacks pick one of the front end's tables by the name's prefix, compared without case (`_strnicmp`, 0xA32DA), then look the name's hash up in it (0x17F00):

| Prefix | Table | Hashed |
|---|---|---|
| `HUD` | FE+0x1C6C (1) | The name after `HUD` |
| `FE` | FE+0x2530 (2) | The whole name |
| Others | FE+0x13A8 (0) | The whole name |

Each table is 4 bytes, then 0x70 entries of 0x14 bytes: type (1 int, 2 float, 5 text of 32 characters), pointer to the bound value, name hash (0xFFFFFFFF where free), bindings, and a count of reads and writes. `FrontEnd::bindVariable` (0x1146A0) binds an int and 0x114560 a text, with the table in EDI and the hash in ESI. A group binds its variables on enter and clears them on leave. SetExternVariable (0x114050) gets the value as text: `atoi` for an int, `atof` for a float, and at most 31 characters for a text; it reads through a null pointer for a name no group has bound.

`ui::PageScripts` reads and writes these tables and calls natives through the trigger as a movie does; see [ui-scenes.md](ui-scenes.md).

The names the game's code holds:

> FEAllowAttractMode FEAttractTarget FEAttractTimeout FEChangePage FEControllerType FECurrentFmv FECurrentLevelId FECurrentRewardType FEDiffMode FEDifficulty FEDifficultyHard FEDuplicateControlsExist FEFunctionName FEFunctionTrigger FEGammaLevel FEInputId FEInvertLookFlag FELanguage FELoadingPauseMenus FELoopFmv FEMusicVolume FENextRewardType FEPictureOutputType FEPlatform FERelease FESFXVolume FESoundOutputType FETargetPage FETerritory FEToggleCrouchFlag FEUnboundControlsExist FEVibration FEVideoMode FEZoomLevel

`FE_…` names (182 of them) are string-table IDs that the game resolves into the text it hands to the movies. They are not variables. Examples are `FE_MISSIONNAME`, the `FE_MC…` memory-card messages, `FE_DIFFICULTYDESC_…` and `FE_PressStart`.

## From the game to ActionScript

| Call | Methods and paths |
|---|---|
| `AptCallFunction` | ClearConflicts, HideLoadingMessage, Destruct, Prepare, Main._totalframes |
| `AptCallFunctionWithValues` (front end) | UpdateCursorCallBack, SetObjectiveAppearance, SetConflict |
| `AptCallFunctionWithValues` (in mission) | sniper_SetMinZoom (the `sniperhud` movie). Also SetFireRateMode, aptCallReload, SetReticuleType and HealthPacks, which no movie on the disc defines. |
| `AptSetVariable` | `%s._visible` (0 or 1), ControllerDisconnected, LoadOverlayBlack. The HUD sets its variables from 0x13BC74–0x13C019, 0x207B1B and 0x207D01. |
| `aptGetVariable` (0x101720) | Main._currentframe, `%s._visible`, `%s.%s` |

In a mission, Apt plays only the sniper scope (`sniperhud`), the hit ring (`hitring`), and the pause, mission-failed, mission-complete, loading and controller-disconnected screens. `HUDList::draw` draws the HUD itself. The game's in-mission calls to SetFireRateMode, aptCallReload, SetReticuleType and HealthPacks name methods that no movie on the disc defines; Apt ignores a call to an undefined method, so they do nothing.

Other Apt entry points the game calls:

| Address | Called from | What |
|---|---|---|
| 0xE1A00 | 0x25A27 | Called once at game start |
| 0xE4420 | 0x121EB1 | Called in `FrontEnd::draw`, before `AptDisplay` |
| 0xE5880 | | Allocator free |
| 0xE8630 / 0xE86E0 / 0xE87B0 | | AptValue free-list allocators (0x2F42F4, 0x2F42F8, 0x2F42FC) |
| `AptString::Create` | | |
| 0x10AD90 | 0x12446D | Called with "Empty" |
| 0x1A560 | | Object model |

## Pages, groups and states

The game's state objects and the front end's page groups are small vtable objects owned by the game object (`Game::current`, 0x2D45F0).

- **Game states** have 9 slots: [0] enter, [1] update, [2] render, [3] leave. The front end runs in `FrontEndState` (vtable 0x295314, at Game+0x20220):
  - Its enter registers the natives listed under `FrontEndState::enter` above, then calls slot 1 of its 14 groups (0x20F470–0x20F4EB), which sit at +0x0C…+0x40.
  - Its update (0x20ECF0) calls slot 2 of the groups that update.
  - Its leave is 0x20CFC0 (also 0x20D12C).
- **Page groups** gather the natives and bindings of a feature (difficulty, options, controller, challenge, demo and so on), not of one page. They have 5 slots: [0] 0x1128B0 (empty), [1] enter (registers natives and binds variables), [2] update (0x1128A0 by default, empty), [3] leave (clears its bindings), [4] 0x112890 (empty).
- Group vtables: 0x295148, 15C, 180, 194, 1A8, 1BC, 1D0, 1E4, 1F8, 20C, 220, 240, 254, 2E0, 300, 35C, 370, 3AC, 3CC, 3E0. The game object's constructor (0x20210) and `FrontEndState`'s (0x202C0) install them.
- Game-object slots:

  | Slot | Holds |
  |---|---|
  | Game+0x20210 | State, vtable 0x295298 |
  | Game+0x2021C | Language group, 0x29535C |
  | Game+0x20F78 | In-mission object, 0x295338 |
  | Game+0x20F90 | In-mission object, 0x295268 |
  | Game+0x20FA0 | In-mission object, 0x2952BC |
  | Game+0x20FD8 | In-mission object, 0x295388 |
  | Game+0x21028 | In-mission object, 0x2953C0 |
  | Game+0x21030 | Pause group, 0x295220 |
  | Game+0x21034 | In-mission object, 0x2951A8 |
  | Game+0x21038 | Objectives, 0x2953E0 |
  | Game+0x2103C | In-mission object, 0x2952F4 |
  | Game+0x21048 | Mission failed, 0x2953AC |
  | Game+0x2104C | In-mission object, 0x29528C |
  | Game+0x21058 | In-mission object, 0x295234 |
  | Game+0x210A0 | Loading, 0x2951F8 |

## Navigation

- **Target page:** the name of the page to show next is written at FE+0x3820 (`TargetPage`).
- **Showing it:**
  - Setting FE+0x3884 shows it with a transition.
  - Setting FE+0x388C means no page is shown.
- **The current page** is at FE+0x3840 (`Page`). `FrontEnd::rememberPage` (0x112CA0) copies it to FE+0x3860 (the previous page).
- **ActionScript** does most of the navigation, through `FETargetPage` and `FEChangePage`.
- **Pages the game's own code navigates to:** MainMenu, OptionsMenuXbox, BlackTitleMenu2, memcardslots, VirtualKeyboard, memcardmessage, Empty, FMVPlayer, BlackIntroSequence and Unlocks.
