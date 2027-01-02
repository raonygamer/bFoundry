#include <foundry/display/SceneDriver.hpp>

#include <foundry/black/Display.hpp>
#include <foundry/black/SceneEffects.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/host/Context.hpp>

namespace foundry::display
{
    bool InstallSceneDriver(host::Context& session, hooks::OwnedHookGroup& hooks, SceneReady ready)
    {
        // Leave the visibility walk, after-world debug hook, effect updates and camera teardown in title code.
        constexpr game::CodeSite Main = { 0x001EE8E7, "F3 0F 10 05 ? ? ? ? 8D 44 24 20 F3 0F 11 44 24 20 F3 0F 11 44 24 24" };
        constexpr game::CodeSite Guides = { 0x001EE950, "A1 ? ? ? ? 83 B8 D4 30 08 00 01 74 2A 8A 88 B9 E2 04 00" };
        constexpr game::CodeSite Lists = { 0x001EE955, "83 B8 D4 30 08 00 01 74 2A 8A 88 B9 E2 04 00 8B 35 ? ? ? ? 80 F9 03" };
        constexpr game::CodeSite Particles = { 0x001EE9AA, "8B 15 ? ? ? ? 52 E8 ? ? ? ? 8B 7D 08 8B 87 80 5B 00 00" };
        constexpr game::CodeSite Details = { 0x001EEA35, "8B 35 ? ? ? ? 8B 15 ? ? ? ? 8B BA 90 D5 00 00 8B DE 81 C6 30 30 03 00" };
        constexpr game::CodeSite Update = { 0x001EEAE0, "8B 35 ? ? ? ? 8D 8E 20 2B 08 00 C7 05 ? ? ? ? 00 00 00 00 E8" };
        constexpr game::CodeSite Finish = { 0x001EEB01, "A1 ? ? ? ? 39 B8 D4 30 08 00 75 29 8A 88 B9 E2 04 00" };
        constexpr game::CodeSite End = { 0x001EEB49, "8B 15 ? ? ? ? 8B 82 90 D5 00 00 50 E8 ? ? ? ? A1" };
        constexpr std::array Sites = { Main, Guides, Lists, Particles, Details, Update, Finish, End };
        if (!ready || !black::Display::Current || !black::SceneEffects::Current || !black::FogSettings::Current ||
            !game::Present(game::CodeSearch(*session.Runner.Machine), "native scene driver", Sites))
            return false;

        const auto bind = [&](game::CodeSite begin, game::CodeSite end, SceneSchedule::Input input)
        {
            hooks.HookInstruction(begin.Address, [ready, input, resume = end.Address](bjit::hook::InstructionContext& context)
            {
                auto* display = black::Display::Get();
                const auto effects = *black::SceneEffects::Current;
                if (display && effects)
                    ready(input, *display, *effects);
                context.ContinueAt(resume);
            });
        };
        bind(Main, Guides, SceneSchedule::MainCamera);
        bind(Lists, Particles, SceneSchedule::Geometry);
        bind(Details, Update, SceneSchedule::Details);
        bind(Finish, End, SceneSchedule::Foreground);
        return true;
    }
}
