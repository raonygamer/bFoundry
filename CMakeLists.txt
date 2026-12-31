cmake_minimum_required(VERSION 3.25)

# The runtime of bRunner's mods: it fixes what BLACK assumed of the console and loads the
# other mods. Built as part of bRunner, which provides bRunner::SDK, or on its own against a
# bRunner checkout given as BRUNNER_SOURCE_DIR, whose library it then builds.
project(bFoundry VERSION 1.4.43 LANGUAGES C CXX)

if(NOT TARGET bRunner::SDK)
    set(BRUNNER_SOURCE_DIR "" CACHE PATH "The bRunner checkout to build against")
    if(NOT EXISTS "${BRUNNER_SOURCE_DIR}/include/runner/Context.hpp")
        message(FATAL_ERROR "Build the runtime as part of bRunner, or set BRUNNER_SOURCE_DIR to a bRunner checkout")
    endif()
    # bRunner's library, without the runtime it builds itself; and the bJIT it links, which
    # the runtime shares.
    set(BRUNNER_BUILD_RUNTIME OFF CACHE BOOL "" FORCE)
    add_subdirectory("${BRUNNER_SOURCE_DIR}" bRunner EXCLUDE_FROM_ALL)
endif()

if(NOT EXISTS "${PROJECT_SOURCE_DIR}/vendor/libhat/CMakeLists.txt")
    message(FATAL_ERROR "Missing vendor/libhat. Run: git submodule update --init")
endif()
if(NOT EXISTS "${PROJECT_SOURCE_DIR}/vendor/asio/include/asio/version.hpp")
    message(FATAL_ERROR "Missing vendor/asio. Run: git submodule update --init vendor/asio")
endif()
include("${PROJECT_SOURCE_DIR}/cmake/TransportSecurity.cmake")

