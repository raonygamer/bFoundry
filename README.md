# Blackout Runtime

Blackout Runtime provides module discovery, dependency ordering, activation, events, service ownership and package imports. It supplies the Mods page through Blackout UI.

At startup the host inspects immediate children of `mods/` and `mods/bundled/` for `"is_runtime": true`. It loads a candidate’s `mod.dll` and negotiates the versioned `BlackoutQueryRuntime` interface. The selected runtime registers its own manifest, skips other runtime candidates and resolves the required dependency chain for its UI. Remaining bundled modules initialize before ordinary modules, subject to required dependencies.

External versions of the same runtime follow semantic version precedence, with the bundled version winning ties and an explicitly selected version taking precedence. The runtime remains active throughout the game session.

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-runtime`. The build writes `blackout-runtime@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.
