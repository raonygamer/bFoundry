#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/Component.hpp>

#include <functional>
#include <utility>

namespace foundry::ui::widgets
{
    // Runs a function each update, for what needs no component of its own.
    class FOUNDRY_API Behaviour : public Component
    {
    public:
        using Function = std::function<void(Widget&, const scene::FrameTime&, scene::SceneInput&)>;

        explicit Behaviour(Function function) :
            Run(std::move(function))
        {
        }

        Function Run;

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;
    };
}
