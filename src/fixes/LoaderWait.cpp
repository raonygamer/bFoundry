#include <foundry/fixes/LoaderWait.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/black/Game.hpp>

#include <cstdint>

namespace foundry::fixes
{
    void SkipLoaderWait(HookGroup& hooks)
    {
        // In place of the wait, which it never calls.
        if (!hooks.HookFunction(black::World::WaitForLoader, [](GOriginal<void(std::uint32_t)>&, std::uint32_t)
        {
        }))
        {
            Logger::Warn("fixes: loader wait disabled: World::waitForLoader not found");
        }
    }
}
