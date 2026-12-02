set(movie "${CMAKE_CURRENT_SOURCE_DIR}/../../src/cinematics/movie")
add_executable(blackout-movie-playback-test
    MoviePlaybackTest.cpp
    "${movie}/MoviePlayback.cpp"
    "${movie}/MovieReplacements.cpp"
    "${movie}/FrameQueue.cpp")
target_include_directories(blackout-movie-playback-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
target_link_libraries(blackout-movie-playback-test PRIVATE Blackout::SDK blackout-decoder-objects)
