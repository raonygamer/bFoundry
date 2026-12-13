#include <foundry/ui/animation/MenuOpeningGeometry.hpp>

#include <foundry/ui/ClipGeometry.hpp>
#include <foundry/ui/animation/SelectorLayout.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::ui::animation
{
    namespace
    {
        /// Number of ButtonSelector frames through its open pose, inclusive.
        constexpr std::uint32_t OpeningFrames = 10;
        constexpr std::uint32_t BoxDepth = 1;  ///< Depth occupied by the box in ButtonSelector.
        constexpr std::uint32_t OpenFrame = 9; ///< Frame at which the selector rests on a row.
        /// Clips the runtime and the movies' scripts make sit at or above this depth.
        constexpr std::int32_t ScriptDepth = 16384;
        /// How much longer one side of a marker's stroke is than the other.
        constexpr float StrokeRatio = 3.f;
        constexpr float LeastSweepWidth = 40.f;  ///< Horizontal travel required to identify a marker in holder units.
        constexpr float LeastSweepHeight = 20.f; ///< Vertical travel required to identify a marker in holder units.

        /// Identifies unnamed sprite instances on the authored timeline.
        ///
        /// @param clip Candidate marker.
        /// @return False for a missing, named or non-sprite clip.
        bool AnonymousSprite(GPointer<apt::CIH> clip) noexcept
        {
            return clip && clip->Value.GetType() == apt::ValueType::CharacterSpriteInst && clip->GetName().empty();
        }
    }

    void MenuOpeningGeometry::Track::FitEdges(float strokeWeight)
    {
        // A straight side of the authored marker drifts by a few twips along its length.
        // Each side is found by its direction and the stroke's width, and keeps one edge
        // throughout, its still frames too.
        const std::vector<Point> authored = Positions;
        const auto fit = [&](float Point::* normal, float Point::* along, float low, float high)
        {
            for (std::size_t start = 0; start + 1 < authored.size();)
            {
                std::size_t end = start;
                float minimum = authored[start].*normal, maximum = minimum;
                float first = authored[start].*along, last = first;
                while (end + 1 < authored.size())
                {
                    const Point& from = authored[end];
                    const Point& to = authored[end + 1];
                    if (std::abs(to.*normal - from.*normal) > std::abs(to.*along - from.*along))
                    {
                        break;
                    }
                    minimum = std::min(minimum, to.*normal);
                    maximum = std::max(maximum, to.*normal);
                    first = std::min(first, to.*along);
                    last = std::max(last, to.*along);
                    ++end;
                }
                if (last - first > strokeWeight && (maximum - low <= strokeWeight || high - minimum <= strokeWeight))
                {
                    const float edge = maximum - low < high - minimum ? low : high;
                    for (std::size_t index = start; index <= end; ++index)
                    {
                        Positions[index].*normal = edge;
                    }
                }
                start = end + 1;
            }
        };
        fit(&Point::X, &Point::Y, Extent.Left, Extent.Right);
        fit(&Point::Y, &Point::X, Extent.Top, Extent.Bottom);
    }

    void MenuOpeningGeometry::Update(const MenuFrame& frame, const SelectorLayout& selectorLayout, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, float width, bool stageSpace)
    {
        const GPointer<apt::CIH> selector = frame.Main->Child("ButtonSelector");
        if (!row.IsValid())
        {
            const GPointer<apt::CIH> box = selector ? selector->ChildAtDepth(BoxDepth) : nullptr;
            const GPointer<const apt::Character> character = selector ? selector->GetCharacter() : nullptr;
            if (!box || !character)
            {
                return;
            }
            const apt::Bounds bounds = frame.Geometry.LocalBounds(box);
            if (!bounds.IsValid())
            {
                return;
            }
            character->VisitPlacements(OpeningFrames, [&](std::uint32_t, const apt::FrameCommand& command)
            {
                if (command.Depth == BoxDepth)
                {
                    const apt::Matrix& m = command.Transform;
                    row = { m.X + bounds.Left * m.A, m.Y + bounds.Top * m.D, m.X + bounds.Right * m.A, m.Y + bounds.Bottom * m.D };
                }
                return true;
            });
            if (!row.IsValid())
            {
                return;
            }
        }
        axes = { 1.f, 0.f, 0.f, 1.f };
        target = row;
        target.Right = row.Left + (row.Right - row.Left) * width;
        const GPointer<apt::SpriteInst> selectorData = selector ? selector->GetSprite() : nullptr;
        if (stageSpace)
        {
            // The rows are placed in the stage's units, the selector with them.
            target = ClipGeometry::Transform(target, rows.front()->Matrix);
        }
        else
        {
            selectorLayout.Measure(selector, target.Left, target.Right);
        }
        // The buttons' script places ButtonSelector in Main by the row's coordinates in its
        // own parent, which the flashes share: the row is taken into the holder's space.
        if (!stageSpace && holder->Parent == frame.Main && selectorData && selectorData->Frame == OpenFrame)
        {
            const apt::Matrix& h = holder->Matrix;
            const float determinant = h.A * h.D - h.B * h.C;
            if (std::abs(determinant) > .00001f)
            {
                const apt::Matrix inverse = { h.D / determinant, -h.B / determinant, -h.C / determinant, h.A / determinant, 0.f, 0.f };
                axes = { inverse.A, inverse.B, inverse.C, inverse.D };
                target = ClipGeometry::Transform(target, inverse);
                const float dx = inverse.A * h.X + inverse.C * h.Y;
                const float dy = inverse.B * h.X + inverse.D * h.Y;
                target.Left -= dx;
                target.Right -= dx;
                target.Top -= dy;
                target.Bottom -= dy;
            }
        }
        const std::uint32_t holderFrame = holder->GetSprite()->Frame;
        if (tracks.front().Depth < 0 && holderFrame != lastSearchFrame)
        {
            lastSearchFrame = holderFrame;
            // The corner markers are neighbouring anonymous sprites, each one narrow stroke,
            // one across and one down.
            const auto orientation = [&](GPointer<apt::CIH> clip)
            {
                const GPointer<apt::CIH> child = clip->GetFirstChild();
                if (!child || child->Next)
                {
                    return 0;
                }
                const apt::Bounds b = frame.Geometry.LocalBounds(clip);
                if (!b.IsValid())
                {
                    return 0;
                }
                const apt::Matrix& m = clip->Matrix;
                const float w = b.Right - b.Left, h = b.Bottom - b.Top;
                const float x = std::abs(m.A) * w + std::abs(m.C) * h;
                const float y = std::abs(m.B) * w + std::abs(m.D) * h;
                if (x > StrokeRatio * y)
                {
                    return 1;
                }
                return y > StrokeRatio * x ? -1 : 0;
            };
            const GPointer<const apt::Character> holderCharacter = holder->GetCharacter();
            for (GPointer<apt::CIH> part = holder->GetFirstChild(); part && holderCharacter; part = part->Next)
            {
                if (!AnonymousSprite(part) || part->GetDepth() >= ScriptDepth)
                {
                    continue;
                }
                const std::int32_t depth = part->GetDepth();
                const GPointer<apt::CIH> other = holder->ChildAtDepth(depth + 2);
                if (!AnonymousSprite(other) || orientation(part) * orientation(other) != -1)
                {
                    continue;
                }
                std::array<Track, 2> found;
                found[0].Depth = depth;
                found[1].Depth = depth + 2;
                found[0].Character = part->GetCharacter();
                found[1].Character = other->GetCharacter();
                holderCharacter->VisitPlacements(UINT32_MAX, [&](std::uint32_t at, const apt::FrameCommand& command)
                {
                    for (Track& track : found)
                    {
                        if (command.Depth != static_cast<std::uint32_t>(track.Depth))
                        {
                            continue;
                        }
                        const Point position = { command.Transform.X, command.Transform.Y };
                        if (track.Positions.empty())
                        {
                            track.Extent = { position.X, position.Y, position.X, position.Y };
                        }
                        apt::Bounds& b = track.Extent;
                        b.Left = std::min(b.Left, position.X);
                        b.Right = std::max(b.Right, position.X);
                        b.Top = std::min(b.Top, position.Y);
                        b.Bottom = std::max(b.Bottom, position.Y);
                        track.Positions.resize(at + 1, track.Positions.empty() ? position : track.Positions.back());
                        track.Positions[at] = position;
                    }
                    return true;
                });
                const bool sweeps = std::ranges::all_of(found, [](const Track& track)
                {
                    return track.Extent.Right - track.Extent.Left > LeastSweepWidth && track.Extent.Bottom - track.Extent.Top > LeastSweepHeight;
                });
                if (!sweeps)
                {
                    continue;
                }
                for (Track& track : found)
                {
                    const GPointer<apt::CIH> stroke = holder->ChildAtDepth(track.Depth);
                    const apt::Bounds shape = ClipGeometry::Transform(frame.Geometry.LocalBounds(stroke), stroke->Matrix);
                    if (shape.IsValid())
                    {
                        track.FitEdges(std::min(shape.Right - shape.Left, shape.Bottom - shape.Top));
                    }
                    const std::span<const Point> points(track.Positions);
                    track.Horizontal.Measure(points, &Point::X, track.Extent.Left, track.Extent.Right);
                    track.Vertical.Measure(points, &Point::Y, track.Extent.Top, track.Extent.Bottom);
                }
                tracks = std::move(found);
                break;
            }
        }
        apt::Bounds list = RowBounds(rows.front());
        for (const GPointer<apt::CIH> listed : rows.subspan(1))
        {
            const apt::Bounds bounds = RowBounds(listed);
            list.Left = std::min(list.Left, bounds.Left);
            list.Top = std::min(list.Top, bounds.Top);
            list.Right = std::max(list.Right, bounds.Right);
            list.Bottom = std::max(list.Bottom, bounds.Bottom);
        }
        for (const Track& track : tracks)
        {
            if (track.Positions.empty())
            {
                continue;
            }
            const GPointer<apt::CIH> part = holder->ChildAtDepth(track.Depth);
            if (!part || part->Value.GetType() != apt::ValueType::CharacterSpriteInst || part->GetCharacter() != track.Character)
            {
                continue;
            }
            if (stageSpace)
            {
                part->SetVisible(true);
            }
            const Point point = track.Positions[std::min<std::size_t>(holderFrame, track.Positions.size() - 1)];
            // The stroke is measured about its pivot: measured where it was last placed, the
            // rounding would feed back into each frame.
            const apt::Matrix placed = part->Matrix;
            part->Matrix.X = part->Matrix.Y = 0.f;
            const apt::Bounds ink = frame.Geometry.ParentBounds(part);
            part->Matrix = placed;
            if (!ink.IsValid())
            {
                continue;
            }
            part->Matrix.X = track.Horizontal.Place(holderFrame, point.X, list.Left, list.Right, ink.Left, ink.Right);
            part->Matrix.Y = track.Vertical.Place(holderFrame, point.Y, list.Top, list.Bottom, ink.Top, ink.Bottom);
        }
    }

    apt::Bounds MenuOpeningGeometry::RowBounds(GPointer<apt::CIH> rowClip) const
    {
        const float x = rowClip->Matrix.X, y = rowClip->Matrix.Y;
        const float left = axes[0] * x + axes[2] * y;
        const float top = axes[1] * x + axes[3] * y;
        return { left + target.Left, top + target.Top, left + target.Right, top + target.Bottom };
    }

    void MenuOpeningGeometry::AlignFlash(const MenuFrame& frame, GPointer<apt::CIH> clip, GPointer<apt::CIH> rowClip) const
    {
        if (!target.IsValid())
        {
            return;
        }
        const apt::Bounds art = frame.Geometry.LocalBounds(clip);
        if (!art.IsValid())
        {
            return;
        }
        const apt::Bounds bounds = RowBounds(rowClip);
        const float sx = (bounds.Right - bounds.Left) / (art.Right - art.Left);
        const float sy = (bounds.Bottom - bounds.Top) / (art.Bottom - art.Top);
        clip->Matrix.A = sx;
        clip->Matrix.D = sy;
        clip->Matrix.X = bounds.Left - sx * art.Left;
        clip->Matrix.Y = bounds.Top - sy * art.Top;
    }
}
