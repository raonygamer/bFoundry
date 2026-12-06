# BLACK's Apt movies

Every movie on the disc, in `export/frontend/`, and what its ActionScript does with the game. Made by `out/tools/apt/movies_md.py` from the USA disc. See [apt.md](apt.md) for the game's side.

## Common to the pages

Each page movie defines `Prepare`, `Update`, `Release` and `Destruct`, which the front end calls, and its own `PagePrepare`, `PageRelease` and `PageDestruct`, which those call.

It reaches the game through `_level0.externObject`, the extern variables that `pfnSetExternVariable` and `pfnGetExternVariable` carry:

- **Natives.** `TriggerGamecode(name)` to `TriggerGamecode3(name, a, b, c)` set `FEFunctionTrigger = 1`, `FEFunctionName` and `FEFunctionParam1` to `FEFunctionParam3`. The game runs the native registered under that name (`FrontEnd::registerNative`, or the memcard group's enter at 0x120A70, which writes its own into the same table).
- **Navigation.** A page sets `FETargetPage` to the next page's name and `FEChangePage = 1`.
- **Release.** `FERelease` is 1 while the page runs and 2 once it is released.
- **Input.** Each reads `FEInputId`.

The shared classes (`BkMenuButton`, `BkMenuList` and their kin) come with each movie as init actions. A button names a page to go to (`actionSelectPage`) or a native to run (`actionSelectGameCode`). A list names the page back (`SetPageBack`) or the native back (`mActionBackGameCode`). An option control names the native it runs when moved (`SetMoveFunction`, `SetGameFunction`). The confirm dialog takes `FEConfirmYesGameCode` and `FEConfirmNoPage`.

Text fields show string-table entries by name: `$FE_…`.

## Gaps

- Natives the movies ask for that the game does not have: `Shake`.
- Pages the movies name that have no movie on the Xbox disc: `ControllerCustomPS2`, `OptionsMenu`, `PauseMenuOption`. Most are the PlayStation 2 versions, which the Xbox pages choose between by `FEPlatform`.

## Movies

| File | Movies |
|---|---|
| `Core.bin` | empty, core, corexbox |
| `Common.bin` | common, commonxbox |
| `FEMain.bin` | legalscreen, bootsequence, blackintrosequence, blacktitlemenu, blacktitlemenu2, choosedifficulty, controllersetup, introcredits, missionmodeselect, difficulty, missionmodeselect2, resultseasy, resultsscreen, operatorprofile, memcardmessage, memcardslots, createblackprofile, profileoptions, fmvplayer, credits, map, virtualkeyboard, unlocks, unlockweapons, feaudio, pressstart, controllercustomxbox, optionsmenuxbox, soundsetupxbox, picturesetupxbox |
| `InGameOn.bin` | pausemenu, missionfailed, confirmwarning, missioncomplete, feaudio, paudio |
| `PseMenu.bin` | pausemenuobjectives, pausemenuoptionxbox |
| `Loading.bin` | loading_screen, loadoverlayblack, loadoverlayhard, loadoverlayeasy |
| `cntrdisc.bin` | controllerdisconnected |
| `Ring.bin` | hitring |
| `WpnScope.bin` | sniperhud |

### empty (`Core.bin`)

No ActionScript of its own: art, sounds or shared classes.

### core (`Core.bin`)

No ActionScript of its own: art, sounds or shared classes.

### corexbox (`Core.bin`)

- Text: `$FE_BACK`, `$FE_CONFIRM`, `$FE_SELECT`

### common (`Common.bin`)

No ActionScript of its own: art, sounds or shared classes.

### commonxbox (`Common.bin`)

No ActionScript of its own: art, sounds or shared classes.

### legalscreen (`FEMain.bin`)

- Pages: `FETargetPage: BootSequence`

### bootsequence (`FEMain.bin`)

- Natives: `actionSelectGameCode: DebugGoToTitleMenu`
- Pages: `FETargetPage: PressStart`
- Sets: `FECurrentFmv = 1`, `FELoopFmv = 0`
- Its functions: `FmvHasFinished`

### blackintrosequence (`FEMain.bin`)

- Natives: `StartMainMenu`, `StartMainMenuSkip`
- Sets: `FECurrentFmv = 4`, `FELoopFmv = 0`
- Its functions: `FmvHasFinished`, `GotoMainMenu`, `StartMainMenuSkip`

### blacktitlemenu (`FEMain.bin`)

- Natives: `StartVideoPage('22', 'ChallengeModeOverview')`, `StartVideoPage('4', 'MissionModeSelect')`
- Pages: `actionSelectPage: MissionModeSelect`, `actionSelectPage: OperatorProfile`, `actionSelectPage: OptionsMenu`, `actionSelectPage: OptionsMenuXbox`
- Sets: `FEAllowAttractMode = 1`, `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `ChallengeMode`, `MissionMode`
- Text: `$FE_CONTINUEMISSION`, `$FE_OPERATORPROFILE`, `$FE_OPTIONS`

### blacktitlemenu2 (`FEMain.bin`)

- Natives: `StartNewMission`, `StartVideoPage('4', 'MissionModeSelect')`
- Pages: `actionSelectPage: Difficulty`, `actionSelectPage: OptionsMenu`, `actionSelectPage: OptionsMenuXbox`
- Sets: `FEAllowAttractMode = 1`, `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `MissionMode`, `StartNewMissionSelected`
- Text: `$FE_OPTIONS`, `$FE_STARTMISSION`

### choosedifficulty (`FEMain.bin`)

- Natives: `LeaveDifficultyMenu`, `SetMoveFunction: ChangeDifficulty`
- Reads: `FEDifficulty`
- Its functions: `ConfirmDifficulty`, `HidePopupAndContinue`, `HidePopupAndRevert`, `SetDifficultyPoint`
- Text: `$FE_DIFFICULTY`, `$FE_DIFFICULTYWARNING`, `$FE_HARD`, `$FE_NO`, `$FE_NORMAL`, `$FE_YES`

### controllersetup (`FEMain.bin`)

- Natives: `SetMoveFunction: ToggleCrouchOnOff`, `SetMoveFunction: ToggleInvertLook`, `SetMoveFunction: ToggleVibration`
- Pages: `SetPageBack(OptionsMenu)`, `SetPageBack(OptionsMenuXbox)`, `actionSelectPage: ControllerCustomPS2`, `actionSelectPage: ControllerCustomXbox`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Text: `$FE_CONTROLLERSETUP`, `$FE_INVERTLOOK`, `$FE_MANUALLYCONFIGURE`, `$FE_OFF`, `$FE_ON`, `$FE_TOGGLECROUCH`, `$FE_VIBRATION`

### introcredits (`FEMain.bin`)

- Natives: `actionSelectGameCode: SkipIntroCredits`
- Pages: `FETargetPage: BlackIntroSequence`
- Sets: `FECurrentFmv = 6`, `FELoopFmv = 0`
- Its functions: `FmvHasFinished`

### missionmodeselect (`FEMain.bin`)

- Natives: `SetMoveFunction: LevelSelect`
- Pages: `SetPageBack(blacktitlemenu)`, `actionSelectPage: Difficulty`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Reads: `FELevelUnlocked1`, `FELevelUnlocked2`, `FELevelUnlocked3`, `FELevelUnlocked4`, `FELevelUnlocked5`, `FELevelUnlocked6`, `FELevelUnlocked7`, `FELevelUnlocked8`
- Its functions: `ChangePage`, `ClearPage`, `SelectMapPage1`, `SelectMapPage2`, `SelectMapPage3`, `SelectMapPage4`, `SelectMapPage5`, `SelectMapPage6`, `SelectMapPage7`, `SelectMapPage8`, `SetupLinks`
- Text: `$FE_MISSIONMODESELECTSTATUSSCREEN`, `&FE_LEVEL_AND_RATING`

### difficulty (`FEMain.bin`)

- Natives: `SelectedDifficulty(r1)`, `UpdateDificulty(r1)`, `mActionBackGameCode: DifficultyBack`
- Reads: `FEDifficulty`
- Its functions: `SelectedDifficulty`, `SelectedDifficulty0`, `SelectedDifficulty1`, `SelectedDifficulty2`, `SelectedDifficulty3`, `SetDifficultyPoint`, `UpdateDifficulty`, `UpdateDifficulty0`, `UpdateDifficulty1`, `UpdateDifficulty2`, `UpdateDifficulty3`
- Text: `$FE_BLACKOPS`, `$FE_DIFFICULTYSELECT`, `$FE_EASY`, `$FE_HARD`, `$FE_NORMAL`, `&FE_DIFFICULTYDESC`

### missionmodeselect2 (`FEMain.bin`)

- Natives: `SetupResults`, `actionSelectGameCode: StartGame`
- Pages: `SetPageBack(Difficulty)`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `GotArmamentObjective`, `GotReconObjective`
- Text: `$FE_ARMAMENTOBJECTIVE`, `$FE_BLACKMAILOBJECTIVES`, `$FE_ENEMYCOUNT`, `$FE_INTELOBJECTIVES`, `$FE_LEVELRATING`, `$FE_MISSIONINFO`, `$FE_MISSIONTIME`, `$FE_RECONOBJECTIVE`, `$FE_SECONDARYOBJECTIVES`, `&FE_ARMAMENTRATING`, `&FE_BLACKMAILSCORE`, `&FE_BODYCOUNT`, `&FE_CURRENTDIFFICULTY`, `&FE_INTELSCORE`, `&FE_MISSIONTIME`, `&FE_OVERALLRATING`, `&FE_RECONRATING`, `&FE_RESULTSLEVELNAME`, `&FE_SECONDARYSCORE`

### resultseasy (`FEMain.bin`)

- Natives: `FEFunctionName: StartAutosaveProfile`, `SetupResults('current')`
- Pages: `FETargetPage: UnlockWeapons`, `FETargetPage: Unlocks`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Reads: `FENextRewardType`
- Its functions: `ExitThePage`, `GotArmamentObjective`, `GotReconObjective`, `SetObjectiveAppearance`
- Text: `$FE_ARMAMENTOBJECTIVE`, `$FE_BLACKMAILOBJECTIVES`, `$FE_ENEMYCOUNT`, `$FE_INTELOBJECTIVES`, `$FE_MISSIONTIME`, `$FE_OBJECTIVESTARGET`, `$FE_OBJECTIVESTOTAL`, `$FE_RECONOBJECTIVE`, `$FE_SECONDARYOBJECTIVES`, `&FE_ARMAMENTRATING`, `&FE_BLACKMAILSCORE`, `&FE_BODYCOUNT`, `&FE_CURRENTDIFFICULTY`, `&FE_INTELSCORE`, `&FE_MISSIONSTATUS`, `&FE_MISSIONTIME`, `&FE_OBJECTIVESTARGETTOTAL`, `&FE_OBJECTIVESTOTAL`, `&FE_RECONRATING`, `&FE_RESULTSLEVELNAME`, `&FE_SECONDARYSCORE`

### resultsscreen (`FEMain.bin`)

- Natives: `FEFunctionName: StartAutosaveProfile`, `SetupResults('current')`
- Pages: `FETargetPage: UnlockWeapons`, `FETargetPage: Unlocks`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Reads: `FENextRewardType`
- Its functions: `ExitThePage`, `GotArmamentObjective`, `GotReconObjective`, `SetObjectiveAppearance`
- Text: `$FE_ARMAMENTOBJECTIVE`, `$FE_BLACKMAILOBJECTIVES`, `$FE_ENEMYCOUNT`, `$FE_INTELOBJECTIVES`, `$FE_MISSIONTIME`, `$FE_OBJECTIVESTARGET`, `$FE_OBJECTIVESTOTAL`, `$FE_RECONOBJECTIVE`, `$FE_SECONDARYOBJECTIVES`, `&FE_ARMAMENTRATING`, `&FE_BLACKMAILSCORE`, `&FE_BODYCOUNT`, `&FE_CURRENTDIFFICULTY`, `&FE_INTELSCORE`, `&FE_MISSIONSTATUS`, `&FE_MISSIONTIME`, `&FE_OBJECTIVESTARGETTOTAL`, `&FE_OBJECTIVESTOTAL`, `&FE_RECONRATING`, `&FE_RESULTSLEVELNAME`, `&FE_SECONDARYSCORE`

### operatorprofile (`FEMain.bin`)

- Natives: `SetupOperatorProfileStrings`
- Pages: `SetPageBack(blacktitlemenu)`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Text: `$FE_CURRENTRANK`, `$FE_OPERATORPROFILE`, `$FE_TOTALBULLETSFIRED`, `$FE_TOTALENEMYCOUNT`, `$FE_TOTALGAMECOMPLETION`, `$FE_TOTALGAMETIME`, `$FE_TOTALHEADSHOTS`, `$FE_WEAPONOFCHOICE`, `&FE_COMPLETIONRESULTS`, `&FE_GAMETIMERESULTS`, `&FE_HEADSHOTSRESULTS`, `&FE_PLAYERNAME`, `&FE_RANK`, `&FE_TOTALBULLETSFIREDRESULTS`, `&FE_TOTALENEMYCOUNTRESULTS`, `&FE_WEAPONOFCHOICERESULTS`

### memcardmessage (`FEMain.bin`)

- Natives: `MemcardSelectOption`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `InitMessageBoxCommon`, `SelectOption1`, `SelectOption2`, `SelectOption3`
- Text: `&FE_MEMCARDMESSAGE`, `&FE_MEMCARDOPTION1`, `&FE_MEMCARDOPTION2`, `&FE_MEMCARDOPTION3`

### memcardslots (`FEMain.bin`)

- Natives: `MemcardSelectOption`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `SelectBack`, `SelectSlot1`, `SelectSlot2`, `SelectSlot3`
- Text: `&FE_MEMCARDMESSAGE`, `&FE_MEMCARDOPTION1`, `&FE_MEMCARDOPTION2`, `&FE_MEMCARDOPTION3`

### createblackprofile (`FEMain.bin`)

- Natives: `MemcardSelectOption`
- Its functions: `SelectBack`, `SelectContinue`
- Text: `$FE_CREATEBLACKPROFILE`, `$FE_OPERATORNAME`, `$FE_PRESSXTOSAVE`, `&FE_NAMEENTRY`

### profileoptions (`FEMain.bin`)

- Natives: `SetMoveFunction: StartAutosaveSelect`, `StartLoadProfile`, `StartNewProfile`, `StartSaveProfile`
- Pages: `SetPageBack(OptionsMenu)`, `SetPageBack(OptionsMenuXbox)`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `SelectLoad`, `SelectNew`, `SelectSave`
- Text: `$FE_AUTOSAVE`, `$FE_LOAD`, `$FE_NEW`, `$FE_OFF`, `$FE_ON`, `$FE_PLAYERPROFILE`, `$FE_SAVE`

### fmvplayer (`FEMain.bin`)

- Natives: `TriggerFMVDone(1)`, `actionSelectGameCode: TriggerFMVDone`
- Its functions: `FmvHasFinished`

### credits (`FEMain.bin`)

- Pages: `FETargetPage: OptionsMenu`, `actionSelectPage: OptionsMenu`, `actionSelectPage: OptionsMenuXbox`
- Sets: `FECurrentFmv = 21`, `FELoopFmv = 0`
- Its functions: `FmvHasFinished`

### map (`FEMain.bin`)

No ActionScript of its own: art, sounds or shared classes.

### virtualkeyboard (`FEMain.bin`)

- Natives: `FE_KeyBoardDone(FINALRESULTSTRING)`, `FE_UpdateCursor(FINALRESULTSTRING.substring(0, stringIndex), resultFontSize)`, `FE_UpdateString(FINALRESULTSTRING.substring(0, stringIndex), resultFontSize, FINALRESULTSTRING)`, `MemcardSelectOption`
- Binds: `$FE_BACK`, `$FE_KEYBOARDACCENTS`, `$FE_KEYBOARDALPHABET`, `$FE_KEYBOARDBACKSPACE`, `$FE_KEYBOARDSYMBOLS`
- Its functions: `BackSpace`, `CursorBack`, `CursorForward`, `DONE`, `DoSpace`, `GoBack`, `KeyPress`, `SetToAccents`, `SetToAlphabet`, `SetToSymbols`, `SetUpOtherButtons`, `SetupBottomChars`, `SetupButton`, `SetupMiddleBottomChars`, `SetupMiddleTopChars`, `SetupTopRowChars`, `UpdateBackButton`, `UpdateCursor`, `UpdateCursorCallBack`, `UpdateString`
- Text: `$FE_KEYBOARDACCENTS`, `$FE_KEYBOARDBACKSPACE`, `$FE_KEYBOARDDONE`, `$FE_KEYBOARDSPACE`, `$FE_KEYBOARDSYMBOLS`, `&FE_KEYBOARD_RESULT`, `<`, `>`, `Text_0`, `Text_1`, `Text_2`, `Text_3`, `Text_4`, `Text_5`, `Text_6`, `Text_7`, `Text_8`, `Text_9`, `Text_a`, `Text_b`, `Text_c`, `Text_d`, `Text_e`, `Text_f`, `Text_g`, `Text_h`, `Text_i`, `Text_j`, `Text_k`, `Text_l`, `Text_m`, `Text_n`, `Text_o`, `Text_p`, `Text_q`, `Text_r`, `Text_s`, `Text_t`, `Text_u`, `Text_v`, `Text_w`, `Text_x`, `Text_y`, `Text_z`
- Strings it uses: `FE_KeyBoardDone`, `FE_UpdateCursor`, `FE_UpdateString`

### unlocks (`FEMain.bin`)

- Natives: `FEFunctionName: StartAutosaveProfile`, `FESetupRewardScreen`
- Pages: `FETargetPage: Unlocks`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Reads: `FENextRewardType`
- Its functions: `GotoNextPage`
- Text: `$FE_UNLOCKED`, `&FE_CONGRATULATIONS`, `&FE_CURRENTUNLOCKLEVEL`, `&FE_WHATYOUHAVEDONE`, `&FE_YOUHAVEUNLOCKED`

### unlockweapons (`FEMain.bin`)

- Natives: `FEFunctionName: StartAutosaveProfile`, `FESetupRewardScreen`
- Pages: `FETargetPage: UnlockWeapons`, `FETargetPage: Unlocks`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Reads: `FENextRewardType`
- Its functions: `GotoNextPage`
- Text: `$FE_UNLOCKED`, `&FE_CONGRATULATIONS`, `&FE_LEVELNAME`, `&FE_WHATYOUHAVEDONE`, `&FE_YOUHAVEUNLOCKED`

### feaudio (`FEMain.bin`)

No ActionScript of its own: art, sounds or shared classes.

### pressstart (`FEMain.bin`)

- Natives: `ListenForPlayer('0')`, `actionSelectGameCode: StartBootCheckProfile`
- Pages: `actionSelectPage: IntroCredits`
- Sets: `FEAllowAttractMode = 1`, `FECurrentFmv = 2`, `FELoopFmv = 1`
- Text: `$FE_LEGALSCREENTEXT`, `$FE_PRESSSTARTTOBEGIN`

### controllercustomxbox (`FEMain.bin`)

- Natives: `ConfirmCustom`, `LaunchCustom`, `RevertControllerConfig`, `SetControllerTypeToCustom`, `SetGameFunction: ChangeButtonAction`, `SetGameFunction: ChangeControllerType`
- Pages: `FETargetPage: ControllerSetup`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `ClearConflicts`, `FinishCustomising`, `HideOverlayAndContinue`, `HideOverlayAndRevert`, `LeavePage`, `SetConflict`, `StartCustomising`
- Text: `$FE_CONTINUECONFIGURING`, `$FE_CONTROLLERSETUPCUSTOM`, `$FE_CUSTOMISE`, `$FE_LEFTTHUMBSTICK`, `$FE_LEFT_INITIAL`, `$FE_REVERT`, `$FE_RIGHTTHUMBSTICK`, `$FE_RIGHT_INITIAL`, `&FE_CCONF_DPADDOWNACTION`, `&FE_CCONF_DPADLEFTACTION`, `&FE_CCONF_DPADRIGHTACTION`, `&FE_CCONF_DPADUPACTION`, `&FE_CCONF_EASTACTION`, `&FE_CCONF_L1ACTION`, `&FE_CCONF_L2ACTION`, `&FE_CCONF_LSTICKCLICKACTION`, `&FE_CCONF_LSTICKHORIZONTALACTION`, `&FE_CCONF_LSTICKVERTICLEACTION`, `&FE_CCONF_NORTHACTION`, `&FE_CCONF_R1ACTION`, `&FE_CCONF_R2ACTION`, `&FE_CCONF_RSTICKCLICKACTION`, `&FE_CCONF_RSTICKHORIZONTALACTION`, `&FE_CCONF_RSTICKVERTICLEACTION`, `&FE_CCONF_SOUTHACTION`, `&FE_CCONF_TYPE`, `&FE_CCONF_WARNING`, `&FE_CCONF_WESTACTION`

### optionsmenuxbox (`FEMain.bin`)

- Natives: `StartAutosaveSettings`
- Pages: `actionSelectPage: ControllerSetup`, `actionSelectPage: PictureSetupXbox`, `actionSelectPage: ProfileOptions`, `actionSelectPage: SoundSetupXbox`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Its functions: `SelectBack`
- Text: `$FE_CONTROLLERSETUP`, `$FE_OPTIONS`, `$FE_PICTURESETUP`, `$FE_PLAYERPROFILE`, `$FE_SOUNDSETUP`, `&FONT_TEST_STRING`

### soundsetupxbox (`FEMain.bin`)

- Natives: `SetGameFunction: ChangePlayMode`, `SetGameFunction: ChangeSoundtrack`
- Pages: `SetPageBack(OptionsMenuXbox)`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Reads: `FEMusicVolume`, `FESFXVolume`
- Text: `$FE_CUSTOMSOUNDTRACK`, `$FE_MUSICVOLUME`, `$FE_PLAYMODE`, `$FE_SFXVOLUME`, `$FE_SOUNDSETUP`, `&FE_PLAYMODE`, `&FE_SOUNDTRACKNAME`

### picturesetupxbox (`FEMain.bin`)

- Pages: `SetPageBack(OptionsMenuXbox)`
- Sets: `FECurrentFmv = 2`, `FELoopFmv = 1`
- Reads: `FEGammaLevel`
- Text: `$FE_GAMMABOOST`, `$FE_PICTURESETUP`

### pausemenu (`InGameOn.bin`)

- Natives: `FEConfirmYesGameCode: QuitLevel`, `FEConfirmYesGameCode: RestartLevel`, `SetCurrentObjectives`, `SetupConfirmWarning('QuitConfirm')`, `SetupConfirmWarning('RestartConfirm')`, `actionSelectGameCode: ClosePauseMenu`, `mActionBackGameCode: ClosePauseMenu`
- Pages: `FEConfirmNoPage: PauseMenu`, `FETargetPage: ConfirmWarning`, `actionSelectPage: PauseMenuObjectives`, `actionSelectPage: PauseMenuOption`, `actionSelectPage: PauseMenuOptionXbox`
- Sets: `FEConfirmNoPage = 'PauseMenu'`, `FEConfirmYesGameCode = 'QuitLevel'`, `FEConfirmYesGameCode = 'RestartLevel'`
- Its functions: `GoToQuitConfirm`, `GoToRestartConfirm`, `HideLoadingMessage`, `ShowLoadingMessage`
- Text: `$FE_CONTINUE`, `$FE_CURRENTOBJECTIVES`, `$FE_OBJECTIVESSTATUS`, `$FE_OPTIONS`, `$FE_PAUSEMENU`, `$FE_QUIT`, `$FE_RESTARTMISSION`, `&FE_CURRENTOBJECTIVE`

### missionfailed (`InGameOn.bin`)

- Natives: `FEConfirmYesGameCode: QuitFromMissionFailed`, `FEConfirmYesGameCode: RestartMission`, `SetupConfirmWarning('QuitConfirm')`, `SetupConfirmWarning('RestartConfirm')`, `Shake`, `actionSelectGameCode: ContinueMission`
- Pages: `FEConfirmNoPage: MissionFailed`, `FETargetPage: ConfirmWarning`
- Sets: `FEConfirmNoPage = 'MissionFailed'`, `FEConfirmYesGameCode = 'QuitFromMissionFailed'`, `FEConfirmYesGameCode = 'RestartMission'`
- Its functions: `GoToQuitConfirm`, `GoToRestartConfirm`, `ScreenShake`, `SetupButtons`
- Text: `$FE_CONTINUEMISSION`, `$FE_MISSIONFAILED`, `$FE_QUIT`, `$FE_RESTARTMISSION`

### confirmwarning (`InGameOn.bin`)

- Text: `$FE_NO`, `$FE_YES`, `&FE_CONFIRMMESSAGE`, `&FE_CONFIRMTITLE`

### missioncomplete (`InGameOn.bin`)

- Text: `$FE_DEMOMISSIONCOMPLETE`

### feaudio (`InGameOn.bin`)

No ActionScript of its own: art, sounds or shared classes.

### paudio (`InGameOn.bin`)

No ActionScript of its own: art, sounds or shared classes.

### pausemenuobjectives (`PseMenu.bin`)

- Natives: `SetCurrentObjectives`, `selectFunction: ChangeObjectiveHint`
- Pages: `SetPageBack(PauseMenu)`
- Reads: `FEDiffMode`
- Its functions: `SetDestructVisible`, `SetMostVisible`
- Text: `$FE_ARMAMENT`, `$FE_BLACKMAIL`, `$FE_COMPLETEALL`, `$FE_CURRENTTOTAL`, `$FE_INTEL`, `$FE_OBJECTIVESSTATUS`, `$FE_OBJECTIVESTARGET`, `$FE_RECON`, `$FE_SECONDARY`, `&FE_ARMAMENTRATING`, `&FE_BLACKMAILRATING`, `&FE_INTELRATING`, `&FE_OBJECTIVEHINT`, `&FE_OBJECTIVESTARGETTOTAL`, `&FE_OBJECTIVETOTAL`, `&FE_RECONRATING`, `&FE_SECONDARYRATING`

### pausemenuoptionxbox (`PseMenu.bin`)

- Natives: `SetMoveFunction: ToggleCrouchOnOff`, `SetMoveFunction: ToggleInvertLook`, `SetMoveFunction: ToggleVibration`
- Pages: `SetPageBack(PauseMenu)`
- Reads: `FEMusicVolume`, `FESFXVolume`
- Text: `$FE_INVERTLOOK`, `$FE_MUSICVOLUME`, `$FE_OFF`, `$FE_ON`, `$FE_OPTIONS`, `$FE_SFXVOLUME`, `$FE_TOGGLECROUCH`, `$FE_VIBRATION`

### loading_screen (`Loading.bin`)

- Labels: `loop`
- Text: `$FE_LOADING`

### loadoverlayblack (`Loading.bin`)

- Text: `$FE_COMPLETEALL`, `$FE_MISSIONBRIEFING`, `$FE_OBJECTIVETARGET`, `&FE_HINT_TEXT`, `&FE_LOADINGDIFFICULTY`, `&FE_LOADINGLEVELNAME`, `&FE_SECONDARYOBJECTIVETARGET`

### loadoverlayhard (`Loading.bin`)

- Text: `$FE_COMPLETEALL`, `$FE_MISSIONBRIEFING`, `$FE_OBJECTIVETARGET`, `&FE_HINT_TEXT`, `&FE_LOADINGDIFFICULTY`, `&FE_LOADINGLEVELNAME`, `&FE_SECONDARYOBJECTIVETARGET`

### loadoverlayeasy (`Loading.bin`)

- Text: `$FE_COMPLETEALL`, `$FE_MISSIONBRIEFING`, `$FE_OBJECTIVETARGET`, `&FE_HINT_TEXT`, `&FE_LOADINGDIFFICULTY`, `&FE_LOADINGLEVELNAME`

### controllerdisconnected (`cntrdisc.bin`)

- Text: `&FE_CONTROLLERDISCONNECTED`

### hitring (`Ring.bin`)

- Its functions: `AddHit`, `setAngle`, `setScale`

### sniperhud (`WpnScope.bin`)

- Reads: `FEZoomLevel`
- Its functions: `sniper_SetMaxZoom`, `sniper_SetMinZoom`
- Text: `&hud_holdbreath`, `&hud_maxzoom`, `&hud_midzoom`
