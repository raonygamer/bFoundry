# Blackout Symbols

Publishes names for six guest functions in the US BLACK executable. The movie functions are `loadGameMovie`, `prepareGameMoviePath`, and `openGameMovieStream`. The heap functions are `crtMalloc`, `crtRealloc`, and `crtFree`. Each function also resolves by its recompiler export spelling, such as `__imp__sub_000D3620`. These descriptive names are inferred from the game code.

Build this repository beside the Blackout host or through blackout-enhanced. Mods that use its names at startup should declare a required dependency on `blackout-symbols` with a version range of `^1.0.0`.
