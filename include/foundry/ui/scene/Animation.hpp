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

    // How a value goes from one key to the next.
    enum class Curve : std::uint8_t
    {
        Linear,
        // Holds the key before until the next.
        Step,
        EaseIn,
        EaseOut,
        EaseInOut
    };

    // Where a curve has gone at u, from 0 to 1 of the way between two keys.
    FOUNDRY_API float Eased(Curve curve, float u) noexcept;

    struct Keyframe
    {
        // Seconds from the clip's start.
        float Time = 0.f;
        float Value = 0.f;
        // From the key before to this one.
        Curve Ease = Curve::Linear;
    };

    // The fields of a node's Transform a track moves. Rotation is interpolated as a number,
    // so that keys that turn the long way are kept apart by more than half a turn. Visible
    // shows the node from 0.5 up.
    enum class AnimatedProperty : std::uint8_t
    {
        TranslationX,
        TranslationY,
        ScaleX,
        ScaleY,
        // Both axes alike.
        Scale,
        Rotation,
        Opacity,
        Visible,
        // The colour transform's multiply and add: on red, green and blue alike, or on one.
        ColourMultiply,
        ColourAdd,
        MultiplyRed,
        MultiplyGreen,
        MultiplyBlue,
        AddRed,
        AddGreen,
        AddBlue
    };

    struct FOUNDRY_API AnimationTrack
    {
        // The node it moves: the animation's own where empty, or one under it by its names,
        // as "glint" or "row/label".
        std::string Target = {};
        AnimatedProperty Property = AnimatedProperty::Opacity;
        // In time order.
        std::vector<Keyframe> Keys = {};

        // Its value at time: the first key's before it, the last's after.
        float ValueAt(float time) const noexcept;
    };

    // Keyed tracks, plain data, shared by the animations that play them: built once and
    // never changed while played.
    struct FOUNDRY_API AnimationClip
    {
        std::vector<AnimationTrack> Tracks;
        // In seconds; 0 for the last key's time.
        float Length = 0.f;

        float GetLength() const noexcept;
    };

    // Plays a clip on its node and the nodes under it, which animate does each frame. Its
    // tracks write the nodes' Transforms where their values change, which transforms the
    // tree again and lays nothing out.
    struct FOUNDRY_API Animation
    {
        enum class Ending : std::uint8_t
        {
            // Holds the last values and stops playing.
            Stop,
            Loop
        };

        std::shared_ptr<const AnimationClip> Clip;
        // Seconds into the clip; below 0, how long it waits to start, applying nothing.
        float Time = 0.f;
        float Speed = 1.f;
        bool Playing = true;
        Ending AtEnd = Ending::Stop;
        // Multiplies its translation tracks' values on each axis, to play a clip made for one
        // shape of space in another.
        Point Stretch = { 1.f, 1.f };

        // Its tracks' nodes, as animate last found them for Bound.
        std::vector<NodeID> Targets = {};
        const AnimationClip* Bound = nullptr;

        // Plays from at, seconds into the clip.
        void Play(float at = 0.f) noexcept
        {
            Time = at;
            Playing = true;
        }
    };

    // Advances every animation of tree by seconds and applies it: on the title's thread, as
    // a scene's frame begins, before the tree is laid out.
    FOUNDRY_API void Animate(NodeTree& tree, float seconds);
}
