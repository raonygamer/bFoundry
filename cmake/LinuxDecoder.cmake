set(BLACKOUT_LINUX_FFMPEG_SDK "" CACHE PATH "Extracted Linux x86-64 FFmpeg shared SDK")
if(NOT BLACKOUT_LINUX_FFMPEG_SDK)
    include(FetchContent)
    FetchContent_Declare(blackout_linux_ffmpeg
        URL https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/autobuild-2026-11-30-12-45/ffmpeg-n8.1.3-1018-g945159fc5b-linux64-lgpl-shared-8.1.tar.xz
        URL_HASH SHA256=179ac9ed630bb93420b17fd21a4c790cf32e10e6a171ea40decff096d103f727)
    FetchContent_MakeAvailable(blackout_linux_ffmpeg)
    set(BLACKOUT_LINUX_FFMPEG_SDK "${blackout_linux_ffmpeg_SOURCE_DIR}")
endif()
set(linux_lib_dir "${BLACKOUT_LINUX_FFMPEG_SDK}/lib")
foreach(soname IN ITEMS libavformat.so.62 libavcodec.so.62 libavutil.so.60 libswresample.so.6)
    list(APPEND linux_libraries "${linux_lib_dir}/${soname}")
endforeach()

# Native Windows builders can use the companion produced by a Linux packaging build.
set(BLACKOUT_LINUX_COMPANION "" CACHE FILEPATH "Prebuilt x86-64 BlackoutDecoders.so from this module revision")
set(linux_companion "${CMAKE_CURRENT_BINARY_DIR}/BlackoutDecoders.so")
if(BLACKOUT_LINUX_COMPANION)
    add_custom_command(OUTPUT "${linux_companion}" DEPENDS "${BLACKOUT_LINUX_COMPANION}"
        COMMAND "${CMAKE_COMMAND}" -E copy "${BLACKOUT_LINUX_COMPANION}" "${linux_companion}" VERBATIM)
else()
    find_program(BLACKOUT_LINUX_CXX NAMES x86_64-linux-gnu-g++ REQUIRED NO_CMAKE_FIND_ROOT_PATH)
    set(linux_sources src/decoders/video/linux/VAAPIStream.cpp src/decoders/video/linux/UnixCalls.cpp src/decoders/media/PacketReader.cpp)
    set(linux_headers src/decoders/video/linux/VAAPIStream.hpp src/decoders/video/unix/NativeVideoABI.hpp src/decoders/media/PacketReader.hpp)
    # Inherited DT_RPATH also resolves FFmpeg's transitive dependencies in this package.
    add_custom_command(OUTPUT "${linux_companion}" DEPENDS ${linux_sources} ${linux_headers} ${linux_libraries}
        COMMAND "${BLACKOUT_LINUX_CXX}" -std=c++23 -O2 -fPIC -fvisibility=hidden -shared
            "-I${BLACKOUT_LINUX_FFMPEG_SDK}/include" ${linux_sources} "-L${linux_lib_dir}"
            "-Wl,-rpath-link,${linux_lib_dir}" "-Wl,--disable-new-dtags,-rpath,$ORIGIN"
            -Wl,-z,defs -lavformat -lavcodec -lavutil -o "${linux_companion}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" VERBATIM)
endif()
