#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/MovieData.hpp>
#include <foundry/ui/widgets/Component.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::ui::widgets
{
    // Plays the main timeline of a movie the front end has loaded, natively: its shapes,
    // its artwork and its text fields, placed, moved and coloured frame by frame as the
    // timeline says, and drawn through the painter. Apt neither loads nor runs the movie,
    // and its scripts do not run; what they did is the scene's to do, as loop does for a
    // script that goes back to a frame. The stage fills the widget's rectangle. The
    // timelines advance at the movie's rate, and each draw shows the clips between their
    // last two frames, as the runtime moves Apt's own clips (MovieInterpolation). The data
    // is the movie's in title memory, which the front end keeps loaded (apt::MovieData).
    // See docs/native-menus.md. On the title's thread.
    class FOUNDRY_API MovieClip : public Component
    {
    public:
        // movie as Apt names it, as "loading_screen".
        explicit MovieClip(std::string movie);
        ~MovieClip() override;

        // Whether the movie is loaded; nothing is drawn while it is not.
        bool loaded() const noexcept
        {
            return m_Data.has_value();
        }

        // The frame of the main timeline that label names, or none.
        std::optional<std::uint32_t> frameOf(std::string_view label) const;

        // Once the main timeline reaches frame at, it goes on from frame to, as the
        // movie's script there does with gotoAndPlay.
        void loop(std::uint32_t at, std::uint32_t to) noexcept
        {
            m_Loop = { at, to };
        }

        // The main timeline's frame.
        std::uint32_t frame() const noexcept;

        // What a text field shows, given the variable it shows or else its text; the
        // game's string NAME for "$NAME", or the text itself, where unset.
        std::function<std::string(std::string_view)> Text;
        // The text fields' size by the field's. Each is drawn in the game's font its movie's
        // font stands for, as Apt's text is (black::Game::fontNamed).
        float TextScale = 1.f;
        bool Playing = true;

    protected:
        void attached() override;
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;
        void draw(scene::Painter& painter) override;

    private:
        struct Clip;

        struct Loop
        {
            std::uint32_t At;
            std::uint32_t To;
        };

        // Finds the movie where it was not loaded yet, and starts its timeline.
        bool resolve();
        // A frame of the movie's, in seconds.
        float frameLength() const noexcept;
        std::unique_ptr<Clip> make(std::uint32_t character) const;
        void run(Clip& clip, std::uint32_t frame) const;
        void place(Clip& parent, const apt::PlaceObject& command) const;
        void advance(Clip& clip, bool main) const;
        void go(Clip& clip, std::uint32_t frame) const;
        std::string shown(const apt::TextCharacter& field) const;
        void draw(scene::Painter& painter, const Clip& clip, const scene::Affine& parent, const std::array<float, 8>& colour, float between) const;

        std::string m_Name;
        std::optional<apt::MovieData> m_Data;
        std::unique_ptr<Clip> m_Main;
        std::optional<Loop> m_Loop;
        // Seconds since the last frame.
        float m_Elapsed = 0.f;
    };
}
