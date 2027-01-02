# BLACK symbols

This C++17 header package contains the USA addresses, registry names and signature evidence used by the engine. Include [black/Symbols.hpp](include/black/Symbols.hpp) directly or use the CMake target. The package has no library or loader dependency.

```cmake
add_subdirectory(symbols)
target_link_libraries(Example PRIVATE BLACK::Symbols)
```

In a Foundry mod, link the standalone SDK too. A mod can pin its own copy of this directory. Publish a service from a separate mod when several consumers need shared state or behavior.

```cpp
#include <black/Symbols.hpp>
#include <foundry/Game.hpp>

// Inside OnLoad
const auto& lookup = services.Get<foundry::Symbols>();
const auto think = lookup.Resolve(black::symbols::AIBrain::Think);
if (!think)
    throw std::runtime_error("unexpected AI code");
```

A new entry only needs a local definition. Pass the same description to Resolve. The operation leaves the runtime registry unchanged. Verify instruction bytes before hooking. An empty Code field only requests address translation. Function signatures, register conventions and typed engine bindings live with the code calling them.
