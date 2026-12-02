cmake_minimum_required(VERSION 3.25)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(BlackoutRuntime LANGUAGES C CXX)
    set(bundled_packages blackout-runtime)
    include(cmake/BlackoutSDK.cmake)
endif()
include(cmake/Semver.cmake)
include(cmake/JSON.cmake)
include(FetchContent)
FetchContent_Declare(safetyhook GIT_REPOSITORY https://github.com/cursey/safetyhook.git
                     GIT_TAG c3f3f306a0f12d1811c0b713ad2ed2a8ddc6cf55)
FetchContent_Declare(miniz GIT_REPOSITORY https://github.com/richgel999/miniz.git
                     GIT_TAG d10b03cc73475af673df40f06e5cefd1d5f940d9)
FetchContent_MakeAvailable(safetyhook miniz)
foreach(dependency safetyhook semver miniz)
    configure_file("${${dependency}_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_BINARY_DIR}/${dependency}-LICENSE.txt" COPYONLY)
    list(APPEND runtime_licenses "${CMAKE_CURRENT_BINARY_DIR}/${dependency}-LICENSE.txt")
endforeach()
include(cmake/FFmpeg.cmake)
include(cmake/ICU.cmake)
include(cmake/Fonts.cmake)

# Local retail face subsets are optional. Each missing face uses its original bitmap.
file(GLOB retail_fonts CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Big.ttf" "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Small.ttf")

if(retail_fonts)
    list(APPEND retail_fonts "fonts/FONT_NOTICE.md")
endif()

blackout_add_package(blackout-runtime src/Mod.cpp
    ASSETS ${retail_fonts}
    FILES LICENSE
        assets/subtitles.en_US.json
        assets/translations/audio.json
        assets/translations/cinematics.json
        assets/translations/display.json
        assets/translations/i18n.json
        assets/translations/input.json
        assets/translations/interface.json
        assets/translations/truetype.json
    RUNTIME_FILES
        ${payload} ${linux_libraries} ${runtime_licenses}
        "${CMAKE_CURRENT_BINARY_DIR}/bcdec-LICENSE.txt"
        "${CMAKE_CURRENT_BINARY_DIR}/Potrace-LICENSE.txt"
        "${CMAKE_CURRENT_BINARY_DIR}/ICU-LICENSE.txt"
        "${blackout_icu_SOURCE_DIR}/bin64/icudt77.dll"
        "${blackout_icu_SOURCE_DIR}/bin64/icuuc77.dll"
        "${blackout_icu_SOURCE_DIR}/bin64/icuin77.dll"
    GENERATED_RUNTIME_FILES "${linux_companion}")

target_include_directories(blackout-runtime-module BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_include_directories(blackout-runtime-module PRIVATE "${tomlplusplus_SOURCE_DIR}/vendor"
    "${blackout_icu_SOURCE_DIR}/include" "${BLACKOUT_FFMPEG_SDK}/include")
target_include_directories(blackout-runtime-module SYSTEM PRIVATE "${blackout_bcdec_SOURCE_DIR}")
target_link_libraries(blackout-runtime-module PRIVATE safetyhook semver miniz comdlg32 blackout-potrace shell32 ole32
    dwrite d3d12 dxgi d3dcompiler user32
    "${blackout_icu_SOURCE_DIR}/lib64/icuin.lib" "${blackout_icu_SOURCE_DIR}/lib64/icuuc.lib")
foreach(library IN LISTS libraries)
    target_link_libraries(blackout-runtime-module PRIVATE "${BLACKOUT_FFMPEG_SDK}/lib/${library}.lib")
endforeach()

add_subdirectory(src/core)
add_subdirectory(src/symbols)
add_subdirectory(src/ui)
add_subdirectory(src/i18n)
add_subdirectory(src/decoders)
add_subdirectory(src/audio)
add_subdirectory(src/display)
add_subdirectory(src/input)
add_subdirectory(src/simulation)
add_subdirectory(src/interface)
add_subdirectory(src/truetype)
add_subdirectory(src/cinematics)
add_subdirectory(src/runtime)
