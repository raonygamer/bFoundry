#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/MovieData.hpp>
#include <foundry/ui/widgets/Component.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace foundry::ui::widgets
{
    // Plays a movie the front end has loaded, natively: its shapes, its artwork and its text
    // fields, with the characters it imports from other movies (the common movie's art,
    // FEAudio's sounds), placed, moved and coloured frame by frame as its timelines say,
    // and drawn through the painter. Apt neither loads nor runs the movie. Of its scripts,
    // those that only play, stop and go to frames, their own timeline's or the clips they
    // name, run as Flash runs them; what the others do is the scene's to do, through onFrame and the clips' controls. Sounds play through
    // the game's (black::FrontEnd::playSound). The stage fills the widget's rectangle. The
    // timelines advance at the movie's rate by Speed, and each draw shows the clips between
    // their last two frames, as the runtime moves Apt's own clips (MovieInterpolation). The data
    // is the movies' in title memory, which the front end keeps loaded (apt::MovieData).
    // See docs/native-menus.md. On the title's thread.
    //
    // A clip is named by its path of instance names from the main timeline, as
    // "Main.ButtonSelector", an unnamed one by its depth, as "Main.#51"; the empty path is
    // the main timeline. Frames count from 0, where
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
        // What the first text field under the clip at path shows, depth first; none where
        // there is none.
        std::optional<std::string> shownText(std::string_view path) const;
        // The path of the first clip under the one at parent, depth first, that another
        // movie exports by a name starting with name, as CorePS2's Control_Prompt_BACK is
        // imported: none where there is none.
        std::optional<std::string> findImported(std::string_view parent, std::string_view name) const;
        // The paths of all such clips, depth first.
        std::vector<std::string> findImports(std::string_view parent, std::string_view name) const;
        // The clip's frame, or none where it is not there.
        std::optional<std::uint32_t> frame(std::string_view path = {}) const;
        // Whether the clip is there and its timeline plays.
        bool playing(std::string_view path) const;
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

        // Shows or hides the clip, as a script's _visible does, until its parent's timeline
        // removes it. False where it is not there.
        bool setVisible(std::string_view path, bool visible);
        // Sets the clip's opacity, 0 to 1, as a script's _alpha does: the timeline no longer
        // moves or colours the clip, as in Flash. False where it is not there.
        bool setAlpha(std::string_view path, float alpha);

        // Draws widget, a child of the MovieClip's widget, in place of the clip at path, at
        // its depth, as long as the clip is there, and places it on the clip each frame: its
        // Position and Scale the clip's in the stage. The widget is no longer drawn inline
        // (Widget::Inline), and is hidden while the clip is not there.
        void standIn(std::string path, Widget& widget);
        // Places widget, a child of the MovieClip's widget, on the clip at path each frame,
        // as standIn does, the clip still drawn and the widget with its parent's tree: what
        // the scene adds to a clip, moving with it.
        void pin(std::string path, Widget& widget);
        // The clip's transform in the stage, as it is drawn now, or none where it is not
        // there.
        std::optional<scene::Affine> transform(std::string_view path) const;

        // Makes a copy of the clip at path, as duplicateMovieClip does: name at depth in the
        // same parent, at its frame 0 and its pose. False where it is not there or the depth
        // is taken.
        bool duplicate(std::string_view path, std::string name, std::uint32_t depth);
        // Has the text fields under the clip show variable, as the game's string "$NAME" or
        // text, in place of their own, as a script setting their variable does.
        bool setVariable(std::string_view path, std::string variable);
        // Has the clip at path take the pose of the one at like, moved by offset, each frame
        // from now, as a script copying its _x, _y and colour each frame does: the timeline
        // no longer poses it.
        void follow(std::string path, std::string like, scene::Point offset);

        // How the clip at path is drawn over its timeline's pose: moved by Offset, in its
        // parent's units, and its translucent sheets, the children it draws between half and
        // nearly opaque, Darken of the way to nearly opaque. Only as drawn: its pose, and
        // what stands in or is pinned on it, stay. Kept until cleared.
        struct Adjustment
        {
            scene::Point Offset;
            float Darken = 0.f;
        };

        void adjust(std::string path, Adjustment adjustment);

        void clearAdjustments() noexcept
        {
            m_Adjustments.clear();
        }

        // How far the clip at path reaches as posed now, its shapes and text fields, in the
        // stage's units: none where it shows none.
        std::optional<scene::Rect> bounds(std::string_view path) const;

        // Plays one frame of the timelines now, as their rate would, with its scripts, sounds
        // and handlers: false where the movie is not loaded.
        bool step();

        // Runs handler each time the clip at path reaches frame as it plays or goes there,
        // after the frame's own script: what the frame's script did beyond its timeline.
        void onFrame(std::string path, std::uint32_t frame, std::function<void()> handler);

        // Has the text fields show text given the variable each shows or else its text, the
        // fields already there now; by default (null) the game's string NAME for "$NAME",
        // the string the game sets as NAME for "&NAME" (PageScripts::string), read as it is
        // drawn, what follows a leading '_' as it is, or the text itself.
        void setText(std::function<std::string(std::string_view)> text);
        // What a text field shows by default, given its variable or else its text, as Text
        // describes: for a Text that changes only some.
        static std::string textFor(std::string_view source);
        // Plays a sound character by its number; the game's, where unset.
        std::function<void(std::uint32_t)> Sound;
        // The text fields' size by the field's. Each is drawn in the game's font its movie's
        // font stands for, as Apt's text is (black::Game::fontNamed).
        float TextScale = 1.f;
        // Whether the timelines advance, and at how many times the movie's rate.
        bool Playing = true;
        float Speed = 1.f;

    protected:
        void attached() override;
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;
        void draw(scene::Painter& painter) override;

    private:
        struct Clip;

        struct Follower
        {
            std::string Path;
            std::string Like;
            scene::Point Offset;
        };

        struct StandIn
        {
            std::string Path;
            WidgetRef Target;
            // Whether the clip is drawn as the widget, rather than under it.
            bool Replaces = true;
        };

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
        // Has the text fields under clip show what they are given now.
        void refreshText(Clip& clip);
        // The clip path names from clip, as a script names it.
        Clip* from(Clip& clip, std::string_view path) const;
        // The calls a frame's script makes, read once: null where the scene does them.
        const std::vector<apt::MovieData::ClipCall>* script(const apt::MovieData& movie, const apt::FrameAction& action);
        std::unique_ptr<Clip> make(const apt::MovieData& movie, std::uint32_t character, Clip* parent, std::string name);
        // The frame's display list, then, where live, its script, sounds and handlers.
        void run(Clip& clip, std::uint32_t frame, bool live);
        void act(Clip& clip, std::uint32_t frame);
        void place(Clip& parent, const apt::PlaceObject& command);
        void advance(Clip& clip);
        // Runs the handlers of the frames reached, then poses the followers.
        void flush();
        void go(Clip& clip, std::uint32_t frame);
        // What a text field shows by: the variable set on it or its clips, its own, or else
        // its text.
        static std::string_view source(const Clip& clip, const apt::MovieData& movie, const apt::TextCharacter& field);
        std::string shown(const Clip& clip, const apt::MovieData& movie, const apt::TextCharacter& field) const;
        void draw(scene::Painter& painter, const Clip& clip, const scene::Affine& parent, const std::array<float, 8>& colour, float between) const;
        // The clip's transform in the stage, between its last two frames by between.
        static scene::Affine staged(const Clip& clip, float between) noexcept;
        // Places the stand-ins on their clips.
        void placeStandIns();

        std::string m_Name;
        // The movie and those it imports from; a deque, which keeps their places.
        std::deque<std::pair<std::string, std::optional<apt::MovieData>>> m_Movies;
        std::unique_ptr<Clip> m_Main;
        std::function<std::string(std::string_view)> m_Text;
        std::vector<FrameHandler> m_Handlers;
        std::vector<Follower> m_Followers;
        std::vector<StandIn> m_StandIns;
        // While it draws: the clips the stand-ins draw in place of, and theirs.
        std::vector<std::pair<const Clip*, const Widget*>> m_Standing;
        std::vector<std::pair<std::string, Adjustment>> m_Adjustments;
        // The draw's adjusted clips.
        mutable std::vector<std::pair<const Clip*, Adjustment>> m_Adjusted;
        // The frames' scripts by their bytecode's address.
        std::unordered_map<bjit::Address, std::optional<std::vector<apt::MovieData::ClipCall>>> m_Scripts;
        // The handlers due, by index, once the timelines are settled.
        std::vector<std::size_t> m_Due;
        // Gotos within gotos now.
        int m_Gotos = 0;
        // Seconds since the last frame.
        float m_Elapsed = 0.f;
    };
}