# libhat finds the game's code by its bytes, for the hooks the fixes place in it.
set(LIBHAT_INSTALL_TARGET OFF CACHE BOOL "" FORCE)
set(LIBHAT_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LIBHAT_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory(vendor/libhat EXCLUDE_FROM_ALL SYSTEM)
set_target_properties(libhat PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(NOT EXISTS "${PROJECT_SOURCE_DIR}/vendor/freetype/CMakeLists.txt")
    message(FATAL_ERROR "Missing vendor/freetype. Run: git submodule update --init")
endif()
# FreeType reads the TrueType faces the TEXT options rebuild from the game's bitmap fonts:
# outlines and metrics only, so none of its optional libraries. Static, inside the runtime.
block()
    set(BUILD_SHARED_LIBS OFF)
    set(SKIP_INSTALL_ALL ON)
    foreach(dependency ZLIB BZIP2 PNG HARFBUZZ BROTLI)
        set(FT_DISABLE_${dependency} ON CACHE BOOL "" FORCE)
    endforeach()
    add_subdirectory(vendor/freetype EXCLUDE_FROM_ALL SYSTEM)
endblock()
set_target_properties(freetype PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)

# Potrace traces the game's bitmap glyphs into outlines for the TEXT options. Static, inside
# the runtime; its sources are vendored as released (vendor/potrace/README.md).
add_library(potrace STATIC
    vendor/potrace/src/curve.c
    vendor/potrace/src/decompose.c
    vendor/potrace/src/potracelib.c
    vendor/potrace/src/trace.c
)
target_include_directories(potrace SYSTEM PUBLIC vendor/potrace/src)
target_compile_definitions(potrace PRIVATE VERSION="1.16" HAVE_INTTYPES_H=1)
set_target_properties(potrace PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
if(NOT MSVC)
    target_compile_options(potrace PRIVATE -w)
endif()

# How mods are packaged: foundry_add_mod, which mods built against the runtime use too.
include("${PROJECT_SOURCE_DIR}/cmake/FoundryMod.cmake")

# The package: mod.json and the library, in a folder named by its id and version in the mods
# folder's bundled folder: RUNNER_MODS_DIR's where it is set, else beside bRunner's
# executable where it is built with bRunner. See foundry_mods_dir.
# Followed at each configure; -DFOUNDRY_PACKAGE_DIR puts it elsewhere.
if(NOT FOUNDRY_PACKAGE_DIR)
    foundry_mods_dir(FOUNDRY_MODS_DIR)
    set(FOUNDRY_PACKAGE_DIR "${FOUNDRY_MODS_DIR}/bundled/bfoundry@${PROJECT_VERSION}")
endif()
# Only the public read key and trusted profile IDs belong in a release.
set(FOUNDRY_MODIO_CONFIG "" CACHE FILEPATH "Public mod.io configuration JSON for the native browser")
if(FOUNDRY_MODIO_CONFIG)
    configure_file("${FOUNDRY_MODIO_CONFIG}" "${FOUNDRY_PACKAGE_DIR}/assets/modio.json" COPYONLY)
else()
    file(REMOVE "${FOUNDRY_PACKAGE_DIR}/assets/modio.json")
endif()
# The translations, which the runtime reads from its package; copied again as they change.
file(GLOB FOUNDRY_RUNTIME_TRANSLATIONS CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/assets/translations/*.json")
foreach(translation IN LISTS FOUNDRY_RUNTIME_TRANSLATIONS)
    get_filename_component(name "${translation}" NAME)
    configure_file("${translation}" "${FOUNDRY_PACKAGE_DIR}/assets/translations/${name}" COPYONLY)
endforeach()
# The prompts' artwork, and the licences it is under.
foreach(prompt IN ITEMS icons.bin KenneyInputPrompts.txt PromptFont.txt)
    configure_file("${PROJECT_SOURCE_DIR}/assets/prompts/${prompt}" "${FOUNDRY_PACKAGE_DIR}/assets/prompts/${prompt}" COPYONLY)
endforeach()
# The runtime's own fonts, which its scenes draw natively, and the licence they are under.
foreach(font IN ITEMS JetBrainsMono-Regular.ttf JetBrainsMono-OFL.txt)
    configure_file("${PROJECT_SOURCE_DIR}/assets/fonts/${font}" "${FOUNDRY_PACKAGE_DIR}/assets/fonts/${font}" COPYONLY)
endforeach()
# The licences of the libraries built into the runtime.
foreach(licence IN ITEMS "SDL/LICENSE.txt:SDL.txt" "Vulkan-Headers/LICENSES/Apache-2.0.txt:Vulkan-Headers.txt" "SPIRV-Headers/LICENSE:SPIRV-Headers.txt" "freetype/LICENSE.TXT:FreeType-LICENSE.txt" "freetype/docs/FTL.TXT:FreeType-FTL.txt" "potrace/COPYING:Potrace-LICENSE.txt" "asio/LICENSE_1_0.txt:Asio.txt" "mbedtls/LICENSE:MbedTLS.txt" "mbedtls/tf-psa-crypto/LICENSE:TF-PSA-Crypto.txt" "mbedtls/tf-psa-crypto/drivers/pqcp/mldsa-native/LICENSE:MLDSA.txt")
    string(REPLACE ":" ";" parts "${licence}")
    list(GET parts 0 source)
    list(GET parts 1 name)
    configure_file("${PROJECT_SOURCE_DIR}/vendor/${source}" "${FOUNDRY_PACKAGE_DIR}/licences/${name}" COPYONLY)
endforeach()

add_library(bFoundry SHARED
    src/Features.cpp
    src/GAllocation.cpp
    src/GPages.cpp
    src/Module.cpp
    src/ResolvedAddress.cpp
    src/Runner.cpp
    src/Runtime.cpp
    src/apt/AptCharacter.cpp
    src/apt/AptValue.cpp
    src/apt/MovieData.cpp
    src/apt/NameTable.cpp
    src/apt/Script.cpp
    src/assets/ArchivePlan.cpp
    src/assets/ArchiveRelease.cpp
    src/assets/Characters.cpp
    src/arsenal/AmmoCatalog.cpp
    src/arsenal/AmmoRegistry.cpp
    src/arsenal/AmmoReserves.cpp
    src/assets/CharacterSet.cpp
    src/assets/Loader.cpp
    src/assets/ModelArchive.cpp
    src/assets/PropPlan.cpp
    src/assets/Props.cpp
    src/assets/Source.cpp
    src/audio/VolumeMixer.cpp
    src/black/Black.cpp
    src/cinematics/FilmFrame.cpp
    src/cinematics/IntroSkip.cpp
    src/debug/CharacterPlacement.cpp
    src/debug/CollisionScene.cpp
    src/debug/EnemyDirector.cpp
    src/debug/FilmControl.cpp
    src/debug/FreeCamera.cpp
    src/debug/FunctionIndex.cpp
    src/debug/FunctionView.cpp
    src/debug/${BJIT_HOST_ARCHITECTURE}/Disassembly.cpp
    src/debug/InstructionDiff.cpp
    src/debug/HeapUsage.cpp
    src/debug/FlatUnit.cpp
    src/debug/LevelRegistry.cpp
    src/debug/Equipment.cpp
    src/debug/WeaponSounds.cpp
    src/debug/WeaponSupply.cpp
    src/debug/GuideLayer.cpp
    src/debug/PropDirector.cpp
    src/debug/WorldProbe.cpp
    src/debug/UnitDirector.cpp
    src/debug/MissionTools.cpp
    src/debug/http/Functions.cpp
    src/debug/http/Host.cpp
    src/debug/http/ModCommand.cpp
    src/debug/http/Server.cpp
    src/debug/http/Title.cpp
    src/debug/http/Options.cpp
    src/platform/HTTPS.cpp
    src/platform/LocalHTTP.cpp
    src/debug/Performance.cpp
    src/debug/PhysicsTrace.cpp
    src/debug/SolverCapture.cpp
    src/debug/SolverReplay.cpp
    src/debug/CaptureJSON.cpp
    src/debug/PlayerDirector.cpp
    src/debug/ScenarioDirector.cpp
    src/display/DisplaySettings.cpp
    src/display/FieldOfView.cpp
    src/display/GameBrightness.cpp
    src/display/PostProcessSampling.cpp
    src/display/RenderResolution.cpp
    src/events/EventBus.cpp
    src/network/Connection.cpp
    src/network/NetworkContextRegistry.cpp
    src/network/Packet.cpp
    src/network/PacketReceiver.cpp
    src/network/Protocol.cpp
    src/network/Transport.cpp
    src/network/TransportHost.cpp
    src/platform/network/Address.cpp
    src/platform/network/Credentials.cpp
    src/platform/network/Identity.cpp
    src/platform/network/SecureChannel.cpp
    src/platform/network/SecureIO.cpp
    src/platform/network/ServerBrowser.cpp
    src/platform/network/TransportHost.cpp
    src/fixes/ActorCapacity.cpp
    src/fixes/ActorFactory.cpp
    src/fixes/ActorOrders.cpp
    src/fixes/ActorScans.cpp
    src/fixes/ActorTargets.cpp
    src/fixes/ActorTables.cpp
    src/fixes/BankReads.cpp
    src/fixes/DiscJobs.cpp
    src/fixes/FilmUpdate.cpp
    src/fixes/FrameClock.cpp
    src/fixes/FrontEnd.cpp
    src/fixes/GameFixes.cpp
    src/fixes/GlowHistory.cpp
    src/fixes/LedgeClimb.cpp
    src/fixes/LevelLoad.cpp
    src/fixes/LoaderWait.cpp
    src/fixes/Passages.cpp
    src/fixes/PickupPool.cpp
    src/fixes/PoolRelease.cpp
    src/fixes/BodyIntegrator.cpp
    src/fixes/JointPreparation.cpp
    src/fixes/ConstraintSolver.cpp
    src/fixes/ConstraintPass.cpp
    src/fixes/ContactPreparation.cpp
    src/fixes/Physics.cpp
    src/fixes/PhysicsCapacity.cpp
    src/black/FirstPersonFile.cpp
    src/black/HUDPanels.cpp
    src/black/WaveBank.cpp
    src/black/Font.cpp
    src/black/FrontEnd.cpp
    src/black/Physics.cpp
    src/fixes/ProfileMessages.cpp
    src/fixes/SoundCountdowns.cpp
    src/fixes/StreamSlots.cpp
    src/fixes/UnitResidency.cpp
    src/fixes/UnitQueries.cpp
    src/fixes/UnitDispatch.cpp
    src/fixes/UnitAmbience.cpp
    src/fixes/UnitNavigation.cpp
    src/fixes/WeaponPages.cpp
    src/fixes/WeaponPool.cpp
    src/fixes/WeaponVoices.cpp
    src/fixes/Weapons.cpp
    src/game/CharacterDrawing.cpp
    src/game/CodeSearch.cpp
    src/game/CodeSite.cpp
    src/game/Kinematics.cpp
    src/game/NameHash.cpp
    src/game/PositionalSample.cpp
    src/game/Posture.cpp
    src/hooks/OwnedHookGroup.cpp
    src/i18n/Captions.cpp
    src/i18n/Catalog.cpp
    src/i18n/GameLanguage.cpp
    src/i18n/GameText.cpp
    src/i18n/Internationalization.cpp
    src/i18n/LanguageSetting.cpp
    src/i18n/Message.cpp
    src/input/Controls.cpp
    src/input/camera/CameraInput.cpp
    src/input/camera/LookInput.cpp
    src/input/controls/ActiveDevice.cpp
    src/input/controls/BindingResolver.cpp
    src/input/controls/Bindings.cpp
    src/input/controls/Chord.cpp
    src/input/controls/ControllerPorts.cpp
    src/input/controls/ModAction.cpp
    src/input/desktop/DesktopKeys.cpp
    src/input/desktop/DesktopWindow.cpp
    src/input/dualsense/AdaptiveTriggers.cpp
    src/input/dualsense/DualSense.cpp
    src/input/dualsense/Touchpad.cpp
    src/input/dualsense/TriggerGate.cpp
    src/input/dualsense/TriggerMotor.cpp
    src/input/dualsense/TriggerSettings.cpp
    src/input/dualsense/WeaponAim.cpp
    src/input/keyboard/KeyboardMapping.cpp
    src/input/keyboard/KeyboardPad.cpp
    src/input/motion/GyroSettings.cpp
    src/input/motion/MotionTracker.cpp
    src/input/pointer/MenuPointer.cpp
    src/input/settings/ControllerSettings.cpp
    src/input/settings/InputMenus.cpp
    src/input/settings/InputValue.cpp
    src/input/settings/KeyboardSettings.cpp
    src/interface/HUDPlacement.cpp
    src/interface/ColourVision.cpp
    src/interface/ControlSurface.cpp
    src/interface/FrameCounter.cpp
    src/interface/FrameStatistics.cpp
    src/interface/GameCanvas.cpp
    src/interface/Interface.cpp
    src/interface/MenuRails.cpp
    src/interface/MenuTiming.cpp
    src/interface/SceneFade.cpp
    src/interface/artwork/InlineFont.cpp
    src/interface/artwork/InlineRenderer.cpp
    src/interface/artwork/IconFiltering.cpp
    src/interface/artwork/PromptAtlas.cpp
    src/interface/prompts/ControllerArtwork.cpp
    src/interface/prompts/InlinePrompts.cpp
    src/interface/prompts/MenuArtwork.cpp
    src/interface/prompts/MenuLegends.cpp
    src/interface/prompts/OptionPrompts.cpp
    src/interface/prompts/PromptWording.cpp
    src/mods/GameplayWatch.cpp
    src/mods/LoadOrder.cpp
    src/mods/Manifest.cpp
    src/mods/ModDirectory.cpp
    src/mods/ModDiscovery.cpp
    src/mods/ModImports.cpp
    src/mods/ModManager.cpp
    src/mods/ModPreferences.cpp
    src/mods/ModVersion.cpp
    src/mods/PackageImport.cpp
    src/mods/VersionRange.cpp
    src/mods/CachePresets.cpp
    src/mods/ZIPReader.cpp
    src/script/ScriptEdit.cpp
    src/script/UnitLoader.cpp
    src/script/UnitScript.cpp
    src/settings/Settings.cpp
    src/symbols/GSymbolTable.cpp
    src/text/CoverageRaster.cpp
    src/text/CurveCoverage.cpp
    src/text/FontAtlas.cpp
    src/text/FontCache.cpp
    src/text/FontFace.cpp
    src/text/FontSource.cpp
    src/text/GlyphBatch.cpp
    src/text/LetterSpacing.cpp
    src/text/NativeFont.cpp
    src/text/ScalableFonts.cpp
    src/text/reconstruction/BitmapFace.cpp
    src/text/reconstruction/BorderFit.cpp
    src/text/reconstruction/BowlFit.cpp
    src/text/reconstruction/ContourGeometry.cpp
    src/text/reconstruction/CoverageField.cpp
    src/text/reconstruction/EdgeFit.cpp
    src/text/reconstruction/FontTable.cpp
    src/text/reconstruction/GlyphGeometry.cpp
    src/text/reconstruction/GlyphRegions.cpp
    src/text/reconstruction/Outline.cpp
    src/text/reconstruction/PolygonCoverage.cpp
    src/text/reconstruction/PolygonFit.cpp
    src/text/reconstruction/RoundedContour.cpp
    src/text/reconstruction/RoundedFit.cpp
    src/text/reconstruction/ScalableFont.cpp
    src/translation/CollisionVertex.cpp
    src/translation/${BJIT_HOST_ARCHITECTURE}/CollisionVertex.cpp
    src/translation/${BJIT_HOST_ARCHITECTURE}/FloatToInteger.cpp
    src/translation/${BJIT_HOST_ARCHITECTURE}/SineCosine.cpp
    src/translation/FloatToInteger.cpp
    src/translation/GammaRampCache.cpp
    src/translation/SineCosine.cpp
    src/translation/TranslationRules.cpp
    src/ui/ClipGeometry.cpp
    src/ui/FocusGraph.cpp
    src/ui/FrameEnd.cpp
    src/ui/FrontEndUpdate.cpp
    src/ui/FrontEndPageRegistry.cpp
    src/ui/MenuFont.cpp
    src/ui/MenuScript.cpp
    src/ui/PageScene.cpp
    src/ui/PointerNavigation.cpp
    src/ui/animation/ClipViewport.cpp
    src/ui/animation/MenuAnimation.cpp
    src/ui/animation/MenuOpeningGeometry.cpp
    src/ui/animation/MovieInterpolation.cpp
    src/ui/animation/RowReveal.cpp
    src/ui/animation/SelectorLayout.cpp
    src/ui/debug/DebugOverlay.cpp
    src/ui/debug/DebugTab.cpp
    src/ui/debug/DebugWorkspace.cpp
    src/ui/debug/WindowPlacement.cpp
    src/ui/debug/WorldRay.cpp
    src/ui/debug/WorldView.cpp
    src/ui/debug/FunctionBrowser.cpp
    src/ui/debug/InstructionPanel.cpp
    src/ui/debug/InstructionWorkspace.cpp
    src/ui/debug/InstructionDetails.cpp
    src/ui/debug/LogOverlays.cpp
    src/ui/debug/LogStyle.cpp
    src/ui/debug/PerformanceView.cpp
    src/ui/debug/PhysicsView.cpp
    src/ui/controls/InputView.cpp
    src/ui/mods/ModBrowserView.cpp
    src/ui/mods/ModCard.cpp
    src/ui/mods/ModCatalog.cpp
    src/ui/options/ControllerSetup.cpp
    src/ui/options/GameOptions.cpp
    src/ui/options/ModSettingsPage.cpp
    src/ui/options/NativeOption.cpp
    src/ui/options/OptionCatalog.cpp
    src/ui/options/OptionNavigator.cpp
    src/ui/scene/Animation.cpp
    src/ui/scene/CanvasScaler.cpp
    src/ui/scene/components/ButtonGlyph.cpp
    src/ui/hud/HealthPanel.cpp
    src/ui/hud/HUDScene.cpp
    src/ui/hud/HUDState.cpp
    src/ui/hud/HUDSurface.cpp
    src/ui/hud/PanelArtwork.cpp
    src/ui/hud/PanelParts.cpp
    src/ui/hud/StrokeGauge.cpp
    src/ui/hud/WeaponPanel.cpp
    src/ui/scene/components/ButtonSelector.cpp
    src/ui/scene/components/Fill.cpp
    src/ui/scene/components/RulerTicks.cpp
    src/ui/scene/components/Shape.cpp
    src/ui/scene/blueprints/ButtonPromptBlueprint.cpp
    src/ui/scene/blueprints/RulerBlueprint.cpp
    src/ui/scene/components/Image.cpp
    src/ui/scene/components/Stack.cpp
    src/ui/scene/components/Text.cpp
    src/ui/scene/DirectCanvas.cpp
    src/ui/scene/DrawList.cpp
    src/ui/scene/InputSampler.cpp
    src/ui/scene/Navigation.cpp
    src/ui/scene/NodeTree.cpp
    src/ui/scene/Painter.cpp
    src/ui/scene/Path.cpp
    src/ui/scene/Scene.cpp
    src/ui/scene/SceneInput.cpp
    src/ui/scene/SceneManager.cpp
    src/ui/screens/BriefingScene.cpp
    src/ui/screens/ChooseDifficultyScene.cpp
    src/ui/screens/ControlOverlay.cpp
    src/ui/screens/ControllerNoticeScene.cpp
    src/ui/screens/ConfirmScene.cpp
    src/ui/screens/FilmScene.cpp
    src/ui/screens/LegalScene.cpp
    src/ui/screens/LoadingScene.cpp
    src/ui/screens/MenuPageScene.cpp
    src/ui/screens/InputScene.cpp
    src/ui/screens/ModsScene.cpp
    src/ui/screens/MovieStage.cpp
    src/ui/screens/ObjectiveStatusScene.cpp
    src/ui/screens/DifficultyScene.cpp
    src/ui/screens/MissionBanner.cpp
    src/ui/screens/MissionCompleteScene.cpp
    src/ui/screens/MissionFailedScene.cpp
    src/ui/screens/MissionMap.cpp
    src/ui/screens/MissionSelectScene.cpp
    src/ui/screens/OperatorProfileScene.cpp
    src/ui/screens/MissionReportScene.cpp
    src/ui/screens/ReportSweep.cpp
    src/ui/screens/OptionPageScene.cpp
    src/ui/screens/OptionsMenuScene.cpp
    src/ui/screens/PauseMenuScene.cpp
    src/ui/screens/PressStartScene.cpp
    src/ui/screens/ProfileKeyboard.cpp
    src/ui/screens/StorageScene.cpp
    src/ui/screens/VirtualKeyboardScene.cpp
    src/ui/screens/TitleMenuScene.cpp
)
# What differs between systems, in a folder for each.
if(WIN32)
    set(FOUNDRY_PLATFORM windows)
else()
    set(FOUNDRY_PLATFORM posix)
endif()
target_sources(bFoundry PRIVATE src/platform/${FOUNDRY_PLATFORM}/IdentityFile.cpp src/platform/${FOUNDRY_PLATFORM}/LocalSocket.cpp src/platform/${FOUNDRY_PLATFORM}/ProcessUsage.cpp src/platform/${FOUNDRY_PLATFORM}/SystemLanguage.cpp)
if(ANDROID)
    target_sources(bFoundry PRIVATE src/platform/android/HardwareSample.cpp src/platform/android/HTTPS.cpp)
    target_link_libraries(bFoundry PRIVATE android)
else()
    target_sources(bFoundry PRIVATE src/platform/${FOUNDRY_PLATFORM}/HardwareSample.cpp src/platform/${FOUNDRY_PLATFORM}/HTTPS.cpp)
endif()
# Its headers are public, in include/foundry: mods link it as they link bRunner's library.
target_include_directories(bFoundry PUBLIC "${PROJECT_SOURCE_DIR}/include")
add_library(bFoundryAsio INTERFACE)
target_include_directories(bFoundryAsio SYSTEM INTERFACE "${PROJECT_SOURCE_DIR}/vendor/asio/include")
target_compile_definitions(bFoundryAsio INTERFACE ASIO_STANDALONE ASIO_NO_DEFAULT_LINKED_LIBS)
target_link_libraries(bFoundry PUBLIC bRunner::SDK nlohmann_json::nlohmann_json PRIVATE bFoundryAsio MbedTLS::mbedtls libhat::libhat miniz freetype potrace ${CMAKE_DL_LIBS})
if(WIN32)
    target_link_libraries(bFoundryAsio INTERFACE ws2_32 mswsock)
    target_link_libraries(bFoundry PRIVATE winhttp)
elseif(NOT ANDROID)
    find_path(FOUNDRY_CURL_INCLUDE_DIR curl/curl.h REQUIRED)
    target_include_directories(bFoundry PRIVATE "${FOUNDRY_CURL_INCLUDE_DIR}")
endif()
if(BJIT_HOST_ARCHITECTURE STREQUAL "aarch64")
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/vendor/capstone/CMakeLists.txt")
        message(FATAL_ERROR "Missing vendor/capstone. Run: git submodule update --init vendor/capstone")
    endif()
    block()
        set(BUILD_SHARED_LIBS OFF)
        set(BUILD_STATIC_LIBS ON)
        set(CMAKE_POSITION_INDEPENDENT_CODE ON)
        set(CAPSTONE_ARCHITECTURE_DEFAULT OFF)
        set(CAPSTONE_ARM64_SUPPORT ON)
        add_subdirectory(vendor/capstone EXCLUDE_FROM_ALL SYSTEM)
    endblock()
    target_link_libraries(bFoundry PRIVATE capstone_static)
    configure_file(vendor/capstone/LICENSE.TXT "${FOUNDRY_PACKAGE_DIR}/licences/Capstone.txt" COPYONLY)
    configure_file(vendor/capstone/LICENSE_LLVM.TXT "${FOUNDRY_PACKAGE_DIR}/licences/Capstone-LLVM.txt" COPYONLY)
endif()
target_compile_definitions(bFoundry PRIVATE FOUNDRY_BUILDING)
include(cmake/Host.cmake)
include(cmake/RunnerUpdate.cmake)

# What mods build against: the mod ABI, with the runtime's, bRunner's and bJIT's libraries.
add_library(bFoundrySDK INTERFACE)
add_library(bFoundry::SDK ALIAS bFoundrySDK)
target_link_libraries(bFoundrySDK INTERFACE bFoundry)
target_compile_features(bFoundry PRIVATE cxx_std_23)
# Constraint passes and body integration both rely on the title's single-precision rounding.
set(physics_sources
    src/debug/SolverReplay.cpp
    src/fixes/BodyIntegrator.cpp
    src/fixes/JointPreparation.cpp
    src/fixes/ConstraintPass.cpp
    src/fixes/ContactPreparation.cpp
)
if(MSVC)
    set_source_files_properties(${physics_sources} PROPERTIES COMPILE_OPTIONS "/fp:precise")
else()
    set_source_files_properties(${physics_sources} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
set_target_properties(bFoundry PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)
# A mod as the others are: its library is libbFoundry.so or bFoundry.dll, which
# mods' imports name, and its mod.json is made from mod.json.in.
foundry_add_mod(bFoundry
    ID bfoundry
    UUID 7c37cc81-34cb-4d7f-a735-c9ff2c4ae7fd
    NAME bFoundry
    AUTHOR rydev
    DESCRIPTION "Runs the mod loader and adapts game timing, input and menus to the host."
    MANIFEST "${PROJECT_SOURCE_DIR}/mod.json.in"
    PACKAGE_DIR "${FOUNDRY_PACKAGE_DIR}"
    LIBRARY bFoundry
)
configure_file(LICENSE "${FOUNDRY_PACKAGE_DIR}/LICENSE" COPYONLY)
add_custom_command(TARGET bFoundry POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${CMAKE_BINARY_DIR}/bfoundry@${PROJECT_VERSION}.bmod"
        --format=zip mod.json lib LICENSE assets licences
    WORKING_DIRECTORY "${FOUNDRY_PACKAGE_DIR}" VERBATIM)
if(MSVC)
    target_compile_options(bFoundry PRIVATE /W4 /permissive-)
else()
    target_compile_options(bFoundry PRIVATE -Wall -Wextra -Wpedantic -Werror=shadow)
endif()
if(UNIX AND NOT APPLE)
    # Everything it calls is in itself, bRunner's library, bJIT or the system.
    target_link_options(bFoundry PRIVATE "LINKER:--no-undefined" "LINKER:--exclude-libs,ALL")
endif()

if(BRUNNER_BUILD_TESTS)
    enable_testing()
    include(cmake/HostTests.cmake)
    brunner_add_test(foundry-audio-streams tests/AudioStreamsTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-host-options tests/HostOptionsTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-binary-packet tests/BinaryPacketTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-network-context tests/NetworkContextTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-network-transport tests/NetworkTransportTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-network-security tests/NetworkSecurityTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-network-protected-udp tests/platform/ProtectedDatagramTest.cpp LIBRARIES bFoundry::SDK bFoundryAsio)
    brunner_add_test(foundry-network-wire tests/platform/NetworkWireTest.cpp LIBRARIES bFoundry::SDK bFoundryAsio)
    brunner_add_test(foundry-identifier tests/IdentifierTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-settings tests/SettingsTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-volume-mixer tests/VolumeMixerTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-frame-history tests/FrameHistoryTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-allocation tests/GAllocationTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-unit-script tests/UnitScriptTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-unit-storage tests/UnitStorageTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-assets tests/AssetArchiveTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-props tests/PropsTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-passages tests/PassagesTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-ledge-climb tests/LedgeClimbTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-disassembly tests/DisassemblyTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-physics tests/ConstraintSolverTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-physics-capacity tests/PhysicsCapacityTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-pickup-pool tests/PickupPoolTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-actor-tables tests/ActorTablesTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-posture tests/PostureTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-weapon-voices tests/WeaponVoicesTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-weapon-pool tests/WeaponPoolTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-path tests/PathTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-ammo tests/AmmoRegistryTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-equipment tests/EquipmentTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-clip tests/FirstPersonFileTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-hud tests/HUDPlacementTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-hud-panel tests/HUDPanelTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-aim tests/AimTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-keyboard tests/ProfileKeyboardTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-input-chord tests/InputChordTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-mod-action tests/ModActionTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-cache-presets tests/CachePresetsTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-options tests/OptionCatalogTest.cpp LIBRARIES bFoundry::SDK)
    brunner_add_test(foundry-mod-selection tests/ModSelectionTest.cpp LIBRARIES bFoundry::SDK miniz)
    brunner_add_test(foundry-mod-directory tests/ModDirectoryTest.cpp LIBRARIES bFoundry::SDK miniz)
    if(NOT ANDROID)
        brunner_add_test(foundry-runner-update tests/RunnerUpdateTest.cpp LIBRARIES bFoundry::SDK miniz)
        if(WIN32)
            brunner_add_test(foundry-runner-handoff tests/windows/RunnerHandoffTest.cpp LIBRARIES bFoundry::SDK miniz)
        endif()
    endif()
    brunner_add_test(foundry-mod-command tests/ModCommandTest.cpp LIBRARIES bFoundry::SDK)
endif()

# Standalone file inspection and conversion share the runtime's serializer.
add_executable(bUnit EXCLUDE_FROM_ALL tools/UnitTool.cpp src/debug/FlatUnit.cpp)
target_compile_features(bUnit PRIVATE cxx_std_23)
target_include_directories(bUnit PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_compile_definitions(bUnit PRIVATE FOUNDRY_BUILDING)

# Offline experiments use exactly the same constraint and integration implementations as the runtime.
add_executable(bPhysics EXCLUDE_FROM_ALL tools/PhysicsTool.cpp)
target_link_libraries(bPhysics PRIVATE bFoundry::SDK)

# The platform launcher and its resources belong to this runtime.
if(ANDROID AND BRUNNER_BUILD_RUNTIME)
    include(cmake/android/Android.cmake)
endif()
