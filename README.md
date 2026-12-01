# Blackout Core

Blackout Core provides checked reads of guest memory. Acquire `blackout::CoreService` from `<blackout/Core.hpp>` and use `readValue` for a trivially copyable type or `readSymbol` for a named symbol and byte offset. Both return whether the read succeeded. Keep the service lease for the duration of the call.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-core`. The build writes `blackout-core@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
