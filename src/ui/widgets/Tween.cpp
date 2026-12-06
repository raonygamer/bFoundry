#include <foundry/ui/widgets/Tween.hpp>

#include <foundry/ui/widgets/Widget.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::widgets
{
    void Tween::update(const scene::FrameTime& time, scene::SceneInput&)
    {
        Widget& owner = widget();
        float delta = time.Delta;
        if (!m_Started)
        {
            if (Delay > delta)
            {
                Delay -= delta;
                return;
            }
            delta -= Delay;
            Delay = 0.f;
            m_From = owner.get(Target);
            m_Started = true;
        }
        m_Elapsed += delta;
        const float progress = Seconds > 0.f ? std::min(m_Elapsed / Seconds, 1.f) : 1.f;
        owner.set(Target, m_From + (To - m_From) * ease(Curve, progress));
        if (progress >= 1.f)
        {
            std::function<void(Widget&)> done = std::move(OnDone);
            OnDone = nullptr;
            owner.removeComponent(*this);
            if (done)
            {
                done(owner);
            }
        }
    }
}
