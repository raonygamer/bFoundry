#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/Animation.hpp>
#include <foundry/ui/widgets/Component.hpp>

#include <functional>

namespace foundry::ui::widgets
{
    // Moves one of the widget's properties from where it is when the tween starts to To, over
    // Seconds after Delay, then calls OnDone and removes itself.
    class FOUNDRY_API Tween : public Component
    {
    public:
        Tween(Property property, float to, float seconds, Easing easing = Easing::OutCubic) noexcept :
            Target(property),
            To(to),
            Seconds(seconds),
            Curve(easing)
        {
        }

        Property Target;
        float To;
        float Seconds;
        Easing Curve;
        float Delay = 0.f;
        std::function<void(Widget&)> OnDone;

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        bool m_Started = false;
        float m_From = 0.f;
        float m_Elapsed = 0.f;
    };
}
