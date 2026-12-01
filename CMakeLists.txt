set(BLACKOUT_FFMPEG_SDK "" CACHE PATH "Extracted Windows x64 FFmpeg shared SDK")
if(NOT BLACKOUT_FFMPEG_SDK)
    include(FetchContent)
    FetchContent_Declare(blackout_ffmpeg
        URL https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/autobuild-2026-11-30-12-45/ffmpeg-n8.1.3-1018-g945159fc5b-win64-lgpl-shared-8.1.zip
        URL_HASH SHA256=ee25bbe9f737686b2184ff119cada3f3db3371e73d9a5839c63feaee84537d4e)
    FetchContent_MakeAvailable(blackout_ffmpeg)
    set(BLACKOUT_FFMPEG_SDK "${blackout_ffmpeg_SOURCE_DIR}")
endif()
set(libraries avformat avcodec swscale avutil swresample)
set(payload "${BLACKOUT_FFMPEG_SDK}/LICENSE.txt")
foreach(library IN LISTS libraries)
    file(GLOB dll "${BLACKOUT_FFMPEG_SDK}/bin/${library}-*.dll")
    list(LENGTH dll matches)
    if(NOT matches EQUAL 1)
        message(FATAL_ERROR "Expected one ${library} DLL in ${BLACKOUT_FFMPEG_SDK}/bin")
    endif()
    list(APPEND payload "${dll}")
endforeach()
include(cmake/LinuxDecoder.cmake)
blackout_add_package(blackout-decoders src/Mod.cpp src/video/VideoStream.cpp
    src/video/unix/WineVideo.cpp
    src/audio/AudioStream.cpp src/media/PacketReader.cpp
    src/video/d3d/D3D12VideoConverter.cpp
    src/video/d3d/D3D12Pipeline.cpp src/video/d3d/DecoderSelection.cpp
    RUNTIME_FILES ${payload} ${linux_libraries}
    GENERATED_RUNTIME_FILES "${linux_companion}")
target_include_directories(blackout-decoders-module PRIVATE "${BLACKOUT_FFMPEG_SDK}/include")
foreach(library IN LISTS libraries)
    target_link_libraries(blackout-decoders-module PRIVATE "${BLACKOUT_FFMPEG_SDK}/lib/${library}.lib")
endforeach()

target_link_libraries(blackout-decoders-module PRIVATE d3d12 dxgi d3dcompiler)
