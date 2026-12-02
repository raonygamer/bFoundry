#include "HUDGeometry.hpp"
#include "HUDPlacement.hpp"
#include <algorithm>
#include <array>
#include <blackout/Context.hpp>
#include <blackout/GPointer.hpp>
#include <cmath>
#include <span>
#include <vector>

namespace presentation
{
    namespace
    {
        using Point = std::array<float, 2>;

        struct Batch
        {
            static constexpr unsigned SolidQuads = 0xD6AA0, TexturedStrip = 0xD6850;
            unsigned Return;
            blackout::GPointer<const Point> Offset;
            unsigned Count;
            blackout::GPointer<Point> UV;
        };

        static_assert(offsetof(Batch, Count) == 8 && offsetof(Batch, UV) == 12);

        enum class Shape
        {
            Solid,
            Textured,
            Strip
        };
        blackout::GuestFunction s_Solid{}, s_Strip{};

        // A native batch borrows its input arrays. Nested batches use disjoint backup ranges.
        class SavedGeometry
        {
        public:
            SavedGeometry(std::span<Point> points, std::span<Point> uv) :
                m_X(points),
                m_UV(uv),
                m_First(s_Data.size())
            {
                s_Data.resize(m_First + points.size() + uv.size() * 2);
                auto saved = s_Data.begin() + m_First;
                for (const auto& point : points) *saved++ = point[0];
                for (const auto& pair : uv)
                {
                    *saved++ = pair[0];
                    *saved++ = pair[1];
                }
            }

            ~SavedGeometry()
            {
                auto saved = s_Data.begin() + m_First;
                for (auto& point : m_X) point[0] = *saved++;
                for (auto& pair : m_UV)
                {
                    pair[0] = *saved++;
                    pair[1] = *saved++;
                }
                s_Data.resize(m_First);
            }

            SavedGeometry(const SavedGeometry&) = delete;
            SavedGeometry& operator=(const SavedGeometry&) = delete;

        private:
            std::span<Point> m_X, m_UV;
            std::size_t m_First;
            static thread_local std::vector<float> s_Data;
        };

        thread_local std::vector<float> SavedGeometry::s_Data;

        void insetStrip(std::span<const Point> points, std::span<Point> uv, float inset)
        {
            std::array<Point, 4> original;
            std::ranges::copy(uv, original.begin());
            for (std::size_t i = 0; i < 4; ++i)
            {
                for (unsigned axis = 0; axis < 2; ++axis)
                {
                    for (std::size_t j = 0; j < 4; ++j)
                    {
                        if (original[j][1 - axis] != original[i][1 - axis] || original[j][axis] == original[i][axis])
                            continue;
                        const float length = std::hypot(points[j][0] - points[i][0], points[j][1] - points[i][1]);
                        if (length > 0)
                            uv[i][axis] += (original[j][axis] - original[i][axis]) * inset / length;
                        break;
                    }
                }
            }
        }

        void insetRects(std::span<const Point> points, std::span<Point> uv, float inset)
        {
            for (std::size_t i = 0; i < points.size(); i += 2)
                for (unsigned axis = 0; axis < 2; ++axis)
                {
                    const float length = std::abs(points[i + 1][axis] - points[i][axis]);
                    if (length > 0)
                    {
                        const float delta = (uv[i + 1][axis] - uv[i][axis]) * inset / length;
                        uv[i][axis] += delta;
                        uv[i + 1][axis] -= delta;
                    }
                }
        }

        void emit(X86Context* cpu, std::uint8_t* base, blackout::GuestFunction original, Shape shape)
        {
            const auto transform = HUDPlacement::placement();
            if (transform.Anchor < 0.f && (transform.Inset <= 0.f || shape == Shape::Solid))
                return original(cpu, base);
            const auto& batch = *blackout::GPointer<const Batch>(cpu->esp);
            const bool sample = transform.Inset > 0 && shape != Shape::Solid && (shape != Shape::Strip || batch.Count == 4);
            if (!batch.Count || (!sample && transform.Anchor < 0.f))
                return original(cpu, base);
            const std::size_t count = shape == Shape::Strip ? batch.Count : std::size_t(batch.Count) * 2;
            std::span<Point> xy(blackout::GPointer<Point>(cpu->eax).resolve(), count);
            std::span<Point> uv;
            if (sample)
                uv = { batch.UV.resolve(), count };
            SavedGeometry saved(transform.Anchor >= 0 ? xy : std::span<Point>{}, uv);
            if (sample)
            {
                if (shape == Shape::Strip)
                    insetStrip(xy, uv, transform.Inset);
                else
                    insetRects(xy, uv, transform.Inset);
            }
            if (transform.Anchor >= 0.f)
            {
                const auto offset = (*batch.Offset)[0];
                for (auto& point : xy)
                {
                    const float x = point[0] + offset;
                    if (transform.Anchor != .5f || (x > 0 && x < transform.Width))
                        point[0] = x * transform.Narrow + transform.Anchor * transform.Width * (1.f - transform.Narrow) - offset;
                }
            }
            original(cpu, base);
        }
    }

    bool HUDGeometry::start(const blackout::ModAPI& api)
    {
        return api.registerHook(Batch::SolidQuads, [](X86Context* cpu, std::uint8_t* base)
        {
            emit(cpu, base, s_Solid, Shape::Solid);
        }, &s_Solid) &&
               api.registerHook(Batch::TexturedStrip, [](X86Context* cpu, std::uint8_t* base)
        {
            emit(cpu, base, s_Strip, Shape::Strip);
        }, &s_Strip);
    }

    void HUDGeometry::quads(X86Context* cpu, std::uint8_t* base, blackout::GuestFunction submit)
    {
        emit(cpu, base, submit, Shape::Textured);
    }
}
