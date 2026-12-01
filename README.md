# Blackout Audio

Choose Automatic, Mono, 2.0 Stereo, or 5.1 Surround under Options → Sound Setup → Audio Output. Automatic follows the speaker layout reported by the output device.

Blackout Audio ships with the default game distribution and stays enabled. To update it, import a newer `.bmod` through the Mods menu and restart. Standalone packages use the same always-active setting.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-audio`. The build writes `blackout-audio@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
