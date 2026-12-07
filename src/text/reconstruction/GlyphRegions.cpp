#include <algorithm>
#include <foundry/text/reconstruction/GlyphRegions.hpp>
#include <foundry/text/reconstruction/PolygonFit.hpp>

namespace foundry::text
{
    std::vector<GlyphCell> GlyphRegions::separate(const BitmapFace& face, GlyphCell cell)
    {
        // Retain even the faintest edge samples when finding connected ink.
        std::vector<std::uint8_t> ink(cell.W * cell.H);
        for (int y = 0; y < cell.H; ++y)
            for (int x = 0; x < cell.W; ++x)
                ink[y * cell.W + x] = face.Pixels[(cell.Y + y) * face.Width + cell.X + x].A;

        std::vector<GlyphCell> regions;
        std::vector<int> pending;
        for (int start = 0; start < cell.W * cell.H; ++start)
        {
            if (!ink[start])
                continue;
            int left = start % cell.W, right = left, top = start / cell.W, bottom = top;
            pending.push_back(start);
            ink[start] = 0;
            while (!pending.empty())
            {
                const int index = pending.back();
                pending.pop_back();
                const int x = index % cell.W, y = index / cell.W;
                left = std::min(left, x);
                right = std::max(right, x);
                bottom = std::max(bottom, y);
                for (int row = std::max(0, y - 1); row <= std::min(cell.H - 1, y + 1); ++row)
                    for (int col = std::max(0, x - 1); col <= std::min(cell.W - 1, x + 1); ++col)
                    {
                        const int adjacent = row * cell.W + col;
                        if (ink[adjacent])
                        {
                            pending.push_back(adjacent);
                            ink[adjacent] = 0;
                        }
                    }
            }
            regions.push_back({ cell.X + left, cell.Y + top, right - left + 1, bottom - top + 1 });
        }

        // Overlapping rectangles can contain nested contours. Trace these together
        // to preserve their winding and shared source samples.
        if (regions.size() > 1)
            for (const auto region : regions)
                for (int y = region.Y; y < region.Y + region.H; ++y)
                    for (int x = region.X; x < region.X + region.W; ++x)
                    {
                        auto& occupied = ink[(y - cell.Y) * cell.W + x - cell.X];
                        if (occupied)
                            return { cell };
                        occupied = 1;
                    }
        return regions;
    }

    void GlyphRegions::refine(Outline& outline, const BitmapFace& face, GlyphCell cell)
    {
        if (outline.size() < 2 || outline.size() > 16 || cell.W > 64 || cell.H > 64)
            return;
        const auto regions = separate(face, cell);
        if (regions.size() < 2 || regions.size() > outline.size())
            return;

        // Fit detached ink independently. A counter stays with its enclosing
        // contour, and any component without a validated polygon keeps its curves.
        std::vector<std::vector<std::size_t>> groups(regions.size());
        for (std::size_t i = 0; i < outline.size(); ++i)
        {
            const auto& contour = outline[i];
            const auto match = [&](GlyphCell region)
            {
                const double left = region.X - cell.X, top = region.Y - cell.Y;
                return std::ranges::all_of(contour, [&](OutlinePoint point)
                {
                    return !point.OnCurve || (point.X >= left - .5 && point.X <= left + region.W + .5 &&
                                              point.Y >= top - .5 && point.Y <= top + region.H + .5);
                });
            };
            const auto owner = std::ranges::find_if(regions, match);
            if (owner == regions.end() || std::find_if(owner + 1, regions.end(), match) != regions.end())
                return;
            groups[owner - regions.begin()].push_back(i);
        }
        for (std::size_t i = 0; i < regions.size(); ++i)
        {
            if (groups[i].empty())
                continue;
            const auto region = regions[i];
            const double left = region.X - cell.X, top = region.Y - cell.Y;
            Outline part;
            for (const auto index : groups[i])
            {
                auto& contour = part.emplace_back(outline[index]);
                for (auto& point : contour)
                {
                    point.X -= left;
                    point.Y -= top;
                }
            }
            if (!PolygonFit::refine(part, face, region))
                continue;
            for (std::size_t j = 0; j < part.size(); ++j)
            {
                auto& contour = part[j];
                for (auto& point : contour)
                {
                    point.X += left;
                    point.Y += top;
                }
                outline[groups[i][j]] = std::move(contour);
            }
        }
    }
}
