#include <blackout/fixes/LoaderWait.hpp>

#include <blackout/GSymbol.hpp>
#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>

#include <cstdint>

namespace blackout::fixes
{
    namespace
    {
        // Its one argument is not known yet.
        using WaitForLoader = void(std::uint32_t);
    }

    void skipLoaderWait(HookGroup& hooks, const GSymbolTable& symbols)
    {
        // In place of the wait, which it never calls.
        if (!hooks.hookFunction(symbols.function<WaitForLoader>("World::waitForLoader"), [](GOriginal<WaitForLoader>&, std::uint32_t)
        {
        }, bjit::CallingConvention::Stdcall))
        {
            Logger::warn("the loader's wait left out: World::waitForLoader is not named");
        }
    }
}
