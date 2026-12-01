# Blackout Display

Open Picture Setup under Options in the title or pause menu. It provides monitor selection, display mode, output and render resolution, field of view, viewmodel field of view, VSync, HDR and the frame-rate cap.

Select Apply to commit pending window changes. Leaving the page discards those pending edits. Camera and presentation controls that support live updates apply as you change them.

The game includes an always-active baseline in `mods/bundled/blackout-display`. A compatible external version is selected through the Blackout loader. Build the `blackout-display` CMake target from the host checkout to generate the versioned module archive.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-display`. The build writes `blackout-display@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.
