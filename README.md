# Blackout Decoders

Acquire the decoder service from Blackout and open a UTF-8 media path. Each stream owns its decoder. Serialize operations on one stream and keep the service lease alive until its streams and frame storage have been released.

| Service | SDK header | Output |
| --- | --- | --- |
| `blackout-decoders.video.2` | `<blackout/VideoDecoder.hpp>` | Timestamped D3D12 textures or BGRA, stream properties, seeking in milliseconds |
| `blackout-decoders.video.1` | `<blackout/VideoDecoder.hpp>` | Timestamped BGRA, rewind |
| `blackout-decoders.audio.1` | `<blackout/AudioDecoder.hpp>` | Interleaved float PCM, sample rate, channel layout, seeking in microseconds |

Video requires a working hardware decoder. The module tries D3D12VA on the render device, D3D11VA and DXVA2. Under Wine it can then load the bundled Linux companion through Wine's named Unix library interface. The companion runs in the game process and decodes with native FFmpeg and VA-API. When all backends fail, the video API reports unavailability. Audio streams remain independent.

The D3D12VA path can sample the decoder surface on the render device. The VA-API path transfers the decoded planes into reusable system memory. For NV12 input, the worker uploads those planes once and converts them into a D3D12 texture on the GPU. Renderers can reuse that texture across draws.

For buffered output, initialize each storage slot to zero and supply a pixel reservation callback. Reuse a slot after all draws that reference it have finished. Release its opaque storage using the returned destructor. Audio frames and legacy BGRA frames remain valid until the next call on that stream.

The Windows x64 build uses FFmpeg shared libraries. Set `BLACKOUT_FFMPEG_SDK` to an extracted shared SDK or let CMake fetch the pinned LGPL build. The package includes the required DLLs and their license. [Binary build and build scripts](https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/tag/autobuild-2026-11-30-12-45) · [FFmpeg source](https://github.com/FFmpeg/FFmpeg/commit/945159fc5b)

The universal package also includes the matching Linux x86-64 FFmpeg libraries and `BlackoutDecoders.so`. A Linux build uses an x86-64 Linux C++23 compiler to build the companion and the Windows toolchain to build the PE. Set `BLACKOUT_LINUX_FFMPEG_SDK` to use an extracted SDK, or let CMake fetch the pinned release. Other build hosts can supply the same revision's Linux artifact through `BLACKOUT_LINUX_COMPANION`. The user's graphics driver supplies VA-API at runtime.

## Building the package

The maintained source for this optional module is in [Blackout Mods](https://github.com/raonygamer/blackout-mods/tree/main/packages/blackout-decoders).

From a configured [blackout-mods](https://github.com/raonygamer/blackout-mods) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-decoders`. The build writes `blackout-decoders@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
