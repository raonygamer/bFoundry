include(FetchContent)
FetchContent_Declare(blackout_icu
    URL https://github.com/unicode-org/icu/releases/download/release-77-1/icu4c-77_1-Win64-MSVC2022.zip
    URL_HASH SHA256=6b62471ed2895959d6a85c64c58572ac677734547fe8383e6e3fd706a06dc3fa)
FetchContent_MakeAvailable(blackout_icu)
configure_file("${blackout_icu_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_BINARY_DIR}/ICU-LICENSE.txt" COPYONLY)
