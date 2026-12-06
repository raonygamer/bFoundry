#include <foundry/ui/widgets/Animation.hpp>

#include <algorithm>

namespace foundry::ui::widgets
{
    float ease(Easing easing, float progress) noexcept
    {
        const float p = std::clamp(progress, 0.f, 1.f);
        switch (easing)
        {
        case Easing::Linear:
            return p;
        case Easing::InCubic:
            return p * p * p;
        case Easing::OutCubic: {
            const float rest = 1.f - p;
            return 1.f - rest * rest * rest;
        }
        case Easing::InOutCubic: {
            if (p < 0.5f)
            {
                return 4.f * p * p * p;
            }
            const float rest = -2.f * p + 2.f;
            return 1.f - rest * rest * rest * 0.5f;
        }
        case Easing::OutBack: {
            constexpr float Overshoot = 1.70158f;
            const float rest = p - 1.f;
            return 1.f + (Overshoot + 1.f) * rest * rest * rest + Overshoot * rest * rest;
        }
        }
        return p;
    }
}
