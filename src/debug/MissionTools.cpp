#include <foundry/debug/MissionTools.hpp>

#include <foundry/ui/FrameEnd.hpp>

#include <utility>

namespace foundry::debug
{
    MissionTools::MissionTools(bjit::guest::Machine& recompiler, ui::FrameEnd& frameEnd, runner::Input* input, input::Controls* controls, std::function<bool()> held) :
        m_Camera(input, controls, std::move(held)),
        m_Player(m_Placement, m_Camera),
        m_Enemies(m_Placement, m_Camera),
        m_Hooks(recompiler)
    {
        m_Camera.install(m_Hooks);
        m_Enemies.install(m_Hooks);
        frameEnd.add("the debug overlay's mission tools", [this]
        {
            m_Camera.frame();
            m_Player.frame();
            m_Enemies.frame();
        });
    }
}
