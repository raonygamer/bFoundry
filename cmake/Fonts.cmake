include(FetchContent)
FetchContent_Declare(blackout_bcdec
    URL https://codeload.github.com/iOrange/bcdec/tar.gz/80859ed3b7afb1c527a2a99d70c61457bea72d0c
    URL_HASH SHA256=c54b589fd1db768994c8bb4bbe9dbd658fb9401ce56cb7a1c544cb1ca2c0a033
    SOURCE_SUBDIR header-only)
FetchContent_MakeAvailable(blackout_bcdec)
configure_file("${blackout_bcdec_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_BINARY_DIR}/bcdec-LICENSE.txt" COPYONLY)
