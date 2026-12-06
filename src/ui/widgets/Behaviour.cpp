#include <foundry/ui/widgets/Behaviour.hpp>

#include <foundry/ui/widgets/Widget.hpp>

namespace foundry::ui::widgets
{
    void Behaviour::update(const scene::FrameTime& time, scene::SceneInput& input)
    {
        if (Run)
        {
            Run(widget(), time, input);
        }
    }
}
