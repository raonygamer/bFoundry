# Blackout Interface

Native subtitles, button prompts, control HUD, frontend polish and background audio handling.


The title screen displays `XBERv3` above `BLACKOUT`. Both lines follow the native title transition.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-interface`. The build writes `blackout-interface@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.
