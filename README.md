# Blackout Display

Open Picture Setup under Options in the title or pause menu. It provides monitor selection, display mode, output and render resolution, field of view, viewmodel field of view, VSync, HDR and the frame-rate cap.

Press the Apply binding in the footer to commit pending monitor, mode and output resolution changes. The default is F on keyboard, X on Xbox and Square on PlayStation. The Defaults binding resets display and camera settings. It defaults to R, Y and Triangle, respectively. Leaving the page discards those pending edits. Camera and presentation controls that support live updates apply as you change them.

The game includes an always-active baseline in `mods/bundled/blackout-display`. A compatible external version is selected through the Blackout loader. Build the `blackout-display` CMake target from the host checkout to generate the versioned module archive.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-display`. The build writes `blackout-display@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
