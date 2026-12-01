# Blackout Runtime

Blackout Runtime provides module discovery, dependency ordering, activation, events, service ownership and package imports. It supplies the Mods page through Blackout UI.

At startup the host inspects immediate children of `mods/` and `mods/bundled/` for `"is_runtime": true`. It loads a candidate’s `mod.dll` and negotiates the versioned `BlackoutQueryRuntime` interface. The selected runtime registers its own manifest, skips other runtime candidates and resolves the required dependency chain for its UI. Remaining bundled modules initialize before ordinary modules, subject to required dependencies.

External versions of the same runtime follow semantic version precedence, with the bundled version winning ties and an explicitly selected version taking precedence. The runtime remains active throughout the game session.

Runtime 1.2 uses SafetyHook at the recompilation’s indirect-call dispatcher to support guest-callable native callbacks. The original dispatcher handles ordinary game calls. Callback addresses are issued on demand and stay unique for the lifetime of the process. The SDK takes a typed host function and returns a four-byte function address for the guest and a registration handle for the mod. Retiring a registration preserves its guest return convention and keeps the module resident until active calls return. The host SDK guide includes a complete example using a translated game routine. [Native mod guide](https://github.com/raonygamer/blackout/blob/main/docs/native-mods.md)

## Building the package

This always-active module ships in the Blackout baseline. The host and the collection both pin this repository as a submodule.

From a configured [blackout](https://github.com/raonygamer/blackout) checkout, build just this module with `cmake --build out/build/linux-release --target blackout-runtime`. The build writes `blackout-runtime@<version>.bmod` in the build directory. Import the archive from **Options → Mods**.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
