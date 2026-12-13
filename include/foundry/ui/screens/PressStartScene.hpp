#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MovieStage.hpp>

#include <foundry/ui/PageScene.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <memory>
#include <string_view>

namespace foundry::ui::screens
{
    // The title screen, PRESS START, in place of the front end's PressStart movie: the logo,
    // PRESS START and the legal text over the game's film, laid out centred on the movie's
    // stage, which UI SCALE sizes, at the movie's heights. PRESS START shows once the
    // opening has played, pulsing, over the selector, which opens then and runs to the
    // rulers' rails; the rulers at the sides part over the opening to reveal the rest and
    // close as it ends. It asks for the front end's second film, looped, and the attract
    // mode; plays its opening, its hold at the title screen's boost; then listens for any
    // controller's start, and on the press has the boot's profile check run. See
    // docs/front-end-pages.md.
    class FOUNDRY_API PressStartScene final : public PageScene
    {
    public:
        // The front end's name for the movie, in its container.
        static constexpr std::string_view Movie = "PressStart";

        // For the movie, as the front end loads it; null where its texture is not loaded: the
        // movie then shows as before.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        // texture is the Direct3D header of the movie's texture page, of the logo's halves.
        explicit PressStartScene(bjit::guest::Address texture);

        void Prepare(black::FrontEnd& frontEnd) override;
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;
        bool Release() override;
        bool IsPlayedOut() const override;

    protected:
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        // The game's font for the texts, set as soon as the game has it.
        bool SetFont();
        // The selector at the frame the movie's clock has it at.
        void ShowSelector();
        // The rulers where Main's frame puts them, and what they reveal between them.
        void ShowRulers();

        scene::NodeID pressStart;
        scene::NodeID selector;
        // The right ruler's and the left's, and what they reveal.
        std::array<scene::NodeID, 2> rulers;
        // What they reveal under them, and over the selector.
        std::array<scene::NodeID, 2> revealed;
        // Where their rails' edges that face the page stand across from their points.
        std::array<float, 2> railEdges = {};
        std::array<scene::NodeID, 3> texts;
        std::array<GameStringText, 2> strings;
        bool hasFont = false;
        // Milliseconds of the movie played since it opened, or since it was let go.
        float played = 0.f;
        bool openSounded = false;
        bool listening = false;
        bool started = false;
        bool released = false;
    };
}
