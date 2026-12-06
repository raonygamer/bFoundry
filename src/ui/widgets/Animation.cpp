#include <foundry/ui/widgets/Animation.hpp>

#include <foundry/ui/widgets/Widget.hpp>

#include <algorithm>
#include <cmath>

namespace foundry::ui::widgets
{
    float ease(Easing easing, float progress) noexcept
    {
        const float p = std::clamp(progress, 0.f, 1.f);
        switch (easing)
        {
        case Easing::Linear:
            return p;
        case Easing::InCubic:
            return p * p * p;
        case Easing::OutCubic: {
            const float rest = 1.f - p;
            return 1.f - rest * rest * rest;
        }
        case Easing::InOutCubic: {
            if (p < 0.5f)
            {
                return 4.f * p * p * p;
            }
            const float rest = -2.f * p + 2.f;
            return 1.f - rest * rest * rest * 0.5f;
        }
        case Easing::OutBack: {
            constexpr float Overshoot = 1.70158f;
            const float rest = p - 1.f;
            return 1.f + (Overshoot + 1.f) * rest * rest * rest + Overshoot * rest * rest;
        }
        }
        return p;
    }

    Animation& Animation::track(std::string path, Property target, std::vector<Key> keys)
    {
        std::ranges::stable_sort(keys, {}, &Key::Time);
        Tracks.push_back({ .Path = std::move(path), .Target = target, .Keys = std::move(keys), .Apply = {} });
        return *this;
    }

    Animation& Animation::track(std::string path, std::function<void(Widget&, float)> apply, std::vector<Key> keys)
    {
        track(std::move(path), Property::X, std::move(keys));
        Tracks.back().Apply = std::move(apply);
        return *this;
    }

    void Animation::play()
    {
        m_Playing = true;
        seek(0.f);
    }

    void Animation::stop() noexcept
    {
        m_Playing = false;
    }

    void Animation::seek(float seconds)
    {
        m_Time = std::clamp(seconds, 0.f, length());
        apply();
    }

    float Animation::length() const noexcept
    {
        float last = 0.f;
        for (const Track& track : Tracks)
        {
            if (!track.Keys.empty())
            {
                last = std::max(last, track.Keys.back().Time);
            }
        }
        return last;
    }

    void Animation::update(const scene::FrameTime& time, scene::SceneInput&)
    {
        if (!m_Playing)
        {
            return;
        }
        const float end = length();
        m_Time += time.Delta * std::max(Speed, 0.f);
        if (m_Time < end)
        {
            apply();
            return;
        }
        if (Loops && end > 0.f)
        {
            m_Time = std::fmod(m_Time, end);
            apply();
            return;
        }
        m_Time = end;
        apply();
        m_Playing = false;
        if (OnDone)
        {
            const std::function<void()> done = OnDone;
            done();
        }
    }

    void Animation::apply()
    {
        for (const Track& track : Tracks)
        {
            Widget* const target = track.Path.empty() ? &widget() : widget().find(track.Path);
            if (!target || track.Keys.empty())
            {
                continue;
            }
            const auto set = [&](float value)
            {
                if (track.Apply)
                {
                    track.Apply(*target, value);
                }
                else
                {
                    target->set(track.Target, value);
                }
            };
            const auto after = std::ranges::upper_bound(track.Keys, m_Time, {}, &Key::Time);
            if (after == track.Keys.begin())
            {
                set(after->Value);
                continue;
            }
            if (after == track.Keys.end())
            {
                set(track.Keys.back().Value);
                continue;
            }
            const Key& from = *(after - 1);
            const float span = after->Time - from.Time;
            const float progress = span > 0.f ? (m_Time - from.Time) / span : 1.f;
            set(from.Value + (after->Value - from.Value) * ease(after->Curve, progress));
        }
    }
}
