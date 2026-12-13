#include <foundry/debug/MissionTools.hpp>

#include <foundry/ui/FrameEnd.hpp>

#include <utility>

namespace foundry::debug
{
    MissionTools::MissionTools(bjit::guest::Machine& machine, ui::FrameEnd& frameEnd, runner::Input* input, input::Controls* controls, std::function<bool()> held) :
        camera(input, controls, std::move(held)),
        player(placement, camera),
        enemies(placement, camera),
        hooks(machine)
    {
        camera.Install(hooks);
        enemies.Install(hooks);
        frameEnd.Add("the debug overlay's mission tools", [this]
        {
            camera.Frame();
            player.Frame();
            enemies.Frame();
        });
    }
}
