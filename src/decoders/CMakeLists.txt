add_library(blackout-decoder-objects OBJECT
    Decoders.cpp
    video/VideoStream.cpp
    video/unix/WineVideo.cpp
    audio/AudioStream.cpp
    media/PacketReader.cpp
    video/d3d/D3D12VideoConverter.cpp
    video/d3d/D3D12Pipeline.cpp
    video/d3d/DecoderSelection.cpp
)

target_link_libraries(blackout-decoder-objects PRIVATE Blackout::SDK PUBLIC d3d12 d3dcompiler)
target_include_directories(blackout-decoder-objects PRIVATE "${BLACKOUT_FFMPEG_SDK}/include")
foreach(library IN LISTS libraries)
    target_link_libraries(blackout-decoder-objects PUBLIC "${BLACKOUT_FFMPEG_SDK}/lib/${library}.lib")
endforeach()
target_link_libraries(blackout-runtime-module PRIVATE blackout-decoder-objects)
