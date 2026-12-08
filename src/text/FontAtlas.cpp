#include <foundry/text/FontAtlas.hpp>

#include <foundry/text/CoverageRaster.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numeric>
#include <set>

namespace foundry::text
{
    namespace
    {
        constexpr std::uint32_t MostSize = 4096;
        // Texels of the bitmap around each glyph's cell that its tile keeps, as the widened
        // quads reach.
        constexpr std::uint32_t TileMargin = 2;
        constexpr std::uint32_t Planes = 4;

        // A point's coordinate in texels, as the record keeps it.
        std::uint32_t coordinate(float value)
        {
            return static_cast<std::uint32_t>(std::clamp(std::lround((value + 1.0f) * 128.0f), 0l, 65535l));
        }

        std::uint32_t alignUp(std::uint32_t value, std::uint32_t alignment)
        {
            return (value + alignment - 1) / alignment * alignment;
        }

        // The byte of a word that the material's sample returns as component plane.
        std::uint32_t planeShift(std::uint32_t plane)
        {
            return plane == 3 ? 24 : (2 - plane) * 8;
        }

        // A glyph with an outline: its cell, its curves in the bitmap's texels and its
        // record's place among the records.
        struct Outlined
        {
            GlyphCell Cell;
            std::vector<Quadratic> Curves;
            std::uint32_t Record = 0;
        };

        struct Placement
        {
            std::uint32_t X = 0;
            std::uint32_t Y = 0;
            std::uint32_t Plane = 0;
        };

        // Shelves of tiles, one set in each plane, each tile in the plane where it ends
        // highest.
        class TilePacker
        {
        public:
            explicit TilePacker(std::uint32_t width) :
                m_Width(width)
            {
            }

            bool place(std::uint32_t width, std::uint32_t height, Placement& placement)
            {
                if (width > m_Width)
                {
                    return false;
                }
                std::uint32_t best = 0;
                std::uint32_t bestBottom = ~0u;
                for (std::uint32_t plane = 0; plane < Planes; ++plane)
                {
                    const Shelf& shelf = m_Shelves[plane];
                    const std::uint32_t bottom = shelf.X + width <= m_Width ? std::max(shelf.Y + shelf.Height, shelf.Y + height) : shelf.Y + shelf.Height + height;
                    if (bottom < bestBottom)
                    {
                        best = plane;
                        bestBottom = bottom;
                    }
                }
                Shelf& shelf = m_Shelves[best];
                if (shelf.X + width > m_Width)
                {
                    shelf = { 0, shelf.Y + shelf.Height, 0 };
                }
                placement = { shelf.X, shelf.Y, best };
                shelf.X += width;
                shelf.Height = std::max(shelf.Height, height);
                m_Height = std::max(m_Height, bestBottom);
                return true;
            }

            std::uint32_t height() const noexcept
            {
                return m_Height;
            }

        private:
            struct Shelf
            {
                std::uint32_t X = 0;
                std::uint32_t Y = 0;
                std::uint32_t Height = 0;
            };

            std::uint32_t m_Width;
            std::uint32_t m_Height = 0;
            std::array<Shelf, Planes> m_Shelves = {};
        };

        // Each level after the first, the average of each 2x2 block of the last, byte by byte.
        void appendLevels(std::vector<std::uint32_t>& data, std::uint32_t width, std::uint32_t height, std::uint32_t levels)
        {
            std::size_t source = 0;
            for (std::uint32_t level = 1; level < levels; ++level)
            {
                const std::uint32_t nextWidth = std::max(width / 2, 1u);
                const std::uint32_t nextHeight = std::max(height / 2, 1u);
                const std::size_t target = data.size();
                data.resize(target + static_cast<std::size_t>(nextWidth) * nextHeight);
                for (std::uint32_t y = 0; y < nextHeight; ++y)
                {
                    const std::size_t top = source + static_cast<std::size_t>(std::min(2 * y, height - 1)) * width;
                    const std::size_t bottom = source + static_cast<std::size_t>(std::min(2 * y + 1, height - 1)) * width;
                    for (std::uint32_t x = 0; x < nextWidth; ++x)
                    {
                        const std::uint32_t left = std::min(2 * x, width - 1);
                        const std::uint32_t right = std::min(2 * x + 1, width - 1);
                        const std::array<std::uint32_t, 4> block = { data[top + left], data[top + right], data[bottom + left], data[bottom + right] };
                        std::uint32_t word = 0;
                        for (std::uint32_t shift = 0; shift < 32; shift += 8)
                        {
                            std::uint32_t sum = 2;
                            for (const std::uint32_t texel : block)
                            {
                                sum += texel >> shift & 0xFF;
                            }
                            word |= (sum / 4) << shift;
                        }
                        data[target + static_cast<std::size_t>(y) * nextWidth + x] = word;
                    }
                }
                source = target;
                width = nextWidth;
                height = nextHeight;
            }
        }
    }

