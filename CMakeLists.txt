cmake_minimum_required(VERSION 3.25)

# The runtime of bRunner's mods: it fixes what BLACK assumed of the console and loads the
# other mods. Built as part of bRunner, which provides bRunner::SDK, or on its own against a
# bRunner checkout given as BRUNNER_SOURCE_DIR.
project(BlackoutRuntime VERSION 5.0.0 LANGUAGES CXX)

if(NOT TARGET bRunner::SDK)
    set(BRUNNER_SOURCE_DIR "" CACHE PATH "The bRunner checkout to build against")
    if(NOT EXISTS "${BRUNNER_SOURCE_DIR}/include/brunner/RunnerContext.hpp")
        message(FATAL_ERROR "Build the runtime as part of bRunner, or set BRUNNER_SOURCE_DIR to a bRunner checkout")
    endif()
    # The same bJIT as bRunner's, as a shared library: the mod links it, and once loaded it
    # is bRunner's own.
    set(BJIT_BUILD_SHARED ON CACHE BOOL "" FORCE)
    set(BJIT_BUILD_RUNNER OFF CACHE BOOL "" FORCE)
    set(BJIT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory("${BRUNNER_SOURCE_DIR}/vendor/bJIT" bJIT EXCLUDE_FROM_ALL)
    set(JSON_BuildTests OFF CACHE INTERNAL "")
    set(JSON_Install OFF CACHE INTERNAL "")
    add_subdirectory("${BRUNNER_SOURCE_DIR}/vendor/json" json EXCLUDE_FROM_ALL SYSTEM)
    add_library(bRunnerSDK INTERFACE)
    add_library(bRunner::SDK ALIAS bRunnerSDK)
    target_include_directories(bRunnerSDK INTERFACE "${BRUNNER_SOURCE_DIR}/include")
    target_link_libraries(bRunnerSDK INTERFACE bJIT::Shared)
endif()

if(NOT EXISTS "${PROJECT_SOURCE_DIR}/vendor/libhat/CMakeLists.txt")
    message(FATAL_ERROR "Missing vendor/libhat. Run: git submodule update --init")
endif()
# libhat finds the game's code by its bytes, for the hooks the fixes place in it.
set(LIBHAT_INSTALL_TARGET OFF CACHE BOOL "" FORCE)
set(LIBHAT_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LIBHAT_TESTING OFF CACHE BOOL "" FORCE)
add_subdirectory(vendor/libhat EXCLUDE_FROM_ALL SYSTEM)
set_target_properties(libhat PROPERTIES POSITION_INDEPENDENT_CODE ON)

# What mods build against: the mod ABI, with bRunner's headers and bJIT.
add_library(BlackoutModSDK INTERFACE)
add_library(blackout::ModSDK ALIAS BlackoutModSDK)
target_include_directories(BlackoutModSDK INTERFACE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(BlackoutModSDK INTERFACE bRunner::SDK)

# The package: mod.json and the library, in a folder of its own in the mods folder's
# bundled folder, beside bRunner's executable where it is built with bRunner.
if(CMAKE_RUNTIME_OUTPUT_DIRECTORY)
    set(BLACKOUT_RUNTIME_PACKAGE_DEFAULT "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/mods/bundled/blackout-runtime")
else()
    set(BLACKOUT_RUNTIME_PACKAGE_DEFAULT "${CMAKE_BINARY_DIR}/mods/bundled/blackout-runtime")
endif()
set(BLACKOUT_RUNTIME_PACKAGE_DIR "${BLACKOUT_RUNTIME_PACKAGE_DEFAULT}" CACHE PATH "Where the runtime's package is built")
if(WIN32)
    set(BLACKOUT_SYSTEM windows)
else()
    set(BLACKOUT_SYSTEM linux)
endif()
configure_file(mod.json.in "${BLACKOUT_RUNTIME_PACKAGE_DIR}/mod.json" @ONLY)
# The translations, which the runtime reads from its package; copied again as they change.
file(GLOB BLACKOUT_RUNTIME_TRANSLATIONS CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/assets/translations/*.json")
foreach(translation IN LISTS BLACKOUT_RUNTIME_TRANSLATIONS)
    get_filename_component(name "${translation}" NAME)
    configure_file("${translation}" "${BLACKOUT_RUNTIME_PACKAGE_DIR}/assets/translations/${name}" COPYONLY)
endforeach()
# The prompts' artwork, and the licences it is under.
foreach(prompt IN ITEMS icons.bin KenneyInputPrompts.txt PromptFont.txt)
    configure_file("${PROJECT_SOURCE_DIR}/assets/prompts/${prompt}" "${BLACKOUT_RUNTIME_PACKAGE_DIR}/assets/prompts/${prompt}" COPYONLY)
endforeach()

add_library(BlackoutRuntime MODULE
    src/Features.cpp
    src/Module.cpp
    src/Runner.cpp
    src/Runtime.cpp
    src/apt/AptCharacter.cpp
    src/apt/AptValue.cpp
    src/apt/NameTable.cpp
    src/apt/Script.cpp
    src/cinematics/IntroSkip.cpp
    src/display/FieldOfView.cpp
    src/fixes/FrameClock.cpp
    src/fixes/FrontEnd.cpp
    src/fixes/GameFixes.cpp
    src/fixes/LoaderWait.cpp
    src/fixes/Physics.cpp
    src/fixes/PhysicsLayout.cpp
    src/fixes/ProfileMessages.cpp
    src/fixes/SoundCountdowns.cpp
    src/fixes/Weapons.cpp
    src/game/CodeSearch.cpp
    src/game/CodeSite.cpp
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
    src/input/camera/LookController.cpp
    src/input/controls/ActiveDevice.cpp
    src/input/controls/Bindings.cpp
    src/input/controls/ControllerPorts.cpp
    src/input/desktop/DesktopKeys.cpp
    src/input/desktop/DesktopWindow.cpp
    src/input/dualsense/AdaptiveTriggers.cpp
    src/input/dualsense/DualSense.cpp
    src/input/dualsense/TriggerGate.cpp
    src/input/dualsense/TriggerMotor.cpp
    src/input/dualsense/TriggerSettings.cpp
    src/input/dualsense/WeaponAim.cpp
    src/input/keyboard/KeyboardMapping.cpp
    src/input/keyboard/KeyboardPad.cpp
    src/input/keyboard/ProfileKeyboard.cpp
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
    src/interface/GameCanvas.cpp
    src/interface/Interface.cpp
    src/interface/MenuRails.cpp
    src/interface/MenuTiming.cpp
    src/interface/artwork/InlineFont.cpp
    src/interface/artwork/InlineRenderer.cpp
    src/interface/artwork/PromptAtlas.cpp
    src/interface/prompts/ControllerArtwork.cpp
    src/interface/prompts/InlinePrompts.cpp
    src/interface/prompts/MenuArtwork.cpp
    src/interface/prompts/MenuLegends.cpp
    src/interface/prompts/PromptWording.cpp
    src/mods/LoadOrder.cpp
    src/mods/Manifest.cpp
    src/mods/ModDiscovery.cpp
    src/mods/ModManager.cpp
    src/mods/ModPreferences.cpp
    src/mods/ModVersion.cpp
    src/mods/ServiceTable.cpp
    src/mods/VersionRange.cpp
    src/platform/SharedLibrary.cpp
    src/platform/SystemLanguage.cpp
    src/settings/Settings.cpp
    src/symbols/GameSymbols.cpp
    src/symbols/SymbolRegistry.cpp
    src/ui/ClipGeometry.cpp
    src/ui/FocusGraph.cpp
    src/ui/FrontEndUpdate.cpp
    src/ui/MenuFont.cpp
    src/ui/MenuScript.cpp
    src/ui/PointerNavigation.cpp
    src/ui/TextBindings.cpp
    src/ui/TitleMenu.cpp
    src/ui/animation/MenuAnimation.cpp
    src/ui/animation/MenuOpeningGeometry.cpp
    src/ui/animation/MovieInterpolation.cpp
    src/ui/animation/RowReveal.cpp
    src/ui/animation/SelectorLayout.cpp
    src/ui/options/ControlSetup.cpp
    src/ui/options/OptionCatalog.cpp
    src/ui/options/OptionColumns.cpp
    src/ui/options/OptionLayout.cpp
    src/ui/options/OptionList.cpp
    src/ui/options/OptionsMenu.cpp
    src/ui/options/OptionsViewport.cpp
    src/ui/options/RootOptions.cpp
)
target_include_directories(BlackoutRuntime PRIVATE src)
target_link_libraries(BlackoutRuntime PRIVATE blackout::ModSDK nlohmann_json::nlohmann_json libhat::libhat ${CMAKE_DL_LIBS})
target_compile_features(BlackoutRuntime PRIVATE cxx_std_23)
set_target_properties(BlackoutRuntime PROPERTIES
    PREFIX ""
    OUTPUT_NAME mod
    CXX_EXTENSIONS OFF
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    LIBRARY_OUTPUT_DIRECTORY "$<1:${BLACKOUT_RUNTIME_PACKAGE_DIR}>"
    RUNTIME_OUTPUT_DIRECTORY "$<1:${BLACKOUT_RUNTIME_PACKAGE_DIR}>"
)
if(MSVC)
    target_compile_options(BlackoutRuntime PRIVATE /W4 /permissive-)
else()
    target_compile_options(BlackoutRuntime PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(UNIX AND NOT APPLE)
    # Everything it calls is in itself, bJIT or the system.
    target_link_options(BlackoutRuntime PRIVATE "LINKER:--no-undefined")
endif()
