#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/Component.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace foundry::ui::widgets
{
    class Widget;

    // A widget's property a Tween or an Animation moves.
    enum class Property : std::uint8_t
    {
        X,
        Y,
        Width,
        Height,
        ScaleX,
        ScaleY,
        Rotation,
        Opacity
    };

    // How a Tween's progress, from 0 to 1, becomes its value's.
    enum class Easing : std::uint8_t
    {
        Linear,
        InCubic,
        OutCubic,
        InOutCubic,
        // Overshoots a little, then settles.
        OutBack
    };

    // progress through easing, both from 0 to 1.
    float ease(Easing easing, float progress) noexcept;

    // Plays keyframes on properties of its widget and of the widgets under it, by name, as a
    // movie's timeline moves its clips: each track holds its property at its first key's value
    // before it, goes from key to key by the later key's easing, and holds the last after it.
    // Stopped until played; played, it sets its first frame at once. See docs/ui-scenes.md.
    class FOUNDRY_API Animation : public Component
    {
    public:
        struct Key
        {
            // Seconds from the start.
            float Time = 0.f;
            float Value = 0.f;
            // From the key before to this one.
            Easing Curve = Easing::Linear;
        };

        struct Track
        {
            // The widget under the animation's, as "bar" or "rails/left"; empty for its own.
            std::string Path;
            Property Target = Property::X;
            // By time.
            std::vector<Key> Keys;
            // Where set, takes the value in place of Target, as a component's own: given the
            // widget at Path.
            std::function<void(Widget&, float)> Apply;
        };

        explicit Animation(std::string name) :
            Name(std::move(name))
        {
        }

        // How the widget finds it (Widget::animation).
        std::string Name;
        std::vector<Track> Tracks;
        // Whether it starts again at its end, without OnDone.
        bool Loops = false;
        // Times as fast.
        float Speed = 1.f;
        // As it reaches its end.
        std::function<void()> OnDone;

        Animation& track(std::string path, Property target, std::vector<Key> keys);
        Animation& track(std::string path, std::function<void(Widget&, float)> apply, std::vector<Key> keys);

        // From the start; its first frame is set now.
        void play();
        // Where it is.
        void stop() noexcept;
        // Sets the frame at seconds from the start, playing or not.
        void seek(float seconds);

        bool playing() const noexcept
        {
            return m_Playing;
        }

        // Its last key's time.
        float length() const noexcept;

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        void apply();

        float m_Time = 0.f;
        bool m_Playing = false;
    };
}
