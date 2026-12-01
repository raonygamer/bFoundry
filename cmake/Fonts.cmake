include(FetchContent)
FetchContent_Declare(blackout_bcdec
    URL https://codeload.github.com/iOrange/bcdec/tar.gz/80859ed3b7afb1c527a2a99d70c61457bea72d0c
    URL_HASH SHA256=c54b589fd1db768994c8bb4bbe9dbd658fb9401ce56cb7a1c544cb1ca2c0a033
    SOURCE_SUBDIR header-only)
FetchContent_MakeAvailable(blackout_bcdec)
configure_file("${blackout_bcdec_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_BINARY_DIR}/bcdec-LICENSE.txt" COPYONLY)

FetchContent_Declare(potrace
    URL https://potrace.sourceforge.net/download/1.16/potrace-1.16.tar.gz
    URL_HASH SHA256=be8248a17dedd6ccbaab2fcc45835bb0502d062e40fbded3bc56028ce5eb7acc
    SOURCE_SUBDIR library-only)
FetchContent_MakeAvailable(potrace)
add_library(blackout-potrace STATIC
    "${potrace_SOURCE_DIR}/src/curve.c" "${potrace_SOURCE_DIR}/src/decompose.c"
    "${potrace_SOURCE_DIR}/src/trace.c" "${potrace_SOURCE_DIR}/src/potracelib.c")
target_include_directories(blackout-potrace SYSTEM PUBLIC "${potrace_SOURCE_DIR}/src")
target_compile_definitions(blackout-potrace PRIVATE VERSION="1.16" HAVE_INTTYPES_H=1)
configure_file("${potrace_SOURCE_DIR}/COPYING" "${CMAKE_CURRENT_BINARY_DIR}/Potrace-LICENSE.txt" COPYONLY)
