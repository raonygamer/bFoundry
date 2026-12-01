# Blackout Symbols

Publishes names for the retail movie player, heap and Direct3D texture binding functions in the US executable. The movie functions are `loadGameMovie`, `prepareGameMoviePath`, and `openGameMovieStream`. The heap functions are `crtMalloc`, `crtRealloc`, and `crtFree`. Each function also resolves by its recompiler export spelling, such as `__imp__sub_000D3620`. These descriptive names are inferred from the game code.

| Class-qualified name | Guest inputs |
| --- | --- |
| `MoviePlayer::prepareGameMoviePath` | ESI holds the player, EDI holds the filename stem, and the caller supplies two additional stack words. |
| `Movie::loadGameMovie` | EDI holds the inner movie object. The caller also supplies register and stack arguments. |
| `MovieStream::open` | Stack arguments supply flags, the path and an output pointer. |
| `GraphicsDevice::setTexture` | The guest stack supplies the texture stage and the Xbox texture header. The short alias is `setDeviceTexture`. |
| `CRT::malloc`, `CRT::realloc`, `CRT::free` | Stack arguments follow the guest CRT conventions. |

The class names describe inferred ownership. The two receiver-based movie functions require register-aware calls. The short aliases and recompiler exports resolve to the same guest addresses as the class-qualified names.

## Disc and guest revisions

The US-targeted host accepts the US disc directly and converts the supported European executable to the US image before boot. Both discs use the US column for hooks. The raw European column records addresses in the original European executable for developers working directly with that revision.

| Function | US guest address | Raw European guest address |
| --- | --- | --- |
| `MoviePlayer::prepareGameMoviePath` | `0x001F3630` | `0x001F3660` |
| `Movie::loadGameMovie` | `0x000D3620` | `0x000D3620` |
| `MovieStream::open` | `0x0023EC4D` | `0x0023EC6D` |
| `CRT::malloc` | `0x000A1E2F` | `0x000A1E2F` |
| `CRT::realloc` | `0x000A394A` | `0x000A394A` |
| `CRT::free` | `0x000A3791` | `0x000A3791` |
| `GraphicsDevice::setTexture` | `0x0026B370` | `0x0026B390` |

The original executable SHA-1 is `796ad8369354e48aa15644d4707dd70bd3bc3b4c` for Europe and `c5bfed25449c8212d7a976f15246e87ead57713f` for the US. Hosts providing `game.image.1` expose both the original and loaded executable hashes through `<blackout/GameImage.hpp>`.

Mods that use these names at startup should declare a required dependency on `blackout-symbols`. Use `^1.0.3` when relying on the texture-binding symbol introduced in 1.0.3.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-symbols`. The build writes `blackout-symbols@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
