# Blackout Interface

Blackout Interface presents subtitles, input-specific button prompts and the trigger HUD. It also controls menu presentation, including interpolation of native movie clips and title transitions. Its background pause setting suspends game audio when focus moves away.


The title screen displays `XBERv3` above `BLACKOUT`. Both lines follow the native title transition.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-interface`. The build writes `blackout-interface@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
