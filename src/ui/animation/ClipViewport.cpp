#include <blackout/ui/animation/ClipViewport.hpp>

namespace blackout::ui::animation
{
    namespace
    {
        constexpr float Tolerance = .001f;
    }

    ClipViewport* ClipViewport::s_Active = nullptr;

    bool ClipViewport::Range::contains(float y) const noexcept
    {
        return y >= First - Tolerance && y <= Last + Tolerance;
    }

    ClipViewport::~ClipViewport()
    {
        if (s_Active == this)
        {
            s_Active = nullptr;
        }
    }

    void ClipViewport::bind(GPointer<apt::CIH> holder)
    {
        if (m_Holder != holder)
        {
            m_Holder = holder;
            m_Parts.clear();
        }
        s_Active = this;
    }

    bool ClipViewport::place(GPointer<apt::CIH> clip, Range range, float contentX)
    {
        m_Parts.insert_or_assign(clip.address(), Part{ clip->Data, range, contentX });
        return range.contains(clip->Matrix.Y);
    }

    const ClipViewport::Part* ClipViewport::find(GPointer<const apt::CIH> clip) noexcept
    {
        if (!s_Active || clip->Parent != s_Active->m_Holder)
        {
            return nullptr;
        }
        const auto part = s_Active->m_Parts.find(clip.address());
        return part != s_Active->m_Parts.end() && part->second.Data == clip->Data ? &part->second : nullptr;
    }
}
