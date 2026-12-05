#include "fixes/LoaderWait.hpp"

#include "Runner.hpp"
#include "game/CodeSearch.hpp"
#include "game/CodeSite.hpp"

#include <blackout/HookGroup.hpp>

#include <array>

namespace blackout::fixes
{
    namespace
    {
        // void stdcall (one argument), called at the end of each frame. Reads the world at
        // World::Current; while its loader works, Sleep(16) or Sleep(6) (0x1F9183, 0x1F9190),
        // and otherwise Sleep(1) on every third call (0x1F9195 to the ret 4).
        constexpr game::CodeSite s_WaitForLoader{ 0x001F9130, "8B 0D ? ? ? ? 85 C9 74 5B 83 B9" };
    }

    void skipLoaderWait(HookGroup& hooks)
    {
        constexpr std::array sites{ s_WaitForLoader };
        if (game::present(game::CodeSearch(*runner().Recompiler), "the loader's wait", sites))
        {
            // In place of the wait, which it never calls.
            hooks.hookFunction(s_WaitForLoader.Address, [](bjit::CallFrame&)
            {
            }, bjit::CallingConvention::Stdcall, 1);
        }
    }
}
