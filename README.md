# Blackout Core

Common Blackout services for working with guest symbols and memory.


## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-core`. The build writes `blackout-core@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.
