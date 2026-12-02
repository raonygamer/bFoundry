#include "StageGeometry.hpp"
#include <algorithm>
#include <bit>
#include <blackout/MenuSurface.hpp>
#include <blackout/NativeStage.hpp>
#include <cmath>

namespace ui
{
    namespace
    {
        struct Stage
        {
            static constexpr blackout::GPointer<const float> HorizontalInset{ 0x295DA4 };
        };

    }

    float StageGeometry::horizontalInset()
    {
        return *Stage::HorizontalInset;
    }

    blackout::ClipTransform StageGeometry::parentTransform(blackout::movie::ClipHandle clip)
    {
        blackout::ClipTransform result{ 1, 0, 0, 1, 0, 0 };
        auto parent = clip->Parent;
        for (unsigned depth = 0; parent && depth < 32; ++depth, parent = parent->Parent)
        {
            const auto& m = parent->Transform;
            result = { m.A * result.A + m.C * result.B, m.B * result.A + m.D * result.B,
                       m.A * result.C + m.C * result.D, m.B * result.C + m.D * result.D,
                       m.A * result.X + m.C * result.Y + m.X, m.B * result.X + m.D * result.Y + m.Y };
        }
        return result;
    }

    void StageGeometry::place(std::uint32_t address, float x, float y, float scale)
    {
        blackout::movie::ClipHandle clip(address);
        if (!clip)
            return;
        const auto m = parentTransform(clip);
        const float det = m.A * m.D - m.B * m.C;
        if (std::abs(det) < .00001f)
            return;
        clip->Transform = { m.D * scale / det, -m.B * scale / det, -m.C * scale / det, m.A * scale / det,
                            (m.D * (x - m.X) - m.C * (y - m.Y)) / det, (m.A * (y - m.Y) - m.B * (x - m.X)) / det };
    }

    const blackout::NativeStage& StageGeometry::service()
    {
        static constexpr blackout::NativeStage s_Service{ place, [](std::uint32_t destination, std::uint32_t source, bool copyAlpha)
        {
            blackout::movie::ClipHandle clip(destination), original(source);
            if (!clip || !original)
                return;
            std::ranges::copy(original->Colours, clip->Colours);
            if (!copyAlpha)
                clip->Colours[0] = std::bit_cast<std::uint32_t>(1.f);
        }, [](std::uint32_t address, float r, float g, float b)
        {
            blackout::movie::ClipHandle clip(address);
            if (!clip)
                return;
            clip->Colours[1] = std::bit_cast<std::uint32_t>(r);
            clip->Colours[2] = std::bit_cast<std::uint32_t>(g);
            clip->Colours[3] = std::bit_cast<std::uint32_t>(b);
        } };
        return s_Service;
    }
}