    std::unique_ptr<FontAtlas> FontAtlas::create(const FontSource& source, const FontFace& face, std::uint32_t scale)
    {
        const auto w = static_cast<std::uint32_t>(source.Width);
        const auto h = static_cast<std::uint32_t>(source.Height);
        const float baseline = source.baseline();
        const float scaleX = static_cast<float>(w) / source.ScaleX;
        const float scaleY = static_cast<float>(h) / source.ScaleY;
        std::unique_ptr<FontAtlas> atlas(new FontAtlas(source));
        // Cells drawn as pictures, and those another glyph already took, keep their pixels.
        std::set<GlyphCell> reserved;
        for (const auto& [code, glyph] : source.Glyphs)
        {
            if (glyph.Artwork)
            {
                reserved.insert(glyph.Cell);
            }
        }
        std::vector<Outlined> outlined;
        std::vector<std::uint32_t> records;
        std::vector<Quadratic> segments;
        for (const auto& [code, glyph] : source.Glyphs)
        {
            const GlyphCell& cell = glyph.Cell;
            GlyphInk ink;
            if (!cell.W || reserved.contains(cell) || !face.glyph(code, ink) || !face.curves(ink.Index, segments) || !(ink.Right > ink.Left && ink.Bottom > ink.Top))
            {
                continue;
            }
            const float left = -glyph.Left * static_cast<float>(w);
            const float top = (baseline / source.ScaleY - glyph.Top) * static_cast<float>(h);
            const float originX = static_cast<float>(cell.X) + left;
            const float originY = static_cast<float>(cell.Y) + top;
            reserved.insert(cell);
            atlas->m_Batch.add(cell);
            Outlined& item = outlined.emplace_back(cell, std::vector<Quadratic>(), static_cast<std::uint32_t>(records.size()));
            records.push_back(0);
            records.push_back(static_cast<std::uint32_t>(segments.size()));
            const auto texels = [&](CurvePoint point)
            {
                return CurvePoint{ originX + point.X * scaleX / FontFace::Em, originY + point.Y * scaleY / FontFace::Em };
            };
            for (const Quadratic& curve : segments)
            {
                const Quadratic& placed = item.Curves.emplace_back(texels(curve.Start), texels(curve.Control), texels(curve.End));
                for (const CurvePoint& point : { placed.Start, placed.Control, placed.End })
                {
                    records.push_back(coordinate(point.X) | coordinate(point.Y) << 16);
                }
            }
            const auto [first, last] = source.Letters.equal_range(cell);
            for (auto it = first; it != last; ++it)
            {
                atlas->m_Spacing.add(it->second, source, cell, left + ink.Left * scaleX, left + ink.Right * scaleX);
            }
        }
        if (outlined.empty())
        {
            return nullptr;
        }
        // Taller tiles first, which shelves pack tighter.
        std::vector<std::uint32_t> order(outlined.size());
        std::iota(order.begin(), order.end(), 0u);
        std::ranges::stable_sort(order, std::greater{}, [&](std::uint32_t i)
        {
            return outlined[i].Cell.H;
        });
        // The finest scale that fits, the texture's width the least that holds it.
        std::vector<Placement> placements(outlined.size());
        std::uint32_t width = 0;
        std::uint32_t rows = 0;
        std::uint32_t cacheTop = 0;
        for (scale = std::bit_floor(std::max(scale, 1u)); scale >= 1 && !width; scale /= 2)
        {
            const std::uint32_t alignment = 2 * scale;
            const auto tileSize = [&](int extent)
            {
                return alignUp((static_cast<std::uint32_t>(extent) + 2 * TileMargin) * scale, alignment);
            };
            for (std::uint32_t candidate = alignUp(w, alignment); candidate <= MostSize && !width; candidate *= 2)
            {
                const std::size_t linearEnd = static_cast<std::size_t>(1 + h) * candidate + std::size_t{ w } * h + records.size();
                const auto top = static_cast<std::uint32_t>(alignUp(static_cast<std::uint32_t>((linearEnd + candidate - 1) / candidate), alignment));
                TilePacker packer(candidate);
                bool placed = true;
                for (const std::uint32_t i : order)
                {
                    placed = placed && packer.place(tileSize(outlined[i].Cell.W), tileSize(outlined[i].Cell.H), placements[i]);
                }
                const std::uint32_t total = alignUp(top + packer.height(), alignment);
                if (placed && total <= MostSize)
                {
                    width = candidate;
                    rows = total;
                    cacheTop = top;
                    atlas->m_Scale = scale;
                }
            }
        }
        if (!width)
        {
            return nullptr;
        }
        scale = atlas->m_Scale;
        const auto shift = static_cast<std::uint32_t>(std::countr_zero(scale));
        std::vector<std::uint32_t>& data = atlas->m_Texels;
        data.assign(static_cast<std::size_t>(width) * rows, 0);
        data[0] = w | h << 16;
        data[1] = atlas->m_Batch.tileExtent() | shift << 16;
        for (std::size_t i = 0; i < source.Pixels.size(); ++i)
        {
            const BitmapPixel& p = source.Pixels[i];
            data[(1 + i / w) * width + i % w] = std::uint32_t{ p.B } | std::uint32_t{ p.G } << 8 | std::uint32_t{ p.R } << 16 | std::uint32_t{ p.A } << 24;
        }
        const std::size_t map = static_cast<std::size_t>(1 + h) * width;
        const std::size_t recordStart = map + std::size_t{ w } * h;
        std::copy(records.begin(), records.end(), data.begin() + static_cast<std::ptrdiff_t>(recordStart));
        CoverageRaster raster;
        for (std::size_t i = 0; i < outlined.size(); ++i)
        {
            const Outlined& item = outlined[i];
            const GlyphCell& cell = item.Cell;
            const Placement& placement = placements[i];
            const auto record = static_cast<std::uint32_t>(recordStart + item.Record);
            const std::uint32_t tileX = placement.X;
            const std::uint32_t tileY = cacheTop + placement.Y;
            data[record] = tileX | tileY << 14 | placement.Plane << 28;
            for (int y = cell.Y; y < cell.Y + cell.H; ++y)
            {
                std::fill_n(data.begin() + static_cast<std::ptrdiff_t>(map + static_cast<std::size_t>(y) * w + cell.X), cell.W, record);
            }
            // The tile starts TileMargin texels left of and above the cell.
            const std::uint32_t tileWidth = (static_cast<std::uint32_t>(cell.W) + 2 * TileMargin) * scale;
            const std::uint32_t tileHeight = (static_cast<std::uint32_t>(cell.H) + 2 * TileMargin) * scale;
            const float originX = static_cast<float>(cell.X) - static_cast<float>(TileMargin);
            const float originY = static_cast<float>(cell.Y) - static_cast<float>(TileMargin);
            const auto toTile = [&](CurvePoint point)
            {
                return CurvePoint{ (point.X - originX) * static_cast<float>(scale), (point.Y - originY) * static_cast<float>(scale) };
            };
            raster.reset(tileWidth, tileHeight);
            for (const Quadratic& curve : item.Curves)
            {
                raster.quadratic(toTile(curve.Start), toTile(curve.Control), toTile(curve.End));
            }
            raster.resolve();
            const std::uint32_t byte = planeShift(placement.Plane);
            for (std::uint32_t y = 0; y < tileHeight; ++y)
            {
                std::uint32_t* row = data.data() + static_cast<std::size_t>(tileY + y) * width + tileX;
                for (std::uint32_t x = 0; x < tileWidth; ++x)
                {
                    row[x] |= static_cast<std::uint32_t>(std::lround(raster.coverage(x, y) * 255.0f)) << byte;
                }
            }
        }
        atlas->m_Levels = shift + 2;
        appendLevels(data, width, rows, atlas->m_Levels);
        atlas->m_Width = width;
        atlas->m_Height = rows;
        return atlas;
    }
}
