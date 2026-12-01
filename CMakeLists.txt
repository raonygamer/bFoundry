include(FetchContent)
FetchContent_Declare(blackout_icu
    URL https://github.com/unicode-org/icu/releases/download/release-77-1/icu4c-77_1-Win64-MSVC2022.zip
    URL_HASH SHA256=6b62471ed2895959d6a85c64c58572ac677734547fe8383e6e3fd706a06dc3fa)
FetchContent_MakeAvailable(blackout_icu)
blackout_add_package(blackout-i18n
    src/Mod.cpp
    src/catalog/Assets.cpp
    src/catalog/Captions.cpp
    src/catalog/Catalog.cpp
    src/catalog/LocalizationService.cpp
    src/catalog/Message.cpp
    src/game/GameLanguage.cpp
    src/settings/Selection.cpp
    FILES assets/translations/interface.json
    RUNTIME_FILES
        "${blackout_icu_SOURCE_DIR}/LICENSE"
        "${blackout_icu_SOURCE_DIR}/bin64/icudt77.dll"
        "${blackout_icu_SOURCE_DIR}/bin64/icuuc77.dll"
        "${blackout_icu_SOURCE_DIR}/bin64/icuin77.dll")
target_include_directories(blackout-i18n-module PRIVATE
    "${blackout_icu_SOURCE_DIR}/include" "${tomlplusplus_SOURCE_DIR}/vendor" "${BLACKOUT_PACKAGES_DIR}/blackout-ui/include")
target_link_libraries(blackout-i18n-module PRIVATE "${blackout_icu_SOURCE_DIR}/lib64/icuin.lib" "${blackout_icu_SOURCE_DIR}/lib64/icuuc.lib")
