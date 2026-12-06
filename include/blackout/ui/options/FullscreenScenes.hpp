#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/animation/MenuFrame.hpp>
#include <blackout/ui/animation/RowReveal.hpp>

#include <blackout/GPointer.hpp>

#include <chrono>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace blackout::ui
{
    class MenuScript;
}

namespace blackout::ui::animation
{
    class MenuAnimation;
}

namespace blackout::ui::options
{
    struct OptionLayout;

    // The clips of the options page a full-screen scene is built in, as OptionLayout names
    // them.
    struct SceneMovie
    {
        std::string_view Page;
        // The clip in Main the page's rows hang from; empty where they hang from Main.
        std::string_view Holder;
        std::string_view SourceClip;
        std::string_view FirstButton;
        std::string_view Anchor;
        // The depth in Main of the panel whose backdrop the scene shows; 0 for none.
        std::int32_t BackdropDepth;
    };

    // The rows a scene's layout reveals as the page opens, in Holder, top to bottom; none
    // where Holder is null.
    struct SceneRows
    {
        GPointer<apt::CIH> Holder;
        std::span<const GPointer<apt::CIH>> Rows;
        animation::RowRevealStyle Style;
    };

    // What a scene's commands are pressed with and shown as: the player's keys and
    // controller buttons, and their glyphs. On the title's thread.
    class SceneControls
    {
    public:
        // Whether key, a key as DesktopKeys names it, or button, the controller's by the
        // console's controller's order, is held.
        virtual bool held(std::string_view key, std::int32_t button) const = 0;
        // Shows button's glyph, or label's while the keyboard is used, a key's as the
        // prompts name it, as "K:T", beside text, on the next frame drawn.
        virtual void showGlyph(GPointer<apt::CIH> text, std::int32_t button, std::string label) = 0;
        // Shows no glyph beside text.
        virtual void hideGlyph(GPointer<apt::CIH> text) = 0;

    protected:
        ~SceneControls() = default;
    };

    // A page that fills the screen in place of an options page's rows, built in the page's
    // movie as it loads again for it, and left with Back, as the MODS page is. Its clips are
    // the movie's, its own until the page goes. On the title's thread, from the front end's
    // update and the menus' layout.
    class FullscreenScene
    {
    public:
        // Makes the scene's clips in the page's movie: false where it cannot be.
        virtual bool build(const SceneMovie& movie, MenuScript& script) = 0;
        // The frame's press, input, as the page takes it: true where the scene took it
        // itself, which the page's movie then does not see; Back, not taken, leaves.
        virtual bool input(MenuScript& script, fixes::layout::MenuInput input) = 0;
        // Places the scene's clips once Apt has advanced the movie, and gives the rows that
        // reveal.
        virtual void layout(const animation::MenuFrame& frame, SceneRows& rows) = 0;

    protected:
        ~FullscreenScene() = default;
    };

    // The full-screen scene shown, if any: opened from an entry of an options page, whose
    // press loads the page again, it is built in the page's new movie and fades in over it;
    // Back fades it out, and loads the page again without it. On the title's thread.
    class BLACKOUT_API FullscreenScenes
    {
    public:
        // How a frame's press goes, while a scene is open.
        enum class Result : std::uint8_t
        {
            // To the options menu: no scene is open.
            Pass,
            // To the page's movie only.
            Own,
            // To neither: the scene took it.
            Consume
        };

        // Whether the menus animate and how fast, by MenuTiming's speeds, read as a scene
        // opens; before the title runs.
        void setTiming(bool (*animations)() noexcept, std::int32_t (*speed)() noexcept) noexcept
        {
            m_Animations = animations;
            m_Speed = speed;
        }

        // Opens scene over layout's page, the page shown, as the entry's press loads it
        // again: false where a scene is open.
        bool open(FullscreenScene& scene, const OptionLayout& layout);

        // Builds the scene in the page's movie once it has loaded again, and gives it the
        // frame's press, input; from the front end's update, before the page's movie
        // takes the press.
        Result tick(fixes::layout::FrontEnd& frontEnd, MenuScript& script, fixes::layout::MenuInput input);

        // Fades the scene and lays it out, its rows revealed through animation: false where
        // the page's own layout goes on, as before the scene is built.
        bool layout(const animation::MenuFrame& frame, animation::MenuAnimation& animation, bool animated);

        bool active() const noexcept
        {
            return m_Scene != nullptr;
        }

        // How opaque the scene is, fading in and out: 1 where none is open.
        float opacity() const;

        void release() noexcept;

    private:
        using Clock = std::chrono::steady_clock;

        bool (*m_Animations)() noexcept = nullptr;
        std::int32_t (*m_Speed)() noexcept = nullptr;
        FullscreenScene* m_Scene = nullptr;
        const OptionLayout* m_Layout = nullptr;
        // Main as the entry was pressed, and as the scene was built in it.
        GPointer<apt::CIH> m_Origin;
        GPointer<apt::CIH> m_Main;
        Clock::time_point m_Start;
        bool m_Leaving = false;
        // Whether the page has been asked to load again without the scene.
        bool m_Sent = false;
        bool m_Animated = false;
        bool m_TransitionObserved = false;
        std::int32_t m_Rate = 1;
        float m_ExitOpacity = 1.f;
    };
}
