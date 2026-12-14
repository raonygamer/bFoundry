#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MenuPageScene.hpp>

#include <foundry/ui/screens/TitleMenu.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace foundry::ui::screens
{
    /// Prompt and responses for a one-shot front end decision.
    ///
    /// @note The affirmative callback runs on the title's thread.
    struct FOUNDRY_API Confirmation
    {
        MenuLabel Title;    ///< Heading above the question.
        MenuLabel Body;     ///< Question shown before the two choices.
        std::string Return; ///< Page opened by NO or Back.
        MenuCallback Yes;   ///< Action returning whether it acted on YES.
    };

    /// Stores the runtime's next ConfirmWarning request. Without one the game's movie handles its own
    /// confirmations, including those on MissionFailed.
    class FOUNDRY_API Confirmations
    {
    public:
        /// Replaces any pending request for the next ConfirmWarning load.
        ///
        /// @param confirmation Question and responses to retain.
        void Ask(Confirmation confirmation)
        {
            asked = std::move(confirmation);
        }

        /// Consumes the pending question.
        ///
        /// @return Request if present, otherwise no value so the game's movie can load.
        std::optional<Confirmation> Take() noexcept
        {
            return std::exchange(asked, std::nullopt);
        }

    private:
        std::optional<Confirmation> asked; ///< Pending request, cleared after one use.
    };

    /// Replaces confirmwarning for runtime requests, showing the heading and question above YES and NO, with NO
    /// focused.
    ///
    /// YES runs the supplied callback. NO and Back return to the requesting page. See docs/front-end-pages.md.
    class FOUNDRY_API ConfirmScene final : public MenuPageScene
    {
    public:
        /// Name of the confirmation movie in InGameOn.
        static constexpr std::string_view Movie = "confirmwarning";
        /// Name used to request the confirmation through the front end.
        static constexpr std::string_view Page = "ConfirmWarning";

        /// Consumes a pending request for the next confirmation.
        ///
        /// @param confirmations Shared source of pending requests.
        /// @return New scene or null to let the original movie handle the game's own requests.
        static std::unique_ptr<PageScene> Make(Confirmations& confirmations);

        /// Builds the question with NO initially focused.
        ///
        /// @param request Request retained until the page closes.
        explicit ConfirmScene(Confirmation request);

    protected:
        /// Runs the affirmative callback on YES or returns to the asking page.
        ///
        /// @param frontEnd Live front end.
        /// @param row Selected row, with YES first.
        /// @return False if the callback is absent, declines or the return page cannot be opened.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;
        /// Handles Back like NO.
        ///
        /// @param frontEnd Live front end.
        /// @return Whether the front end accepted the return page.
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        Confirmation confirmation; ///< Text, return destination and affirmative callback owned by this page.
    };
}
