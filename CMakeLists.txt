blackout_add_package(blackout-runtime
    src/mods/callbacks/GuestDispatchHook.cpp
    src/mods/callbacks/RawCallbackEntries.cpp
    src/mods/callbacks/GuestCallbacks.cpp
    src/mods/hooks/HookRegistry.cpp
    src/mods/import/PackageDialog.cpp
    src/mods/import/PackageImporter.cpp
    src/mods/import/ZIPReader.cpp
    src/mods/lifecycle/ActivationPolicy.cpp
    src/mods/lifecycle/ModManager.cpp
    src/mods/lifecycle/ModPreferences.cpp
    src/mods/manifest/DependencyOrder.cpp
    src/mods/manifest/Manifest.cpp
    src/mods/manifest/ModDiscovery.cpp
    src/mods/manifest/ModIndex.cpp
    src/mods/menu/ModManagement.cpp
    src/mods/symbols/FunctionAliases.cpp
    src/mods/symbols/SymbolRegistry.cpp
    src/Mod.cpp
    src/browser/ModCatalog.cpp
    src/browser/Browser.cpp
    src/menu/BrowserView.cpp
    src/menu/BrowserLayout.cpp
)
target_include_directories(blackout-runtime-module BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${BLACKOUT_PACKAGES_DIR}/blackout-ui/include")
target_link_libraries(blackout-runtime-module PRIVATE safetyhook semver miniz comdlg32)
target_include_directories(blackout-runtime-module PRIVATE "${tomlplusplus_SOURCE_DIR}/vendor")
