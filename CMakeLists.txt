file(GLOB movies CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "assets/videos/*.mp4")
blackout_add_package(blackout-cinematics src/Mod.cpp src/movie/MoviePlayback.cpp FILES ${movies})
target_include_directories(blackout-cinematics-module PRIVATE "${BLACKOUT_PACKAGES_DIR}/blackout-decoders/include")
