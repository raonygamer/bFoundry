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
    /// Replaces PressStart with a centred stage and scalable contents over the second looping film.
    ///
    /// The rulers part to reveal the logo and legal text. After the boosted hold, PRESS START pulses above a
    /// selector extending to both rails. The game handles attract mode, controller selection and the boot profile
    /// check. See docs/front-end-pages.md.
    class FOUNDRY_API PressStartScene final : public PageScene
    {
    public:
        /// The front end's name for the movie, in its container.
        static constexpr std::string_view Movie = "PressStart";

        /// Checks for the logo texture before replacing the title screen.
        ///
        /// @param movie Movie name as loaded in title memory.
        /// @return New scene or null to keep the movie if its texture is unavailable.
        static std::unique_ptr<PageScene> Make(GPointer<const char> movie);

        /// Lays out the title screen and its moving layers.
        ///
        /// @param texture Borrowed Direct3D header address for the texture with both logo halves.
        explicit PressStartScene(bjit::guest::Address texture);

        /// Requests the looping second film, enables attract mode and starts the opening.
        ///
        /// @param frontEnd Front end that loaded the title screen.
        void Prepare(black::FrontEnd& frontEnd) override;
        /// Listens for the player's controller once the opening finishes and dispatches the profile check on
        /// Confirm.
        ///
        /// @note Main frame 124 calls ListenForPlayer (0x11A7F0). The Xbox start action calls
        ///       StartBootCheckProfile (0x113550). A pending script call defers use of the parameter buffers.
        /// @param frontEnd Live page state and resolved input.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;
        /// Starts the closing motion and sound for a late release.
        ///
        /// @return False for immediate removal if Main is more than ten frames short of its end.
        bool Release() override;
        /// Checks whether the closing can be removed.
        ///
        /// @return True only after release and completion of the closing frames.
        bool IsPlayedOut() const override;

    protected:
        /// Refreshes the text and movie poses, boosting only the hold after the rulers have parted.
        ///
        /// @param time Frame timing from the scene stack.
        /// @param input Unused stack input. The front end owns page input.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        /// Installs the menu font for the prompt, legal text and credit.
        ///
        /// @return False until a game font is available.
        bool SetFont();
        /// Opens the selector with Main frame 124 and hides it on release at frame 125.
        void ShowSelector();
        /// Interpolates rail positions and clips the revealed layers between them.
        ///
        /// @note Main's mask at depth 163 cuts the logo, prompt and legal text as its rulers part.
        void ShowRulers();

        scene::NodeID pressStart; ///< Field whose opacity reveals the pulsing prompt.
        scene::NodeID selector;   ///< Highlight between the rails behind PRESS START.
        /// The right ruler's and the left's, and what they reveal.
        std::array<scene::NodeID, 2> rulers;
        /// The logo and credits below the rails and the selector with its prompt above them.
        std::array<scene::NodeID, 2> revealed;
        /// Where their rails' edges that face the page stand across from their points.
        std::array<float, 2> railEdges = {};
        /// Prompt, legal and credit nodes sharing the menu font.
        std::array<scene::NodeID, 3> texts;
        /// Game text bindings for the prompt and legal field.
        std::array<GameStringText, 2> strings;
        bool hasFont = false; ///< Whether the game font has been assigned.
        /// Milliseconds of the movie played since it opened, or since it was let go.
        float played = 0.f;
        bool openSounded = false; ///< Whether the opening sound has fired.
        bool listening = false;   ///< Whether the page asked the game to identify a player.
        bool started = false;     ///< Whether the boot profile check has already been requested.
        bool released = false;    ///< Whether the clock now tracks the closing.
    };
}
