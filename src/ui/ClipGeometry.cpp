#include <blackout/ui/ClipGeometry.hpp>

#include <blackout/game/Address.hpp>

#include <blackout/GAllocator.hpp>
#include <blackout/Logger.hpp>

#include <bjit/Memory.hpp>

#include <algorithm>

namespace blackout::ui
{
    namespace
    {
        // How far the Flash stage reaches past each side of 640 at the display's aspect:
        // 106.67 = 320 × (16:9 ÷ 4:3 − 1) for a widescreen TV, which the view setup at
        // 0x15A960 reads.
        constexpr game::Address StageInset = { 0x00295DA4 };
        // Bounds the walks up a clip's parents in case the game's are broken.
        constexpr std::uint32_t MostParents = 32;
    }

    ClipGeometry::ClipGeometry(const GSymbolTable& symbols) :
        m_Measure(symbols.function<MeasureBounds>("AptCIH::measureBounds"))
    {
        if (!m_Measure)
        {
            Logger::warn("the menus' layout needs AptCIH::measureBounds, which is not named");
        }
    }

    ClipGeometry::~ClipGeometry()
    {
        GAllocator::free(m_Result);
    }

    float ClipGeometry::stageInset() noexcept
    {
        return bjit::load<float>(StageInset);
    }

    apt::Bounds ClipGeometry::parentBounds(GPointer<apt::CIH> clip)
    {
        if (!clip || !m_Measure)
        {
            return {};
        }
        if (!m_Result)
        {
            m_Result = GAllocator::allocate<apt::Bounds>();
            if (!m_Result)
            {
                return {};
            }
        }
        *m_Result = {};
        m_Measure.withRegisters({ { bjit::Register::EAX, m_Result.address() }, { bjit::Register::ECX, clip.address() } });
        return *m_Result;
    }

    apt::Bounds ClipGeometry::localBounds(GPointer<apt::CIH> clip)
    {
        if (!clip)
        {
            return {};
        }
        const apt::Matrix placed = clip->Matrix;
        clip->Matrix = { 1.f, 0.f, 0.f, 1.f, 0.f, 0.f };
        const apt::Bounds bounds = parentBounds(clip);
        clip->Matrix = placed;
        return bounds;
    }

    std::optional<apt::Bounds> ClipGeometry::stageBounds(GPointer<apt::CIH> clip, bool ignoreSelf)
    {
        if (!clip)
        {
            return std::nullopt;
        }
        const apt::Bounds local = parentBounds(clip);
        if (local.Right < local.Left || local.Bottom < local.Top)
        {
            return std::nullopt;
        }
        GPointer<apt::CIH> node = ignoreSelf ? clip->Parent : clip;
        for (std::uint32_t count = 0; node && count < MostParents; ++count, node = node->Parent)
        {
            if (!node->visible())
            {
                return std::nullopt;
            }
        }
        if (node)
        {
            return std::nullopt;
        }
        const apt::Matrix matrix = parentTransform(clip);
        apt::Bounds bounds = transform(local, matrix);
        bounds.Left += matrix.X;
        bounds.Right += matrix.X;
        bounds.Top += matrix.Y;
        bounds.Bottom += matrix.Y;
        return bounds;
    }

    apt::Matrix ClipGeometry::parentTransform(GPointer<const apt::CIH> clip) noexcept
    {
        apt::Matrix result = { 1.f, 0.f, 0.f, 1.f, 0.f, 0.f };
        GPointer<const apt::CIH> parent = clip ? GPointer<const apt::CIH>(clip->Parent) : nullptr;
        for (std::uint32_t count = 0; parent && count < MostParents; ++count, parent = parent->Parent)
        {
            const apt::Matrix& m = parent->Matrix;
            result = { m.A * result.A + m.C * result.B, m.B * result.A + m.D * result.B,
                       m.A * result.C + m.C * result.D, m.B * result.C + m.D * result.D,
                       m.A * result.X + m.C * result.Y + m.X, m.B * result.X + m.D * result.Y + m.Y };
        }
        return result;
    }

    apt::Bounds ClipGeometry::transform(const apt::Bounds& bounds, const apt::Matrix& m) noexcept
    {
        const float x0 = bounds.Left * m.A, x1 = bounds.Right * m.A;
        const float x2 = bounds.Top * m.C, x3 = bounds.Bottom * m.C;
        const float y0 = bounds.Left * m.B, y1 = bounds.Right * m.B;
        const float y2 = bounds.Top * m.D, y3 = bounds.Bottom * m.D;
        return { std::min(x0, x1) + std::min(x2, x3), std::min(y0, y1) + std::min(y2, y3),
                 std::max(x0, x1) + std::max(x2, x3), std::max(y0, y1) + std::max(y2, y3) };
    }
}
