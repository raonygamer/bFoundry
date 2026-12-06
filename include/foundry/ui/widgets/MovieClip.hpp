#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/MovieData.hpp>
#include <foundry/ui/widgets/Component.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::ui::widgets
{
    // Plays a movie the front end has loaded, natively: its shapes, its artwork and its text
    // fields, with the characters it imports from other movies (the common movie's art,
    // FEAudio's sounds), placed, moved and coloured frame by frame as its timelines say,
    // and drawn through the painter. Apt neither loads nor runs the movie. Of its scripts,
    // those that only stop, play or go to a frame run as Flash runs them; what the others
    // do is the scene's to do, through onFrame and the clips' controls. Sounds play through
    // the game's (black::FrontEnd::playSound). The stage fills the widget's rectangle. The
    // timelines advance at the movie's rate, and each draw shows the clips between their
    // last two frames, as the runtime moves Apt's own clips (MovieInterpolation). The data
    // is the movies' in title memory, which the front end keeps loaded (apt::MovieData).
    // See docs/native-menus.md. On the title's thread.
    //
    // A clip is named by its path of instance names from the main timeline, as
    // "Main.ButtonSelector"; the empty path is the main timeline. Frames count from 0, where
    // Flash's scripts count from 1.
    class FOUNDRY_API MovieClip : public Component
    {
    public:
        // movie as Apt names it, as "loading_screen".
        explicit MovieClip(std::string movie);
        ~MovieClip() override;

        // Whether the movie is loaded; nothing is drawn while it is not.
        bool loaded() const noexcept
        {
            return m_Main != nullptr;
        }

        // Whether path names a clip there now.
        bool has(std::string_view path) const;
        // The clip's frame, or none where it is not there.
        std::optional<std::uint32_t> frame(std::string_view path = {}) const;
        // The clip's timeline's length, or none.
        std::optional<std::uint32_t> frameCount(std::string_view path = {}) const;
        // The frame of the clip's timeline that label names, or none.
        std::optional<std::uint32_t> frameOf(std::string_view path, std::string_view label) const;
        // The clip's controls, as its script's play, stop, gotoAndPlay and gotoAndStop: false
        // where it is not there. A goto runs the frame's script and sounds.
        bool play(std::string_view path);
        bool stop(std::string_view path);
        bool goTo(std::string_view path, std::uint32_t frame, bool plays);

        // The clip's position in its parent, as a script's _x and _y read it.
        std::optional<scene::Point> position(std::string_view path) const;
        // Sets it, as a script's _x and _y do: the timeline no longer moves or colours the
        // clip, as in Flash. False where it is not there.
        bool moveTo(std::string_view path, scene::Point at);

        // Runs handler each time the clip at path reaches frame as it plays or goes there,
        // after the frame's own script: what the frame's script did beyond its timeline.
        void onFrame(std::string path, std::uint32_t frame, std::function<void()> handler);

        // What a text field shows, given the variable it shows or else its text; the
        // game's string NAME for "$NAME", or the text itself, where unset.
        std::function<std::string(std::string_view)> Text;
        // Plays a sound character by its number; the game's, where unset.
        std::function<void(std::uint32_t)> Sound;
        // The text fields' size by the field's. Each is drawn in the game's font its movie's
        // font stands for, as Apt's text is (black::Game::fontNamed).
        float TextScale = 1.f;
        // Whether the timelines advance.
        bool Playing = true;

    protected:
        void attached() override;
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;
        void draw(scene::Painter& painter) override;

    private:
        struct Clip;

        struct FrameHandler
        {
            std::string Path;
            std::uint32_t Frame;
            std::function<void()> Handler;
        };

        // Finds the movie where it was not loaded yet, and starts its timeline.
        bool resolve();
        // The movie Apt names name, found once.
        const apt::MovieData* movie(std::string_view name);
        // A frame of the movie's, in seconds.
        float frameLength() const noexcept;
        Clip* find(std::string_view path) const;
        std::unique_ptr<Clip> make(const apt::MovieData& movie, std::uint32_t character, Clip* parent, std::string name);
        // The frame's display list, then, where live, its script, sounds and handlers.
        void run(Clip& clip, std::uint32_t frame, bool live);
        void act(Clip& clip, std::uint32_t frame);
        void place(Clip& parent, const apt::PlaceObject& command);
        void advance(Clip& clip);
        // Runs the handlers of the frames reached.
        void flush();
        void go(Clip& clip, std::uint32_t frame);
        std::string shown(const apt::MovieData& movie, const apt::TextCharacter& field) const;
        void draw(scene::Painter& painter, const Clip& clip, const scene::Affine& parent, const std::array<float, 8>& colour, float between) const;

        std::string m_Name;
        // The movie and those it imports from; a deque, which keeps their places.
        std::deque<std::pair<std::string, std::optional<apt::MovieData>>> m_Movies;
        std::unique_ptr<Clip> m_Main;
        std::vector<FrameHandler> m_Handlers;
        // The handlers due, by index, once the timelines are settled.
        std::vector<std::size_t> m_Due;
        // Gotos within gotos now.
        int m_Gotos = 0;
        // Seconds since the last frame.
        float m_Elapsed = 0.f;
    };
}
