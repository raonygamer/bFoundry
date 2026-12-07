#pragma once

#include "MovieStage.hpp"

#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/screens/TitleMenu.hpp>

#include <bjit/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::events
{
    class EventBus;
}

namespace foundry::ui::screens
{
    // The title menu, in place of the front end's blacktitlemenu and blacktitlemenu2 movies:
    // the logo, a row per button, the set the movie had, which mods change as it is made
    // (TitleMenuBuilding), and the SELECT and CONFIRM prompts, laid out in a column on the
    // movie's stage, which UI SCALE sizes. It asks for the front end's second film, looped,
    // and the attract mode; Up and Down move through the buttons, wrapping, Confirm does
    // what the focused one does, and the front end handles the pages they open. See
    // docs/front-end-pages.md.
    class TitleMenuScene final : public PageScene
    {
    public:
        // The front end's names for the movies, in their container.
        static constexpr std::string_view ContinueMovie = "blacktitlemenu";
        static constexpr std::string_view NewProfileMovie = "blacktitlemenu2";

        // Publishes TitleMenuBuilding with the set's buttons, then makes the menu of what
        // the handlers leave.
        static std::unique_ptr<PageScene> make(events::EventBus& events, TitleMenuSet set);

        // logo is the Direct3D header of the common movie's texture page, or 0, where the
        // logo is left out.
        TitleMenuScene(std::vector<MenuButton> buttons, std::size_t focus, bjit::Address logo);

        void prepare(fixes::layout::FrontEnd& frontEnd) override;
        void frontEndUpdate(fixes::layout::FrontEnd& frontEnd) override;
        bool release() override;
        bool playedOut() const override;

    protected:
        void update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        // A text the screen shows, as its label says: a game string asked again each frame,
        // a runtime or mod text set again as the texts change, or text as it is.
        struct Label
        {
            scene::NodeID Node;
            MenuLabel::Source From = MenuLabel::Source::Literal;
            std::string Key;
            GameStringText Game;
            // The texts' revision it was set at.
            std::optional<std::uint64_t> Revision;
        };

        void addLabel(scene::NodeID node, const MenuLabel& label);
        void refreshLabels();
        // The game's font for the texts, set as soon as the game has it.
        bool setFont();
        // The rulers where Main's frame puts them.
        void showRulers();
        // Moves the focus by step, wrapping.
        void move(std::ptrdiff_t step);
        // Does what the focused button does: whether it acted.
        bool confirm(fixes::layout::FrontEnd& frontEnd);

        std::vector<MenuButton> m_Buttons;
        std::size_t m_Focus = 0;
        // A ruler's holder, standing at its side of the window at rest, and how far across it
        // stands from the ruler's point there.
        struct Ruler
        {
            scene::NodeID Holder;
            float Across = 0.f;
        };

        std::vector<Label> m_Labels;
        // The Rolling number& bar's, then the ruler_ line 2's.
        std::array<Ruler, 2> m_Rulers;
        bool m_HasFont = false;
        // Milliseconds of the movie played since it opened, or since it was let go.
        float m_Played = 0.f;
        bool m_OpenSounded = false;
        bool m_Released = false;
    };
}
