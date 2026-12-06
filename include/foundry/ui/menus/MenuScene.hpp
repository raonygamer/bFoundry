#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::ui
{
    class PageScripts;
}

namespace foundry::ui::widgets
{
    class MovieClip;
    class Widget;
}

namespace foundry::ui::menus
{
    // A front end page of buttons, from its movie's artwork and motion (MovieClip), run as
    // the movies' own BkMenuList and BkMenuButton classes run theirs, so that a page only
    // says which buttons it has and what they do (prepare):
    // - its opening sound as it shows, and its closing as the front end lets it go: Main
    //   plays on into its closing, and the front end waits for it where it was let go in
    //   its last frames (FERelease 2), as for the movie;
    // - the press, once the front end runs the page (FERelease 0): Up, Down, Left and Right
    //   move the focus along the buttons' links, Confirm runs the focus's action, a native,
    //   a page or a function, and Back the page's, each with its sound, or the error sound
    //   where there is none;
    // - a button highlights by playing its clip to its middle frame, and back out to its
    //   end; the selector follows the focus as its highlight plays, and the prompts flash
    //   as the press is taken;
    // - its timelines at the menus' speed, or run through at once with animations off
    //   (interface::MenuTiming).
    // The clips are the movies' common ones: Main, Main.ButtonSelector, Main.SelectPrompt,
    // Main.ConfirmPrompt, Main.BackPrompt and the sounds SNDOpen to SNDError. See
    // docs/native-menus.md. On the title's thread.
    class FOUNDRY_API MenuScene : public PageScene
    {
    public:
        // A button: its clip, its links and its actions, as BkMenuButton's members.
        struct Button
        {
            // The clip, as "Main.TextAnim.options_text"; none where empty.
            std::string Clip;
            // The buttons each direction moves the focus to; none where null.
            Button* Up = nullptr;
            Button* Down = nullptr;
            Button* Left = nullptr;
            Button* Right = nullptr;
            // What Confirm does, any of them, in this order: a native of the game's
            // (actionSelectGameCode), unless one waits; a page (actionSelectPage); a
            // function of the scene's (actionSelectFunction).
            std::string SelectNative;
            std::string SelectPage;
            std::function<void()> SelectFunction;
            // What Confirm does in place of all of those, where set: whether it did
            // anything, which plays the select sound, or else the error sound.
            std::function<bool()> Press;
            // A native Back calls while it has the focus (actionBackGameCode).
            std::string BackNative;
            // A native the button calls with HighlightValue as it takes the focus
            // (selectFunction and selectValue).
            std::string HighlightNative;
            std::string HighlightValue;
            // A row the scene draws in place of a clip, under the stage (parts::MenuRowView):
            // its view highlights it, and the selector goes to its origin.
            widgets::Widget* Row = nullptr;
            // What Left and Right do on it in place of moving the focus, by -1 or 1: whether
            // it changed anything, which plays the change sound.
            std::function<bool(int)> Step;
        };

        // Whether the movie's data is loaded, which the scene draws from.
        bool ready() const noexcept;

        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;
        bool release() override;
        bool playedOut() const override;

    protected:
        static constexpr std::string_view Main = "Main";

        // movie as Apt names it, as "blacktitlemenu".
        MenuScene(PageScripts& scripts, std::string movie);

        // The page's buttons, links and actions, and what it asks of the front end, as the
        // movie's PagePrepare: once, as the page first runs.
        virtual void prepare()
        {
        }

        // As the front end lets the page go, before it plays out (PageRelease).
        virtual void released()
        {
        }

        // After the page's buttons took the press, each update the front end runs the page:
        // what the page's Update did beyond MyMenu.ProcessInput.
        virtual void inputTaken(const fixes::layout::FrontEnd&)
        {
        }

        // A button of clip's, or of none where clip is empty, as BkMenuButton made with no
        // clip; its address stays.
        Button& addButton(std::string clip);
        // A button of row's, a row the scene adds under stage() (parts::MenuRow); its
        // address stays.
        Button& addRow(widgets::Widget& row);
        // Takes the buttons away, and the focus, for others to be added.
        void clearButtons();

        // Whether prepare() has run.
        bool prepared() const noexcept
        {
            return m_Prepared;
        }

