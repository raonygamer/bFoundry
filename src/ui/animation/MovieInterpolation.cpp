#include <foundry/ui/animation/MovieInterpolation.hpp>

#include <foundry/ui/animation/ClipViewport.hpp>

#include <algorithm>
#include <bit>
#include <cmath>

namespace foundry::ui::animation
{
    namespace
    {
        // A span of Apt's clock longer than this is a new movie, not motion.
        constexpr std::uint32_t LongestSpan = 250;
        constexpr std::size_t XIndex = 4;
        constexpr std::size_t YIndex = 5;
        constexpr std::uint32_t MostChildren = 4096;
    }

    const MovieInterpolation::Transform& MovieInterpolation::ClipPose::latest() const noexcept
    {
        return Changes.empty() ? Values : Changes.back().Values;
    }

    void MovieInterpolation::ClipPose::record(std::uint32_t offset, const Transform& values)
    {
        if (latest() == values)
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

    bool MovieInterpolation::ClipPose::samePlacement(const ClipPose& other) const noexcept
    {
        return Data == other.Data && Parent == other.Parent && Depth == other.Depth;
    }

    MovieInterpolation::Transform MovieInterpolation::read(GPointer<const apt::CIH> clip) noexcept
    {
        const auto matrix = std::bit_cast<std::array<float, 6>>(clip->Matrix);
        const auto colours = std::bit_cast<std::array<float, 8>>(clip->CXForm);
        Transform values;
        std::ranges::copy(matrix, values.begin());
        std::ranges::copy(colours, values.begin() + matrix.size());
        return values;
    }

    void MovieInterpolation::write(GPointer<apt::CIH> clip, const Transform& values) noexcept
    {
        std::array<float, 6> matrix;
        std::array<float, 8> colours;
        std::ranges::copy_n(values.begin(), matrix.size(), matrix.begin());
        std::ranges::copy_n(values.begin() + matrix.size(), colours.size(), colours.begin());
        clip->Matrix = std::bit_cast<apt::Matrix>(matrix);
        clip->CXForm = std::bit_cast<apt::CXForm>(colours);
    }

    void MovieInterpolation::begin(const Draw& draw)
    {
        const bjit::guest::Address root = draw.Root.address();
        if (root != m_Root || draw.Interval == 0)
        {
            m_Previous.clear();
            m_Current.clear();
            m_Root = root;
        }
        if (!draw.Root || draw.Interval == 0)
        {
            return;
        }
        ++m_DrawIndex;
        const bool capture = m_Current.empty() || draw.Tick != m_Tick;
        if (capture)
        {
            m_Previous.swap(m_Current);
            m_Current.clear();
            m_Span = draw.Tick - m_Tick;
            // A clock that went back starts a new movie; a draw may span several frames.
            if (m_Span == 0 || m_Span % draw.Interval != 0 || m_Span > LongestSpan)
            {
                m_Previous.clear();
            }
        }
        m_Tick = draw.Tick;
        const std::uint32_t elapsed = m_Span >= draw.Interval ? m_Span - draw.Interval + std::min(draw.Remainder, draw.Interval) : 0;
        if (!draw.FirstMovie)
        {
            visit(draw, draw.Root, capture, elapsed, false);
            return;
        }
        std::uint32_t count = 0;
        for (GPointer<apt::CIH> movie = draw.FirstMovie; movie && count < MostChildren; movie = movie->Next, ++count)
        {
            if (movie->Value.type() == apt::ValueType::CharacterAnimationInst)
            {
                visit(draw, movie, capture, elapsed, false);
            }
        }
    }

    void MovieInterpolation::end()
    {
        for (const Change& change : m_Changes)
        {
            write(change.Clip, change.Values);
        }
        m_Changes.clear();
        for (const Visibility& change : m_Visibility)
        {
            change.Clip->setVisible(change.Shown);
        }
        m_Visibility.clear();
    }

    void MovieInterpolation::visit(const Draw& draw, GPointer<apt::CIH> clip, bool capture, std::uint32_t elapsed, bool parentWrapped)
    {
        // The runtime's clips too: what its layout writes between frames is shown a frame
        // behind with their parents. A list's row out of its window is visited too, as it
        // may be drawn into it.
        const ClipViewport::Part* const window = ClipViewport::find(clip);
        const bool shown = clip->visible();
        const bool culled = window && !window->Window.contains(clip->Matrix.Y);
        if (!shown && !culled)
        {
            return;
        }
        const GPointer<const apt::Character> character = clip->character();
        const GPointer<apt::SpriteInst> data = clip->sprite();
        const std::uint32_t frame = character ? data->Frame : 0;
        ClipPose pose = { clip->Data, clip->Parent.address(), static_cast<std::uint32_t>(clip->depth()), frame, read(clip), {}, {} };
        const Transform original = pose.Values;
        // Its alignment is the caption's now: only the movie's motion is sampled.
        const float contentX = window ? window->ContentX : 0.f;
        pose.Values[XIndex] -= contentX;
        auto before = m_Previous.find(clip.address());
        auto after = m_Current.find(clip.address());
        auto& lastSamples = capture ? m_Previous : m_Current;
        const auto last = lastSamples.find(clip.address());
        // A clip not drawn last time, or placed anew, starts over.
        if (last == lastSamples.end() || last->second.LastDraw + 1 != m_DrawIndex || !last->second.samePlacement(pose))
        {
            if (before != m_Previous.end())
            {
                m_Previous.erase(before);
            }
            before = m_Previous.end();
            if (after != m_Current.end())
            {
                m_Current.erase(after);
            }
            after = m_Current.end();
        }
        if (after == m_Current.end())
        {
            if (before != m_Previous.end() && !parentWrapped)
            {
                for (std::size_t axis = 0; axis < 2; ++axis)
                {
                    pose.Travel[axis] = pose.Values[XIndex + axis] - before->second.latest()[XIndex + axis];
                }
            }
            after = m_Current.emplace(clip.address(), pose).first;
        }
        else
        {
            after->second.record(std::min(draw.Remainder, draw.Interval), pose.Values);
        }
        after->second.LastDraw = m_DrawIndex;
        if (before == m_Previous.end())
        {
            if (after->second.Values != pose.Values)
            {
                m_Changes.push_back({ clip, original });
                Transform values = after->second.Values;
                values[XIndex] += contentX;
                write(clip, values);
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
                std::uint32_t start = 0, end = m_Span;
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
                if (parentWrapped && (index == XIndex || index == YIndex) && start == 0 && end == m_Span)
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
                    m_Changes.push_back({ clip, original });
                    saved = true;
                }
                values[index] = std::lerp(from, to, end > start ? std::clamp(static_cast<float>(elapsed - start) / static_cast<float>(end - start), 0.f, 1.f) : 1.f);
            }
            if (saved)
            {
                values[XIndex] += contentX;
                write(clip, values);
            }
        }
        if (window && window->Window.contains(clip->Matrix.Y) != shown)
        {
            m_Visibility.push_back({ clip, shown });
            clip->setVisible(!shown);
        }
        const bool wrapped = character && character->Count > 1 && clip->playing() && before != m_Previous.end() && before->second.Frame + 1 == character->Count && frame == 0;
        std::uint32_t count = 0;
        for (GPointer<apt::CIH> child = clip->firstChild(); child && count < MostChildren; child = child->Next, ++count)
        {
            visit(draw, child, capture, elapsed, wrapped);
        }
    }
}
