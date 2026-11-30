# Blackout Decoders

Provides a host-side video decoder through `blackout-decoders.video.1`. Acquire the service from Blackout and include `<blackout/VideoDecoder.hpp>`. Open a UTF-8 file path, call `next` to receive timestamped BGRA frames, and close the stream before releasing the service. Each stream keeps a bounded demuxer, decoder and conversion buffer in host memory. Codec support comes from the packaged FFmpeg build, including H.264, HEVC and VP9.

The Windows x64 build uses FFmpeg shared libraries. Set `BLACKOUT_FFMPEG_SDK` to an extracted shared SDK or let CMake fetch the pinned LGPL build. The package includes the required DLLs and their license. [Binary build and build scripts](https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/tag/autobuild-2026-11-30-12-45) · [FFmpeg source](https://github.com/FFmpeg/FFmpeg/commit/945159fc5b)