        // Gives button the focus at once, the selector on it (SetFocusButton).
        void setFocus(Button& button);

        Button* focus() const noexcept
        {
            return m_Focus;
        }

        // What Back does, any of them, in this order, after the focus's own: a native
        // (mActionBackGameCode), a function (SetFunctionBack), a page (SetPageBack). With
        // no action of its own, Confirm does the function and the page too.
        void setBackNative(std::string native);
        void setBackFunction(std::function<void()> function);
        void setPageBack(std::string page);

        // Times the menus' speed the opening plays faster by, as the title screen's.
        void setOpeningBoost(float boost) noexcept
        {
            m_OpeningBoost = boost;
        }

        // Highlights clip, as BkMenuButton and BkValuePoint do: plays it from frame 1 to its
        // middle, or back from as far out; and back out to its end.
        void highlightClip(std::string_view clip);
        void unhighlightClip(std::string_view clip);
        // Plays the page's change sound, as a value changes; once an update.
        void playChange();

        // Shows or hides the selector, with its animation.
        void showSelector(bool shown);

        // The selector's widget (parts::Selector).
        widgets::Widget& selector() const noexcept
        {
            return *m_Selector;
        }

        // Whether the front end runs as on the Xbox (FEPlatform), as the pages pick some of
        // their actions by it.
        bool onXbox() const;

        widgets::MovieClip& clip() const noexcept
        {
            return *m_Clip;
        }

        // The widget the movie's stage fills, in its units.
        widgets::Widget& stage() const noexcept
        {
            return *m_Stage;
        }

        PageScripts& scripts() const noexcept
        {
            return m_Scripts;
        }

    private:
        // ProcessInput, each update the front end runs the page.
        void processInput(const fixes::layout::FrontEnd& frontEnd);
        void changeFocus(Button* to);
        bool confirm(const fixes::layout::FrontEnd& frontEnd);
        bool back();
        // A button's clip highlights from frame 0 to its middle, and goes back out to its
        // end; from 1, as Flash counts.
        float highlightFrame(std::string_view clip) const;
        // How far the focus's highlight has played, 0 to 1; none where it is not playing.
        std::optional<float> highlighting() const;
        // Where the selector goes for button, in its parent's units.
        std::optional<scene::Point> selectorPlace(const Button& button) const;
        void highlight(const Button& button);
        void unhighlight(const Button& button);
        // The selector on the focus, or between where it was and the focus by how far the
        // focus's highlight has played.
        void lockSelector();
        void moveSelector(float between);
        // A sound of the focus's clip's, or else of the page's, once an update.
        void playSound(std::string_view sound);
        void flashPrompt(std::string_view prompt);
        // The prompts' captions as the movie sets them, and their glyphs as the player plays.
        void refreshPrompts();
        // One of the selector's animations (parts::Selector).
        void playSelector(std::string_view animation);
        // Whether the opening still plays: Main or its TextAnim.
        bool openingPlays() const;
        // The menus' speed, and with animations off, what plays run through at once.
        void time();

        PageScripts& m_Scripts;
        widgets::Widget* m_Stage = nullptr;
        widgets::MovieClip* m_Clip = nullptr;
        widgets::Widget* m_Selector = nullptr;
        bool m_SelectorShown = true;

        // The movie's prompts, each with the part (parts::Prompt) drawn in its place.
        struct ShownPrompt
        {
            // Its usual path, which names it to flashPrompt, and where it was found.
            std::string_view Path;
            std::string Found;
            widgets::Widget* Widget;
            // The console's controller's button, and the keyboard's key, it is for.
            std::int32_t Button;
            std::string_view Key;
        };

        std::vector<ShownPrompt> m_Prompts;
        std::deque<Button> m_Buttons;
        Button* m_Focus = nullptr;
        std::string m_BackNative;
        std::function<void()> m_BackFunction;
        std::string m_PageBack;
        // Where the selector was as the focus last changed.
        std::optional<scene::Point> m_SelectorFrom;
        float m_OpeningBoost = 0.f;
        bool m_Prepared = false;
        bool m_SoundPlayed = false;
        bool m_Released = false;
        bool m_PlayedOut = false;
        // Main's frame as the front end let the page go.
        std::uint32_t m_ReleasedAt = 0;
    };
}
