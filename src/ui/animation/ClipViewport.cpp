#include <foundry/ui/animation/ClipViewport.hpp>

namespace foundry::ui::animation
{
    namespace
    {
        constexpr float Tolerance = .001f; ///< Margin in holder units for rounding at either edge.
    }

    ClipViewport* ClipViewport::Active = nullptr;

    bool ClipViewport::Range::Contains(float y) const noexcept
    {
        return y >= First - Tolerance && y <= Last + Tolerance;
    }

    ClipViewport::~ClipViewport()
    {
        if (Active == this)
        {
            Active = nullptr;
        }
    }

    void ClipViewport::Bind(GPointer<apt::CIH> container)
    {
        if (holder != container)
        {
            holder = container;
            parts.clear();
        }
        Active = this;
    }

    bool ClipViewport::Place(GPointer<apt::CIH> clip, Range range, float contentX)
    {
        parts.insert_or_assign(clip.GetAddress(), Part{ clip->Data, range, contentX });
        return range.Contains(clip->Matrix.Y);
    }

    const ClipViewport::Part* ClipViewport::Find(GPointer<const apt::CIH> clip) noexcept
    {
        if (!Active || clip->Parent != Active->holder)
        {
            return nullptr;
        }
        const auto part = Active->parts.find(clip.GetAddress());
        return part != Active->parts.end() && part->second.Data == clip->Data ? &part->second : nullptr;
    }
}
