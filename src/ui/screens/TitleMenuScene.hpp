#pragma once

#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/screens/TitleMenu.hpp>

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace foundry::events
{
    class EventBus;
}

namespace foundry::ui::screens
{
    // The title menu, in place of the front end's blacktitlemenu and blacktitlemenu2 movies:
    // a column of buttons, the set the movie had, which mods change as it is made
    // (TitleMenuBuilding). It asks for the front end's second film, looped, and the attract
    // mode; Up and Down move through the buttons, wrapping, Confirm does what the focused
    // one does, and the front end handles the pages they open. See docs/front-end-pages.md.
    class TitleMenuScene final : public PageScene
    {
    public:
        // The front end's names for the movies, in their container.
        static constexpr std::string_view ContinueMovie = "blacktitlemenu";
        static constexpr std::string_view NewProfileMovie = "blacktitlemenu2";

        // Publishes TitleMenuBuilding with the set's buttons, then makes the menu of what
        // the handlers leave.
        static std::unique_ptr<PageScene> make(events::EventBus& events, TitleMenuSet set);

        TitleMenuScene(std::vector<MenuButton> buttons, std::size_t focus);

        void prepare(fixes::layout::FrontEnd& frontEnd) override;
        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;
        bool release() override;
        bool playedOut() const override;

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        // Moves the focus by step, wrapping.
        void move(std::ptrdiff_t step);
        // Does what the focused button does: whether it acted.
        bool confirm(fixes::layout::FrontEnd& frontEnd);

        std::vector<MenuButton> m_Buttons;
        std::size_t m_Focus = 0;
        // Milliseconds of the movie played since it opened, or since it was let go.
        float m_Played = 0.f;
        bool m_OpenSounded = false;
        bool m_Released = false;
    };
}
