#include <blackout/fixes/LoaderWait.hpp>

#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>
#include <blackout/black/Black.hpp>

#include <cstdint>

namespace blackout::fixes
{
    void skipLoaderWait(HookGroup& hooks)
    {
        // In place of the wait, which it never calls.
        if (!hooks.hookFunction(black::World::waitForLoader, [](GOriginal<void(std::uint32_t)>&, std::uint32_t)
        {
        }))
        {
            Logger::warn("fixes: loader wait disabled: World::waitForLoader not found");
        }
    }
}
