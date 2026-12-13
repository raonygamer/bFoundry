#include <foundry/ui/animation/MovieInterpolation.hpp>

#include <foundry/ui/animation/ClipViewport.hpp>

#include <algorithm>
#include <bit>
#include <cmath>

namespace foundry::ui::animation
{
    namespace
    {
        /// Largest Apt clock step in milliseconds treated as continuous motion.
        constexpr std::uint32_t LongestSpan = 250;
        constexpr std::size_t XIndex = 4; ///< Horizontal translation channel of the sampled matrix.
        constexpr std::size_t YIndex = 5; ///< Vertical translation channel of the sampled matrix.
        /// Traversal bound for a sibling chain, including the top-level movie list.
        constexpr std::uint32_t MostChildren = 4096;
    }

    const MovieInterpolation::Transform& MovieInterpolation::ClipPose::GetLatest() const noexcept
    {
        return Changes.empty() ? Values : Changes.back().Values;
    }

    void MovieInterpolation::ClipPose::Record(std::uint32_t offset, const Transform& values)
    {
        if (GetLatest() == values)
        {
            return;
        }
        if (offset == 0)
        {
            Values = values;
        }
        else if (!Changes.empty() && Changes.back().Offset == offset)
        {
            Changes.back().Values = values;
        }
        else
        {
            Changes.push_back({ offset, values });
        }
    }

    bool MovieInterpolation::ClipPose::SamePlacement(const ClipPose& other) const noexcept
    {
        return Data == other.Data && Parent == other.Parent && Depth == other.Depth;
    }

    MovieInterpolation::Transform MovieInterpolation::Read(GPointer<const apt::CIH> clip) noexcept
    {
        const auto matrix = std::bit_cast<std::array<float, 6>>(clip->Matrix);
        const auto colours = std::bit_cast<std::array<float, 8>>(clip->CXForm);
        Transform values;
        std::ranges::copy(matrix, values.begin());
        std::ranges::copy(colours, values.begin() + matrix.size());
        return values;
    }

    void MovieInterpolation::Write(GPointer<apt::CIH> clip, const Transform& values) noexcept
    {
        std::array<float, 6> matrix;
        std::array<float, 8> colours;
        std::ranges::copy_n(values.begin(), matrix.size(), matrix.begin());
        std::ranges::copy_n(values.begin() + matrix.size(), colours.size(), colours.begin());
        clip->Matrix = std::bit_cast<apt::Matrix>(matrix);
        clip->CXForm = std::bit_cast<apt::CXForm>(colours);
    }

    void MovieInterpolation::Begin(const Draw& draw)
    {
        const bjit::guest::Address drawnRoot = draw.Root.GetAddress();
        if (drawnRoot != root || draw.Interval == 0)
        {
            previous.clear();
            current.clear();
            root = drawnRoot;
        }
        if (!draw.Root || draw.Interval == 0)
        {
            return;
        }
        ++drawIndex;
        const bool capture = current.empty() || draw.Tick != tick;
        if (capture)
        {
            previous.swap(current);
            current.clear();
            span = draw.Tick - tick;
            // A clock that went back starts a new movie; a draw may span several frames.
            if (span == 0 || span % draw.Interval != 0 || span > LongestSpan)
            {
                previous.clear();
            }
        }
        tick = draw.Tick;
        const std::uint32_t elapsed = span >= draw.Interval ? span - draw.Interval + std::min(draw.Remainder, draw.Interval) : 0;
        if (!draw.FirstMovie)
        {
            Visit(draw, draw.Root, capture, elapsed, false);
            return;
        }
        std::uint32_t count = 0;
        for (GPointer<apt::CIH> movie = draw.FirstMovie; movie && count < MostChildren; movie = movie->Next, ++count)
        {
            if (movie->Value.GetType() == apt::ValueType::CharacterAnimationInst)
            {
                Visit(draw, movie, capture, elapsed, false);
            }
        }
    }

    void MovieInterpolation::End()
    {
        for (const Change& change : changes)
        {
            Write(change.Clip, change.Values);
        }
        changes.clear();
        for (const Visibility& change : visibility)
        {
            change.Clip->SetVisible(change.Shown);
        }
        visibility.clear();
    }

