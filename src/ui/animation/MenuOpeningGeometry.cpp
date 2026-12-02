#include "MenuOpeningGeometry.hpp"
#include "SelectorLayout.hpp"
#include <algorithm>
#include <cmath>

namespace ui
{
    namespace
    {
        using Matrix = blackout::ClipTransform;

        MenuBounds localBounds(const blackout::MenuFrame& frameAPI, ClipHandle clip)
        {
            const Matrix saved = clip->Transform;
            clip->Transform = { 1, 0, 0, 1, 0, 0 };
            auto result = frameAPI.parentBounds(clip.address());
            clip->Transform = saved;
            return result;
        }

        MenuBounds transformBounds(MenuBounds bounds, const Matrix& m)
        {
            const float x0 = bounds.Left * m.A, x1 = bounds.Right * m.A;
            const float x2 = bounds.Top * m.C, x3 = bounds.Bottom * m.C;
            const float y0 = bounds.Left * m.B, y1 = bounds.Right * m.B;
            const float y2 = bounds.Top * m.D, y3 = bounds.Bottom * m.D;
            return { std::min(x0, x1) + std::min(x2, x3), std::min(y0, y1) + std::min(y2, y3),
                     std::max(x0, x1) + std::max(x2, x3), std::max(y0, y1) + std::max(y2, y3) };
        }

        template <class Visitor>
        void placements(ClipHandle clip, unsigned limit, Visitor visit)
        {
            visitPlacements(clip, limit, [&](unsigned frame, const FrameCommand& command)
            {
                if (command.Flags & 4)
                    visit(frame, static_cast<int>(command.Depth), command.Transform);
                return true;
            });
        }
    }

    void MenuOpeningGeometry::Track::fitEdges(float strokeWeight)
    {
        // A straight side in the retail artwork can drift by several twips across
        // its length. Identify each side from its direction and stroke width, then
        // use one edge coordinate throughout that leg, including stationary frames.
        const auto authored = Positions;
        auto fit = [&](float Point::* normal, float Point::* along, float low, float high)
        {
            for (std::size_t start = 0; start + 1 < authored.size();)
            {
                std::size_t end = start;
                float minimum = authored[start].*normal, maximum = minimum;
                float first = authored[start].*along, last = first;
                while (end + 1 < authored.size())
                {
                    const auto& from = authored[end];
                    const auto& to = authored[end + 1];
                    if (std::abs(to.*normal - from.*normal) > std::abs(to.*along - from.*along))
                        break;
                    minimum = std::min(minimum, to.*normal);
                    maximum = std::max(maximum, to.*normal);
                    first = std::min(first, to.*along);
                    last = std::max(last, to.*along);
                    ++end;
                }
                if (last - first > strokeWeight && (maximum - low <= strokeWeight || high - minimum <= strokeWeight))
                {
                    const float edge = maximum - low < high - minimum ? low : high;
                    for (auto i = start; i <= end; ++i) Positions[i].*normal = edge;
                }
                start = end + 1;
            }
        };
        fit(&Point::X, &Point::Y, Extent.Left, Extent.Right);
        fit(&Point::Y, &Point::X, Extent.Top, Extent.Bottom);
    }

