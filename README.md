# Blackout UI

Native Flash clip inspection, layout and visibility tools.

Clone this repository beside the Blackout branch of BLACK-XBERecomp. Configure and build the game using its usual CMake preset. The build stages this package under `mods/blackout-ui/` beside the executable. Enable it in the native MODS menu.

Install and enable Blackout Core first. Acquire the service named by `blackout::NativeUIService` and keep the lease while calling it. Use live native Flash clip addresses on the game UI thread. Look them up again after a page change. Positions use the clip parent’s coordinate system.
