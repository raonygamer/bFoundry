#include <foundry/fixes/LoaderWait.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>

#include <cstdint>

namespace foundry::fixes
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