    void MenuOpeningGeometry::update(const blackout::MenuFrame& frameAPI, ClipHandle holder, std::span<const ClipHandle> rows, float widthScale, bool showSweep)
    {
        ClipHandle main(frameAPI.Main);
        ClipHandle selector(frameAPI.member(main.address(), "ButtonSelector"));
        if (!m_Row.valid())
        {
            auto box = childAtDepth(selector, 1);
            if (!box)
                return;
            auto bounds = localBounds(frameAPI, box);
            if (!bounds.valid())
                return;
            placements(selector, 10, [&](unsigned, int depth, const Matrix& matrix)
            {
                if (depth == 1)
                    m_Row = { matrix.X + bounds.Left * matrix.A, matrix.Y + bounds.Top * matrix.D,
                              matrix.X + bounds.Right * matrix.A, matrix.Y + bounds.Bottom * matrix.D };
            });
            if (!m_Row.valid())
                return;
        }
        m_Axes = { 1, 0, 0, 1 };
        m_Target = m_Row;
        m_Target.Right = m_Row.Left + (m_Row.Right - m_Row.Left) * widthScale;
        if (!showSweep)
            SelectorLayout::measure(selector, m_Target.Left, m_Target.Right);
        if (showSweep)
        {
            // The Mods browser places its selector and rows in stage units.
            auto rowMatrix = rows.front()->Transform;
            m_Target = transformBounds(m_Target, rowMatrix);
        }
        else if (main && selector && holder->Parent == main)
        {
            // The native button script positions ButtonSelector in Main using the button's
            // local coordinates. Its artwork and the flashes live under different parents.
            auto selectorData = selector->Data;
            if (selectorData && selectorData.address() != 0xBAADF00D && selectorData->Frame == 9)
            {
                const auto& h = holder->Transform;
                const float det = h.A * h.D - h.B * h.C;
                if (std::abs(det) > .00001f)
                {
                    Matrix inverse{ h.D / det, -h.B / det, -h.C / det, h.A / det, 0, 0 };
                    m_Axes = { inverse.A, inverse.B, inverse.C, inverse.D };
                    m_Target = transformBounds(m_Target, inverse);
                    const float dx = inverse.A * h.X + inverse.C * h.Y;
                    const float dy = inverse.B * h.X + inverse.D * h.Y;
                    m_Target.Left -= dx;
                    m_Target.Right -= dx;
                    m_Target.Top -= dy;
                    m_Target.Bottom -= dy;
                }
            }
        }
        auto frame = holder->Data->Frame;
        if (m_Tracks.front().Depth < 0 && frame != m_LastSearchFrame)
        {
            m_LastSearchFrame = frame;
            // The corner markers are adjacent anonymous sprites containing one narrow
            // stroke each. Check both orientations and both authored motion ranges.
            for (auto part = firstChild(holder); part; part = part->Next)
            {
                if (clipType(part) != SpriteType || named(part) || depth(part) >= 16384)
                    continue;
                int depth = blackout::movie::depth(part);
                auto other = childAtDepth(holder, depth + 2);
                if (clipType(other) != SpriteType || named(other))
                    continue;
                auto orientation = [&](ClipHandle clip)
                {
                    auto child = firstChild(clip);
                    if (!child || child->Next)
                        return 0;
                    auto b = localBounds(frameAPI, clip);
                    const auto& m = clip->Transform;
                    float w = b.Right - b.Left, h = b.Bottom - b.Top;
                    if (!b.valid())
                        return 0;
                    float x = std::abs(m.A) * w + std::abs(m.C) * h;
                    float y = std::abs(m.B) * w + std::abs(m.D) * h;
                    return x > 3 * y ? 1 : y > 3 * x ? -1
                                                     : 0;
                };
                if (orientation(part) * orientation(other) != -1)
                    continue;
                std::array<Track, 2> tracks;
                tracks[0].Depth = depth;
                tracks[1].Depth = depth + 2;
                tracks[0].Character = character(part).address();
                tracks[1].Character = character(other).address();
                placements(holder, UINT32_MAX, [&](unsigned f, int layer, const Matrix& m)
                {
                    for (auto& track : tracks)
                    {
                        if (layer != track.Depth)
                            continue;
                        Point position{ m.X, m.Y };
                        if (track.Positions.empty())
                            track.Extent = { position.X, position.Y, position.X, position.Y };
                        auto& b = track.Extent;
                        b.Left = std::min(b.Left, position.X);
                        b.Right = std::max(b.Right, position.X);
                        b.Top = std::min(b.Top, position.Y);
                        b.Bottom = std::max(b.Bottom, position.Y);
                        track.Positions.resize(f + 1, track.Positions.empty() ? position : track.Positions.back());
                        track.Positions[f] = position;
                    }
                });
                if (std::ranges::all_of(tracks, [](const Track& t)
                {
                    return t.Extent.Right - t.Extent.Left > 40 && t.Extent.Bottom - t.Extent.Top > 20;
                }))
                {
                    for (auto& track : tracks)
                    {
                        auto stroke = childAtDepth(holder, track.Depth);
                        auto shape = transformBounds(localBounds(frameAPI, stroke), stroke->Transform);
                        if (shape.valid())
                            track.fitEdges(std::min(shape.Right - shape.Left, shape.Bottom - shape.Top));
                        std::span<const Point> points(track.Positions);
                        track.Horizontal.measure(points, &Point::X, track.Extent.Left, track.Extent.Right);
                        track.Vertical.measure(points, &Point::Y, track.Extent.Top, track.Extent.Bottom);
                    }
                    m_Tracks = std::move(tracks);
                    break;
                }
            }
        }
        auto list = rowBounds(rows.front());
        for (auto row : rows.subspan(1))
        {
            auto bounds = rowBounds(row);
            list.Left = std::min(list.Left, bounds.Left);
            list.Top = std::min(list.Top, bounds.Top);
            list.Right = std::max(list.Right, bounds.Right);
            list.Bottom = std::max(list.Bottom, bounds.Bottom);
        }
        for (auto& track : m_Tracks)
        {
            if (track.Positions.empty())
                continue;
            auto part = childAtDepth(holder, track.Depth);
            if (clipType(part) != SpriteType)
                continue;
            if (character(part).address() != track.Character)
                continue;
            if (showSweep)
                showClip(part, true);
            auto point = track.Positions[std::min<size_t>(frame, track.Positions.size() - 1)];
            // Measure the transformed stroke about its pivot. Measuring at the previous
            // placement and subtracting it feeds rounding error back into each redraw.
            const Matrix placed = part->Transform;
            part->Transform.X = part->Transform.Y = 0.f;
            const auto ink = frameAPI.parentBounds(part.address());
            part->Transform = placed;
            if (!ink.valid())
                continue;
            auto& x = part->Transform.X;
            auto& y = part->Transform.Y;
            x = track.Horizontal.place(frame, point.X, list.Left, list.Right, ink.Left, ink.Right);
            y = track.Vertical.place(frame, point.Y, list.Top, list.Bottom, ink.Top, ink.Bottom);
        }
    }

    MenuBounds MenuOpeningGeometry::rowBounds(ClipHandle row) const
    {
        float x = row->Transform.X, y = row->Transform.Y;
        float left = m_Axes[0] * x + m_Axes[2] * y;
        float top = m_Axes[1] * x + m_Axes[3] * y;
        return { left + m_Target.Left, top + m_Target.Top, left + m_Target.Right, top + m_Target.Bottom };
    }

    void MenuOpeningGeometry::alignFlash(const blackout::MenuFrame& frameAPI, ClipHandle clip, ClipHandle row) const
    {
        if (!m_Target.valid())
            return;
        auto art = localBounds(frameAPI, clip);
        if (!art.valid())
            return;
        const auto bounds = rowBounds(row);
        float sx = (bounds.Right - bounds.Left) / (art.Right - art.Left);
        float sy = (bounds.Bottom - bounds.Top) / (art.Bottom - art.Top);
        clip->Transform.A = sx;
        clip->Transform.D = sy;
        clip->Transform.X = bounds.Left - sx * art.Left;
        clip->Transform.Y = bounds.Top - sy * art.Top;
    }
}
