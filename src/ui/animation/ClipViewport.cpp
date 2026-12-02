#include "ClipViewport.hpp"

namespace ui
{
    ClipViewport* ClipViewport::s_Active{};

    bool ClipViewport::Range::contains(float y) const
    {
        return y >= First - .001f && y <= Last + .001f;
    }

    ClipViewport::~ClipViewport()
    {
        if (s_Active == this)
            s_Active = nullptr;
    }

    void ClipViewport::bind(Clip holder)
    {
        if (m_Holder != holder)
        {
            m_Holder = holder;
            m_Parts.clear();
        }
        s_Active = this;
    }

    bool ClipViewport::place(Clip clip, Range range, float contentX)
    {
        m_Parts.insert_or_assign(clip.address(), Part{ clip->Data.address(), range, contentX });
        return range.contains(clip->Transform.Y);
    }

    const ClipViewport::Part* ClipViewport::find(Clip clip)
    {
        if (!s_Active || clip->Parent != s_Active->m_Holder)
            return nullptr;
        const auto& parts = s_Active->m_Parts;
        const auto part = parts.find(clip.address());
        return part != parts.end() && part->second.Data == clip->Data.address() ? &part->second : nullptr;
    }
}
