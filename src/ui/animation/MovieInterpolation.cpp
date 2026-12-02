#include "MovieInterpolation.hpp"
#include "ClipViewport.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ui
{
    using namespace blackout::movie;

    MovieInterpolation& MovieInterpolation::instance()
    {
        static MovieInterpolation s_Motion;
        return s_Motion;
    }

    bool MovieInterpolation::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::ClipMotion s_Service{ [](const blackout::MenuDraw& draw, bool enabled)
        {
            instance().begin(draw, enabled);
        }, []
        {
            instance().end();
        } };
        return api.publishService(blackout::ClipMotionService, &s_Service);
    }

    const MovieInterpolation::Transform& MovieInterpolation::ClipPose::latest() const
    {
        return Changes.empty() ? Values : Changes.back().Values;
    }

    void MovieInterpolation::ClipPose::record(std::uint32_t offset, const Transform& values)
    {
        if (latest() == values)
            return;
        if (!offset)
            Values = values;
        else if (!Changes.empty() && Changes.back().Offset == offset)
            Changes.back().Values = values;
        else
            Changes.push_back({ offset, values });
    }

    bool MovieInterpolation::ClipPose::samePlacement(const ClipPose& other) const
    {
        return Data == other.Data && Parent == other.Parent && Depth == other.Depth;
    }

    MovieInterpolation::Transform MovieInterpolation::read(ClipHandle clip)
    {
        Transform values;
        std::memcpy(values.data(), &clip->Transform, sizeof(clip->Transform));
        std::memcpy(values.data() + 6, clip->Colours, sizeof(clip->Colours));
        return values;
    }

    void MovieInterpolation::write(ClipHandle clip, const Transform& values)
    {
        std::memcpy(&clip->Transform, values.data(), sizeof(clip->Transform));
        std::memcpy(clip->Colours, values.data() + 6, sizeof(clip->Colours));
    }

    void MovieInterpolation::begin(const blackout::MenuDraw& draw, bool enabled)
    {
        const auto root = enabled ? draw.Root : 0, interval = draw.Interval, tick = draw.Tick;
        if (root != m_Root || !interval)
        {
            m_Previous.clear();
            m_Current.clear();
            m_Root = root;
        }
        if (!root || !interval)
            return;
        ++m_DrawIndex;
        bool first = m_Current.empty();
        bool capture = first || tick != m_Tick;
        if (capture)
        {
            m_Previous.swap(m_Current);
            m_Current.clear();
            m_Span = tick - m_Tick;
            // A clock reset starts a new movie. A draw can span several native frames.
            if (!m_Span || m_Span % interval || m_Span > 250)
                m_Previous.clear();
        }
        m_Tick = tick;
        const auto elapsed = m_Span >= interval ? m_Span - interval + std::min(draw.Remainder, interval) : 0u;
        if (!draw.FirstMovie)
            visit(draw, ClipHandle(root), capture, elapsed, false);
        else
            for (ClipHandle movie(draw.FirstMovie); movie; movie = movie->Next)
                if (clipType(movie) == MovieType)
                    visit(draw, movie, capture, elapsed, false);
    }

    void MovieInterpolation::end()
    {
        for (const auto& change : m_Changes)
            write(change.Clip, change.Values);
        m_Changes.clear();
        for (const auto& change : m_VisibilityChanges) showClip(change.Clip, change.Shown);
        m_VisibilityChanges.clear();
    }

    void MovieInterpolation::visit(const blackout::MenuDraw& draw, ClipHandle clip, bool capture, std::uint32_t elapsed, bool parentWrapped)
    {
        const auto window = ClipViewport::find(clip);
        const bool shown = (clip->Flags & ShownFlag) != 0;
        const bool culled = window && !window->Window.contains(clip->Transform.Y);
        if (!shown && !culled && !draw.isAnchor(clip.address()))
            return;
        const auto character = blackout::movie::character(clip);
        const auto frame = character ? clip->Data->Frame : 0;
        ClipPose pose{ clip->Data.address(), clip->Parent.address(), static_cast<std::uint32_t>(depth(clip)), frame, read(clip) };
        const auto original = pose.Values;
        // Alignment belongs to the currently bound caption. Sample only the movie motion.
        const float contentX = window ? window->ContentX : 0.f;
        pose.Values[4] -= contentX;
        auto before = m_Previous.find(clip.address());
        auto after = m_Current.find(clip.address());
        auto& lastSamples = capture ? m_Previous : m_Current;
        const auto last = lastSamples.find(clip.address());
        if (last == lastSamples.end() || last->second.LastDraw + 1 != m_DrawIndex || !last->second.samePlacement(pose))
        {
            if (before != m_Previous.end())
                m_Previous.erase(before);
            before = m_Previous.end();
            if (after != m_Current.end())
                m_Current.erase(after);
            after = m_Current.end();
        }
        if (after == m_Current.end())
        {
            if (before != m_Previous.end() && !parentWrapped)
                for (size_t axis = 0; axis < 2; ++axis)
                    pose.Travel[axis] = pose.Values[4 + axis] - before->second.latest()[4 + axis];
            after = m_Current.emplace(clip.address(), pose).first;
        }
        else
            after->second.record(std::min(draw.Remainder, draw.Interval), pose.Values);
        after->second.LastDraw = m_DrawIndex;
        if (before == m_Previous.end())
        {
            if (after->second.Values != pose.Values)
            {
                m_Changes.push_back({ clip, original });
                auto matrix = after->second.Values;
                matrix[4] += contentX;
                write(clip, matrix);
            }
        }
        else
        {
            bool saved = false;
            auto matrix = pose.Values;
            for (size_t i = 0; i < pose.Values.size(); ++i)
            {
                float from = before->second.Values[i], to = after->second.Values[i];
                // Present one native frame behind simulation. Input and layout may write
                // between ticks; retain those sample times independently per channel.
                std::uint32_t start = 0, end = m_Span;
                for (const auto& change : before->second.Changes)
                {
                    if (change.Values[i] == from)
                        continue;
                    if (change.Offset > elapsed)
                    {
                        to = change.Values[i];
                        end = change.Offset;
                        break;
                    }
                    from = change.Values[i];
                    start = change.Offset;
                }
                if (from == to && pose.Values[i] == to)
                    continue;
                if (parentWrapped && i >= 4 && i < 6 && start == 0 && end == m_Span)
                {
                    // A tiled strip resets its origin when its parent's movie loops.
                    // Finish the last step in the outgoing direction across that seam.
                    float step = before->second.Travel[i - 4];
                    if (step * (to - from) < 0 && std::abs(to - from) > 2 * std::abs(step))
                        to = from + step;
                }
                if (!saved)
                    m_Changes.push_back({ clip, original });
                saved = true;
                matrix[i] = std::lerp(from, to, end > start ? std::clamp(float(elapsed - start) / float(end - start), 0.f, 1.f) : 1.f);
            }
            if (saved)
            {
                matrix[4] += contentX;
                write(clip, matrix);
            }
        }
        if (window && (shown || culled) && window->Window.contains(clip->Transform.Y) != shown)
        {
            m_VisibilityChanges.push_back({ clip, shown });
            showClip(clip, !shown);
        }
        const bool wrapped = character && character->Count > 1 && (clip->Data->Flags & PlayingFlag) && before != m_Previous.end() && before->second.Frame + 1 == character->Count && !frame;
        for (auto child = firstChild(clip); child; child = child->Next)
            visit(draw, child, capture, elapsed, wrapped);
    }
}