    void MovieInterpolation::Visit(const Draw& draw, GPointer<apt::CIH> clip, bool capture, std::uint32_t elapsed, bool parentWrapped)
    {
        // The runtime's clips too: what its layout writes between frames is shown a frame
        // behind with their parents. A list's row out of its window is visited too, as it
        // may be drawn into it.
        const ClipViewport::Part* const window = ClipViewport::Find(clip);
        const bool shown = clip->IsVisible();
        const bool culled = window && !window->Window.Contains(clip->Matrix.Y);
        if (!shown && !culled)
        {
            return;
        }
        const GPointer<const apt::Character> character = clip->GetCharacter();
        const GPointer<apt::SpriteInst> data = clip->GetSprite();
        const std::uint32_t frame = character ? data->Frame : 0;
        ClipPose pose = { clip->Data, clip->Parent.GetAddress(), static_cast<std::uint32_t>(clip->GetDepth()), frame, Read(clip), {}, {} };
        const Transform original = pose.Values;
        // Its alignment is the caption's now: only the movie's motion is sampled.
        const float contentX = window ? window->ContentX : 0.f;
        pose.Values[XIndex] -= contentX;
        auto before = previous.find(clip.GetAddress());
        auto after = current.find(clip.GetAddress());
        auto& lastSamples = capture ? previous : current;
        const auto last = lastSamples.find(clip.GetAddress());
        // A clip not drawn last time, or placed anew, starts over.
        if (last == lastSamples.end() || last->second.LastDraw + 1 != drawIndex || !last->second.SamePlacement(pose))
        {
            if (before != previous.end())
            {
                previous.erase(before);
            }
            before = previous.end();
            if (after != current.end())
            {
                current.erase(after);
            }
            after = current.end();
        }
        if (after == current.end())
        {
            if (before != previous.end() && !parentWrapped)
            {
                for (std::size_t axis = 0; axis < 2; ++axis)
                {
                    pose.Travel[axis] = pose.Values[XIndex + axis] - before->second.GetLatest()[XIndex + axis];
                }
            }
            after = current.emplace(clip.GetAddress(), pose).first;
        }
        else
        {
            after->second.Record(std::min(draw.Remainder, draw.Interval), pose.Values);
        }
        after->second.LastDraw = drawIndex;
        if (before == previous.end())
        {
            if (after->second.Values != pose.Values)
            {
                changes.push_back({ clip, original });
                Transform values = after->second.Values;
                values[XIndex] += contentX;
                Write(clip, values);
            }
        }
        else
        {
            bool saved = false;
            Transform values = pose.Values;
            for (std::size_t index = 0; index < pose.Values.size(); ++index)
            {
                float from = before->second.Values[index];
                float to = after->second.Values[index];
                // Shown a frame behind Apt. What input and the layout change between
                // frames keeps its own time, each channel apart.
                std::uint32_t start = 0, end = span;
                for (const Sample& change : before->second.Changes)
                {
                    if (change.Values[index] == from)
                    {
                        continue;
                    }
                    if (change.Offset > elapsed)
                    {
                        to = change.Values[index];
                        end = change.Offset;
                        break;
                    }
                    from = change.Values[index];
                    start = change.Offset;
                }
                if (from == to && pose.Values[index] == to)
                {
                    continue;
                }
                if (parentWrapped && (index == XIndex || index == YIndex) && start == 0 && end == span)
                {
                    // A tiled strip goes back to its start as its parent's timeline loops:
                    // the last step goes on the way it went across the seam.
                    const float step = before->second.Travel[index - XIndex];
                    if (step * (to - from) < 0.f && std::abs(to - from) > 2.f * std::abs(step))
                    {
                        to = from + step;
                    }
                }
                if (!saved)
                {
                    changes.push_back({ clip, original });
                    saved = true;
                }
                values[index] = std::lerp(from, to, end > start ? std::clamp(static_cast<float>(elapsed - start) / static_cast<float>(end - start), 0.f, 1.f) : 1.f);
            }
            if (saved)
            {
                values[XIndex] += contentX;
                Write(clip, values);
            }
        }
        if (window && window->Window.Contains(clip->Matrix.Y) != shown)
        {
            visibility.push_back({ clip, shown });
            clip->SetVisible(!shown);
        }
        const bool wrapped = character && character->Count > 1 && clip->IsPlaying() && before != previous.end() && before->second.Frame + 1 == character->Count && frame == 0;
        std::uint32_t count = 0;
        for (GPointer<apt::CIH> child = clip->GetFirstChild(); child && count < MostChildren; child = child->Next, ++count)
        {
            Visit(draw, child, capture, elapsed, wrapped);
        }
    }
}
