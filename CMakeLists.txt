blackout_add_package(blackout-ui
    src/Mod.cpp
    src/flash/FlashService.cpp
)
target_include_directories(blackout-ui-module PRIVATE "${BLACKOUT_PACKAGES_DIR}/blackout-core/include")
