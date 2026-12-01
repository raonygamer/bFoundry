# Blackout UI

Native Flash clip inspection, layout and visibility tools.


Blackout UI depends on Blackout Core. Acquire the service named by `blackout::NativeUIService` and keep the lease while calling it. Use live native Flash clip addresses on the game UI thread. Look them up again after a page change. Positions use the clip parent’s coordinate system.

Feature modules can publish a native options screen with `blackout::ValueScreen` from `<blackout/ValueScreen.hpp>`. Supply the ordered controls and their value implementation. The shared list uses the active title or pause menu, aligns labels left and values right at the native type size, rolls overflowing text while focused, scrolls through longer lists, and returns focus to the category that opened it.

Publish `blackout::OptionActions` under a screen ID to add Apply and Defaults to its native button legend. The provider supplies localized labels, availability and callbacks. The legend follows the active input device and controller mapping. The keyboard bindings can be changed with `menu_apply_key` and `menu_defaults_key` in `black.toml`.

Use `blackout::OptionGroup` from `<blackout/OptionGroup.hpp>` to add a category to the original Options menu. Each `OptionLink` supplies a row label and either a child screen ID or an action callback. Publish child screens first, then publish the group with its title, service ID and menu order. Blackout UI handles the native page transition and restores focus to the selected row when the player presses Back.

Publish a `blackout::SharedOptions` contribution to add value controls to a shared category. Contributors use the same stable category ID, such as `general`, and their own setting providers. Blackout UI orders rows by their declared order and stable ID. Removing a contribution leaves other modules’ rows available. The category disappears when its last row is removed.

The root Options list is composed by Blackout UI. It adds registered destinations to the retail focus ring and keeps the stock controls, attached sliders, labels, and module entries in one scrolling list. Selection uses the movie's own button actions in both the front end and the pause menu.

The Flash renderer presents one native animation interval behind the game clock. It samples the clip transform and colour channels, including changes made by input scripts between native ticks. Each display draw interpolates at the accumulated movie time and restores the live game state afterward.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-ui`. The build writes `blackout-ui@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
