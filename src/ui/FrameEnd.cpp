#include <foundry/ui/FrameEnd.hpp>

#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/Logger.hpp>

#include <array>
#include <utility>

namespace foundry::ui
{
    namespace
    {
        // The game's loop at the frame's end, once the scene is finished and before the
        // display: call the scene's finish; mov eax, [display]; call.
        constexpr game::CodeSite SceneFinished = { 0x0020F8BA, "E8 ? ? ? ? A1 ? ? ? ? E8 ? ? ? ? A1 ? ? ? ? 8B" };
        constexpr bjit::Address AfterFinish = 5;
    }

    FrameEnd::FrameEnd(bjit::Recompiler& recompiler) :
        m_Hooks(recompiler)
    {
        constexpr std::array sites = { SceneFinished };
        m_Present = game::present(game::CodeSearch(recompiler), "the frame's end", sites);
        if (!m_Present)
        {
            return;
        }
        m_Hooks.hookInstruction(SceneFinished.Address + AfterFinish, [this](bjit::InstructionContext&)
        {
            for (const Handler& handler : m_Handlers)
            {
                handler();
            }
        });
    }

    bool FrameEnd::add(std::string_view needs, Handler handler)
    {
        if (!m_Present)
        {
            Logger::warn("ui: {} disabled: frame end not hooked", needs);
            return false;
        }
        m_Handlers.push_back(std::move(handler));
        return true;
    }
}
