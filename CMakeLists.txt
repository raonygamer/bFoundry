blackout_add_package(blackout-ui
    src/Mod.cpp
)
target_include_directories(blackout-ui PRIVATE "${BLACKOUT_PACKAGES_DIR}/blackout-core/include")
