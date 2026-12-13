#include <foundry/ui/FrameEnd.hpp>

#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/Logger.hpp>

#include <runner/platform/ThreadName.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace foundry::ui
{
    namespace
    {
        /// A thread earns the title role on its first visit to the frame hook.
        thread_local bool Identified = false;

        /// The game's loop at the frame's end, once the scene is finished and before the
        /// display.
        ///
        /// @note BLACK: call the scene's finish; mov eax, [display]; call, at 0x0020F8BA.
        constexpr game::CodeSite SceneFinished = { 0x0020F8BA, "E8 ? ? ? ? A1 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 8B" };
        /// The length of the call to the scene's finish, which the hook goes after.
        constexpr bjit::guest::Address AfterFinish = 5;
    }

    FrameEnd::FrameEnd(bjit::guest::Machine& machine) :
        hooks(machine)
    {
        constexpr std::array Sites = { SceneFinished };
        present = game::Present(game::CodeSearch(machine), "the frame's end", Sites);
        if (!present)
        {
            return;
        }
        hooks.HookInstruction(SceneFinished.Address + AfterFinish, [this](bjit::hook::InstructionContext&)
        {
            if (!Identified)
            {
                runner::platform::IdentifyThisThread("Title Thread");
                Identified = true;
            }
            for (const Entry& handler : handlers)
            {
                handler.Run();
            }
        });
    }

    bool FrameEnd::Add(std::string_view needs, Handler handler, Layer layer)
    {
        if (!present)
        {
            Logger::Warn("ui: {} disabled: frame end not hooked", needs);
            return false;
        }
        const auto after = std::ranges::upper_bound(handlers, layer, {}, &Entry::On);
        handlers.insert(after, { layer, std::move(handler) });
        return true;
    }
}
