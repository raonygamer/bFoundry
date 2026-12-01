# Blackout Symbols

Publishes names for six guest functions in the US BLACK executable. The movie functions are `loadGameMovie`, `prepareGameMoviePath`, and `openGameMovieStream`. The heap functions are `crtMalloc`, `crtRealloc`, and `crtFree`. Each function also resolves by its recompiler export spelling, such as `__imp__sub_000D3620`. These descriptive names are inferred from the game code.

| Class-qualified name | Guest inputs |
| --- | --- |
| `MoviePlayer::prepareGameMoviePath` | ESI holds the player, EDI holds the filename stem, and the caller supplies two additional stack words. |
| `Movie::loadGameMovie` | EDI holds the inner movie object. The caller also supplies register and stack arguments. |
| `MovieStream::open` | Stack arguments supply flags, the path and an output pointer. |
| `CRT::malloc`, `CRT::realloc`, `CRT::free` | Stack arguments follow the guest CRT conventions. |

The class names describe inferred ownership. The two receiver-based movie functions require register-aware calls. The short aliases and recompiler exports resolve to the same guest addresses as the class-qualified names.

Mods that use its names at startup should declare a required dependency on `blackout-symbols` with a version range of `^1.0.0`.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-symbols`. The build writes `blackout-symbols@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.
