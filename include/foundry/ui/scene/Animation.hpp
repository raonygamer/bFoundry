#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Node.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace foundry::ui::scene
{
    class NodeTree;

    /// How a value goes from one key to the next.
    enum class Curve : std::uint8_t
    {
        /// Constant rate between keys.
        Linear,
        /// Holds the key before until the next.
        Step,
        /// Accelerate quadratically.
        EaseIn,
        /// Decelerate quadratically.
        EaseOut,
        EaseInOut ///< Smooth cubic with zero slopes at both ends.
    };

    /// Maps elapsed progress to the fraction of a transition completed.
    ///
    /// @param curve Interpolation rule on the destination key.
    /// @param u Fraction of the interval, clamped to zero through one.
    /// @return Fraction of the value change to apply.
    FOUNDRY_API float Eased(Curve curve, float u) noexcept;

    /// Target value and the easing used to reach it.
    struct Keyframe
    {
        /// Seconds from the clip's start.
        float Time = 0.f;
        float Value = 0.f; ///< Property value at the key time.
        /// From the key before to this one.
        Curve Ease = Curve::Linear;
    };

    /// The fields of a node's Transform a track moves. Rotation is interpolated as a number, so that keys that
    /// turn the long way are kept apart by more than half a turn. Visible shows the node from 0.5 up.
    enum class AnimatedProperty : std::uint8_t
    {
        /// Offset right in parent units.
        TranslationX,
        /// Offset down in parent units.
        TranslationY,
        /// Horizontal multiplier about the pivot.
        ScaleX,
        /// Vertical multiplier about the pivot.
        ScaleY,
        /// Both axes alike.
        Scale,
        /// Angle in radians without wrapping.
        Rotation,
        /// Alpha multiplier for the node and its children.
        Opacity,
        /// Show the subtree for values of at least one half.
        Visible,
        /// Apply one gain to all three RGB channels.
        ColourMultiply,
        /// Add one offset to all three RGB channels.
        ColourAdd,
        /// Gain on red alone.
        MultiplyRed,
        /// Gain on green alone.
        MultiplyGreen,
        /// Gain on blue alone.
        MultiplyBlue,
        /// Offset after scaling red.
        AddRed,
        /// Offset after scaling green.
        AddGreen,
        AddBlue ///< Offset after scaling blue.
    };

    /// Time-ordered samples for one property of a target node.
    struct FOUNDRY_API AnimationTrack
    {
        /// Relative path such as glint or row/label, empty to animate the owning node.
        std::string Target = {};
        AnimatedProperty Property = AnimatedProperty::Opacity; ///< Transform field to update.
        /// In time order.
        std::vector<Keyframe> Keys = {};

        /// Interpolates according to the destination key's curve.
        ///
        /// @param time Seconds from the start of the clip.
        /// @return Sampled value, holding the endpoint outside the key range, or zero without keys.
        float ValueAt(float time) const noexcept;
    };

    /// Tracks shared by playback components.
    ///
    /// @note Build once and keep immutable during playback.
    struct FOUNDRY_API AnimationClip
    {
        std::vector<AnimationTrack> Tracks; ///< Channels evaluated in order, with later writes taking precedence.
        /// Duration in seconds, zero to derive it from the last key.
        float Length = 0.f;

        /// Finds the duration used for looping or stopping.
        ///
        /// @return Positive explicit length, otherwise the latest key time or zero with no keys.
        float GetLength() const noexcept;
    };

    /// Plays a clip on its node and the nodes under it, which animate does each frame. Its tracks write the
    /// nodes' Transforms where their values change, which transforms the tree again and lays nothing out.
    struct FOUNDRY_API Animation
    {
        /// Playback policy at the clip boundary.
        enum class Ending : std::uint8_t
        {
            /// Holds the last values and stops playing.
            Stop,
            Loop ///< Wrap the clock at a positive duration, retaining any excess time.
        };

        std::shared_ptr<const AnimationClip> Clip; ///< Shared immutable source of tracks, null for no playback.
        /// Seconds into playback. A negative value delays all track writes until zero.
        float Time = 0.f;
        float Speed = 1.f;           ///< Clip seconds advanced per elapsed second.
        bool Playing = true;         ///< Whether Animate should advance the clock and apply keys.
        Ending AtEnd = Ending::Stop; ///< Policy for reaching the clip's duration.
        /// Multiplies its translation tracks' values on each axis, to play a clip made for one shape of space in
        /// another.
        Point Stretch = { 1.f, 1.f };

        /// Its tracks' nodes, as animate last found them for Bound.
        std::vector<NodeID> Targets = {};
        const AnimationClip* Bound = nullptr; ///< Identity of the clip whose targets are cached.

        /// Starts or resumes playback at a specified time.
        ///
        /// @param at Seconds into the clip, negative to delay applying tracks.
        void Play(float at = 0.f) noexcept
        {
            Time = at;
            Playing = true;
        }
    };

    /// Advances playing clips and writes changed transforms, skipping stale or unresolved targets.
    ///
    /// @param tree Tree holding the animations and their targets.
    /// @param seconds Elapsed real time before playback speed is applied.
    /// @note Run on the title's thread as the scene frame begins, before layout.
    FOUNDRY_API void Animate(NodeTree& tree, float seconds);
}
