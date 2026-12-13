#include <foundry/ui/scene/Animation.hpp>

#include <foundry/ui/scene/NodeTree.hpp>

#include <algorithm>
#include <cmath>
#include <span>

namespace foundry::ui::scene
{
    namespace
    {
        /// Prepares a transform with one channel replaced.
        ///
        /// @param current Transform before this track.
        /// @param property Channel to change.
        /// @param value Sampled and stretched value.
        /// @param changed Output transform including unchanged channels.
        /// @return True if the resulting transform differs.
        bool Apply(const Transform& current, AnimatedProperty property, float value, Transform& changed) noexcept
        {
            changed = current;
            switch (property)
            {
            case AnimatedProperty::TranslationX:
                changed.Translation.X = value;
                break;
            case AnimatedProperty::TranslationY:
                changed.Translation.Y = value;
                break;
            case AnimatedProperty::ScaleX:
                changed.Scale.X = value;
                break;
            case AnimatedProperty::ScaleY:
                changed.Scale.Y = value;
                break;
            case AnimatedProperty::Scale:
                changed.Scale = { value, value };
                break;
            case AnimatedProperty::Rotation:
                changed.Rotation = value;
                break;
            case AnimatedProperty::Opacity:
                changed.Opacity = value;
                break;
            case AnimatedProperty::Visible:
                changed.Visible = value >= 0.5f;
                break;
            case AnimatedProperty::ColourMultiply:
                changed.Colour.Multiply = { value, value, value };
                break;
            case AnimatedProperty::ColourAdd:
                changed.Colour.Add = { value, value, value };
                break;
            case AnimatedProperty::MultiplyRed:
            case AnimatedProperty::MultiplyGreen:
            case AnimatedProperty::MultiplyBlue:
                changed.Colour.Multiply[static_cast<std::size_t>(property) - static_cast<std::size_t>(AnimatedProperty::MultiplyRed)] = value;
                break;
            case AnimatedProperty::AddRed:
            case AnimatedProperty::AddGreen:
            case AnimatedProperty::AddBlue:
                changed.Colour.Add[static_cast<std::size_t>(property) - static_cast<std::size_t>(AnimatedProperty::AddRed)] = value;
                break;
            }
            return changed != current;
        }

        /// Resolves every track path relative to the node playing the clip.
        ///
        /// @param tree Tree to search.
        /// @param owner Owner and default target.
        /// @param animation Playback state with a valid clip, receiving the resolved handles.
        void Bind(const NodeTree& tree, NodeID owner, Animation& animation)
        {
            const AnimationClip& clip = *animation.Clip;
            animation.Targets.clear();
            animation.Targets.reserve(clip.Tracks.size());
            for (const AnimationTrack& track : clip.Tracks)
            {
                animation.Targets.push_back(track.Target.empty() ? owner : tree.Find(owner, track.Target));
            }
            animation.Bound = &clip;
        }
    }

    float Eased(Curve curve, float u) noexcept
    {
        u = std::clamp(u, 0.f, 1.f);
        switch (curve)
        {
        case Curve::Linear:
            return u;
        case Curve::Step:
            return u < 1.f ? 0.f : 1.f;
        case Curve::EaseIn:
            return u * u;
        case Curve::EaseOut:
            return u * (2.f - u);
        case Curve::EaseInOut:
            return u * u * (3.f - 2.f * u);
        }
        return u;
    }

    float AnimationTrack::ValueAt(float time) const noexcept
    {
        if (Keys.empty())
        {
            return 0.f;
        }
        if (time <= Keys.front().Time)
        {
            return Keys.front().Value;
        }
        if (time >= Keys.back().Time)
        {
            return Keys.back().Value;
        }
        const auto next = std::ranges::upper_bound(Keys, time, {}, &Keyframe::Time);
        const Keyframe& before = *(next - 1);
        const float span = next->Time - before.Time;
        const float u = span > 0.f ? (time - before.Time) / span : 1.f;
        return before.Value + (next->Value - before.Value) * Eased(next->Ease, u);
    }

    float AnimationClip::GetLength() const noexcept
    {
        if (Length > 0.f)
        {
            return Length;
        }
        float last = 0.f;
        for (const AnimationTrack& track : Tracks)
        {
            if (!track.Keys.empty())
            {
                last = std::max(last, track.Keys.back().Time);
            }
        }
        return last;
    }

    void Animate(NodeTree& tree, float seconds)
    {
        ComponentArray<Animation>& animations = tree.GetComponents<Animation>();
        const std::span<Animation> all = animations.All();
        for (std::size_t index = 0; index < all.size(); index++)
        {
            Animation& animation = all[index];
            if (!animation.Clip || !animation.Playing)
            {
                continue;
            }
            const AnimationClip& clip = *animation.Clip;
            const float length = clip.GetLength();
            animation.Time += seconds * animation.Speed;
            if (animation.Time < 0.f)
            {
                continue;
            }
            float at = animation.Time;
            if (animation.AtEnd == Animation::Ending::Loop && length > 0.f)
            {
                animation.Time = std::fmod(animation.Time, length);
                at = animation.Time;
            }
            else if (at >= length)
            {
                at = length;
                animation.Playing = false;
            }
            const NodeID owner = tree.NodeAt(animations.OwnerAt(static_cast<std::uint32_t>(index)));
            if (animation.Bound != &clip || animation.Targets.size() != clip.Tracks.size())
            {
                Bind(tree, owner, animation);
            }
            for (std::size_t track = 0; track < clip.Tracks.size(); track++)
            {
                const NodeID target = animation.Targets[track];
                if (!tree.IsAlive(target))
                {
                    continue;
                }
                const AnimationTrack& keys = clip.Tracks[track];
                float value = keys.ValueAt(at);
                if (keys.Property == AnimatedProperty::TranslationX)
                {
                    value *= animation.Stretch.X;
                }
                else if (keys.Property == AnimatedProperty::TranslationY)
                {
                    value *= animation.Stretch.Y;
                }
                Transform changed;
                if (Apply(tree.GetTransform(target), keys.Property, value, changed))
                {
                    tree.EditTransform(target) = changed;
                }
            }
        }
    }
}
