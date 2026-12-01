target_sources(blackout-runtime-module PRIVATE
    Decoders.cpp
    video/VideoStream.cpp
    video/unix/WineVideo.cpp
    audio/AudioStream.cpp
    media/PacketReader.cpp
    video/d3d/D3D12VideoConverter.cpp
    video/d3d/D3D12Pipeline.cpp
    video/d3d/DecoderSelection.cpp
)
