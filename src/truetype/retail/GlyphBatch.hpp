#pragma once
#include "truetype/reconstruction/BitmapFace.hpp"
#include <array>
#include <blackout/GPointer.hpp>
#include <set>
#include <span>

namespace retail
{
    class GlyphBatch
    {
    public:
        struct Vertex
        {
            float X, Y, U, V;
            std::uint32_t Color, Reserved;
        };

        enum class Primitive : std::uint32_t
        {
            Quads = 1,
            Strip = 3
        };

        using Storage = std::array<Vertex, 256>;
        // US frontend batch consumed and reset by FrontendBatch::flush.
        static constexpr blackout::GPointer<Storage> Vertices{ 0x563120 };
        static constexpr blackout::GPointer<const std::uint32_t> Count{ 0x2F3710 }, Mode{ 0x2F3640 };

        GlyphBatch(int width, int height) :
            m_Width(width),
            m_Height(height)
        {
        }

        void add(fonts::GlyphCell cell);

        unsigned tileExtent() const
        {
            return m_TileExtent;
        }

        void expand(Primitive primitive, std::span<const Vertex> original, std::span<Vertex> output) const;

    private:
        void expandTriangle(const Vertex* triangle, Vertex* output) const;
        static constexpr unsigned s_Margin = 2;
        unsigned m_TileExtent{};
        int m_Width, m_Height;
        std::set<fonts::GlyphCell> m_Cells;
    };

    static_assert(sizeof(GlyphBatch::Vertex) == 24);
}
