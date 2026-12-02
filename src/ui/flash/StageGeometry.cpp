#include "StageGeometry.hpp"
#include <algorithm>
#include <bit>
#include <blackout/GAllocator.hpp>
#include <blackout/GFunction.hpp>
#include <blackout/MenuSurface.hpp>
#include <blackout/NativeStage.hpp>
#include <cmath>

namespace ui
{
    namespace
    {
        blackout::GPointer<blackout::ClipBounds> s_Bounds;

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

    blackout::ClipBounds StageGeometry::parentBounds(blackout::movie::ClipHandle clip)
    {
        if (!clip)
            return {};
        if (!s_Bounds)
            s_Bounds = blackout::GAllocator::allocate<blackout::ClipBounds>();
        if (!s_Bounds)
            return {};
        static constexpr blackout::GFunction<void()> s_Measure{ 0xe9310 };
        s_Measure.withRegisters({ { blackout::GuestRegister::EAX, s_Bounds.address() }, { blackout::GuestRegister::ECX, clip.address() } });
        return *s_Bounds;
    }

    bool StageGeometry::stageBounds(blackout::movie::ClipHandle clip, float* out, bool ignoreSelf)
    {
        if (!clip || !out)
            return false;
        const auto b = parentBounds(clip);
        if (!s_Bounds || !(b.Right >= b.Left && b.Bottom >= b.Top))
            return false;
        const auto m = parentTransform(clip);
        const float x0 = m.A * b.Left, x1 = m.A * b.Right, y0 = m.C * b.Top, y1 = m.C * b.Bottom;
        const float u0 = m.B * b.Left, u1 = m.B * b.Right, v0 = m.D * b.Top, v1 = m.D * b.Bottom;
        out[0] = std::min(x0, x1) + std::min(y0, y1) + m.X;
        out[2] = std::max(x0, x1) + std::max(y0, y1) + m.X;
        out[1] = std::min(u0, u1) + std::min(v0, v1) + m.Y;
        out[3] = std::max(u0, u1) + std::max(v0, v1) + m.Y;
        auto node = ignoreSelf ? clip->Parent : clip;
        for (unsigned depth = 0; node && depth < 32; ++depth, node = node->Parent)
            if (!(node->Flags & blackout::movie::ShownFlag))
                return false;
        return !node;
    }

    void StageGeometry::release()
    {
        blackout::GAllocator::free(s_Bounds);
        s_Bounds = {};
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
