#include <foundry/ui/FrameEnd.hpp>

#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/Logger.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace foundry::ui
{
    namespace
    {
        // The game's loop at the frame's end, once the scene is finished and before the
        // display: call the scene's finish; mov eax, [display]; call.
        constexpr game::CodeSite SceneFinished = { 0x0020F8BA, "E8 ? ? ? ? A1 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 8B" };
        constexpr bjit::guest::Address AfterFinish = 5;
    }

    FrameEnd::FrameEnd(bjit::guest::Machine& recompiler) :
        m_Hooks(recompiler)
    {
        constexpr std::array Sites = { SceneFinished };
        m_Present = game::present(game::CodeSearch(recompiler), "the frame's end", Sites);
        if (!m_Present)
        {
            return;
        }
        m_Hooks.hookInstruction(SceneFinished.Address + AfterFinish, [this](bjit::hook::InstructionContext&)
        {
            for (const Entry& handler : m_Handlers)
            {
                handler.Run();
            }
        });
    }

    bool FrameEnd::add(std::string_view needs, Handler handler, Layer layer)
    {
        if (!m_Present)
        {
            Logger::warn("ui: {} disabled: frame end not hooked", needs);
            return false;
        }
        const auto after = std::ranges::upper_bound(m_Handlers, layer, {}, &Entry::On);
        m_Handlers.insert(after, { layer, std::move(handler) });
        return true;
    }
}
