#include "FontAtlas.hpp"
#include "CurveCoverage.hpp"
#include "GlyphCurves.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <set>

namespace retail
{
    namespace
    {
        using Pixel = fonts::BitmapPixel;
        constexpr unsigned s_PixelOffset = 128;

        Pixel word(std::uint32_t value)
        {
            return { static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value), static_cast<std::uint8_t>(value >> 24) };
        }

        std::uint32_t coordinate(float value)
        {
            return static_cast<std::uint32_t>(std::clamp(std::lround((value + 1.f) * 128.f), 0l, 65535l));
        }

        std::vector<unsigned> mortonAxis(unsigned length, unsigned other, bool vertical)
        {
            std::vector<unsigned> offsets(length);
            unsigned outBit = 0;
            for (unsigned bit = 1; bit < length; bit <<= 1)
            {
                if (vertical && bit < other)
                    ++outBit;
                for (unsigned i = 0; i < length; ++i)
                    if (i & bit)
                        offsets[i] |= 1u << outBit;
                ++outBit;
                if (!vertical && bit < other)
                    ++outBit;
            }
            return offsets;
        }
    }

    FontAtlas::~FontAtlas()
    {
        if (m_Registered)
            m_Memory.retireResource(m_Address);
        else if (m_Address)
            m_Memory.free(m_Address);
    }

    std::unique_ptr<FontAtlas> FontAtlas::create(const blackout::GuestGraphicsMemory& memory, const blackout::GuestMaterial& materials, const FontSource& source, const fonts::FontFace& face, FontOrigin origin)
    {
        const auto w = source.Width, h = source.Height;
        const bool reconstructed = origin == FontOrigin::Reconstructed;
        const float baseline = reconstructed ? source.baseline() : 0.f;
        auto atlas = std::unique_ptr<FontAtlas>(new FontAtlas(memory, source.TableEnd));
        std::vector<Pixel> data((1 + 2 * h) * w);
        data.front() = word(h);
        std::copy(source.Pixels.begin(), source.Pixels.end(), data.begin() + w);
        std::set<fonts::GlyphCell> reserved;
        for (const auto& [code, g] : source.Glyphs)
            if (g.Artwork)
                reserved.insert(g.Cell);
        const auto initial = data.size();
        auto sink = Microsoft::WRL::Make<GlyphCurves>();
        if (!sink)
            return {};
        for (const auto& [code, glyph] : source.Glyphs)
        {
            const auto& cell = glyph.Cell;
            blackout::GlyphMetrics metrics{};
            if (!cell.W || reserved.contains(cell) || !face.glyph(code, 1, metrics) || !sink->read(*face.Face.Get(), metrics.Index))
                continue;
            const auto& ink = metrics.Ink;
            if (!(ink.Right > ink.Left && ink.Bottom > ink.Top))
                continue;
            // Generated outlines already carry the bitmap bearings and em scale.
            const float scaleX = reconstructed ? w / source.ScaleX : cell.W / (ink.Right - ink.Left);
            const float scaleY = reconstructed ? h / source.ScaleY : cell.H / (ink.Bottom - ink.Top);
            const float left = reconstructed ? -glyph.Left * w : -ink.Left * scaleX;
            const float top = reconstructed ? (baseline / source.ScaleY - glyph.Top) * h : -ink.Top * scaleY;
            const float originX = cell.X + left, originY = cell.Y + top;
            reserved.insert(cell);
            const auto record = word(static_cast<std::uint32_t>(data.size()));
            data.push_back(word(static_cast<std::uint32_t>(sink->segments().size())));
            for (const auto& curve : sink->segments())
                for (auto point : { curve.Start, curve.Control, curve.End })
                    data.push_back(word(coordinate(originX + point.x * scaleX / GlyphCurves::Em) | (coordinate(originY + point.y * scaleY / GlyphCurves::Em) << 16)));
            for (int y = cell.Y; y < cell.Y + cell.H; ++y)
                std::fill_n(data.begin() + (1 + h + y) * w + cell.X, cell.W, record);
            const auto [first, last] = source.Letters.equal_range(cell);
            for (auto it = first; it != last; ++it) atlas->m_Spacing.add(it->second, reconstructed ? left + ink.Left * scaleX : 0.f, reconstructed ? (ink.Right - ink.Left) * scaleX : cell.W, w);
        }
        if (data.size() == initial)
            return {};
        const auto height = std::bit_ceil(static_cast<unsigned>((data.size() + w - 1) / w));
        if (height > 4096)
            return {};
        const auto bytes = static_cast<unsigned>(w) * height * sizeof(Pixel);
        atlas->m_Address = memory.allocate(static_cast<unsigned>(s_PixelOffset + bytes), 128);
        if (!atlas->m_Address)
            return {};
        const blackout::GPointer<Texture> header(atlas->m_Address);
        const blackout::GPointer<Pixel> buffer(atlas->m_Address + s_PixelOffset);
        *header = { 0x40001, memory.physicalAddress(buffer.address()), 0,
                    std::uint32_t((source.Descriptor.Format & 255u) | (0x06u << 8) | (1u << 16) | (std::countr_zero(static_cast<unsigned>(w)) << 20) | (std::countr_zero(height) << 24)), 0 };
        const auto xs = mortonAxis(w, height, false), ys = mortonAxis(height, w, true);
        auto* dest = buffer.resolve();
        for (unsigned y = 0; y < height; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto i = y * w + x;
                dest[xs[x] | ys[y]] = i < data.size() ? data[i] : Pixel{};
            }
        atlas->m_Registered = materials.attach(atlas->m_Address, CurveCoverage);
        return atlas->m_Registered ? std::move(atlas) : nullptr;
    }
}
