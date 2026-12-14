#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

namespace foundry::ui
{
    class FrontEndPageRegistry;
}

namespace foundry::ui::screens
{
    /// Presentations driven by the game's storage group.
    enum class StoragePage
    {
        Message, ///< A blocking prompt or a passive read/write notice.
        Slots,   ///< Three profile slots.
        Create,  ///< Operator name review in CreateBlackProfile.
    };

    /// Published once per visit before arranging the storage group's current fields.
    struct StorageMenuBuilding final : events::EventOf<StorageMenuBuilding>
    {
        static constexpr std::string_view Name = "foundry.storage.building"; ///< Event bus key.
        StoragePage Page = StoragePage::Message;                             ///< Source movie.
        MenuLabel Message;                                                   ///< Message, slot heading or operator name.
        std::vector<MenuButton> Buttons;                                     ///< Editable choices in display order, empty during passive notices.
        std::string Focus;                                                   ///< Preferred button ID.
        MenuAction Back;                                                     ///< Action for Back, empty on notices and questions.
    };

    /// Reports the original choice queued for MemcardSelectOption, before the game processes it.
    struct StorageSelectionQueued final : events::EventOf<StorageSelectionQueued>
    {
        static constexpr std::string_view Name = "foundry.storage.selection-queued"; ///< Event bus key.
        StoragePage Page = StoragePage::Message;                                     ///< Original presentation.
        int Choice = 0;                                                              ///< Zero-based game index, including 3 for slot cancellation and 1 for cancelling creation.
    };

    /// Storage group UI. The game retains the profile data, device operations and subsequent page selection.
    class FOUNDRY_API StorageScene final : public MenuPageScene
    {
    public:
        /// Registers the three movies that share MemcardSelectOption.
        ///
        /// @param pages Runtime front end.
        static void Install(FrontEndPageRegistry& pages);

        /// Restores the background film requested by the slot and message movies.
        ///
        /// @param frontEnd Active game front end.
        void Prepare(black::FrontEnd& frontEnd) override;

    private:
        /// Reads the active group's choices and prompt artwork.
        ///
        /// @param page Storage movie.
        /// @return Scene, or null if the group has no matching bindings.
        static std::unique_ptr<PageScene> Make(StoragePage page);

        /// Builds the text block above the scrolling choices or the profile review.
        ///
        /// @param menu Final captions and callbacks.
        /// @param design Layout derived from the prompt and edited choices.
        StorageScene(StorageMenuBuilding menu, const MenuPageDesign& design);

        /// Places the review fields and save instruction at their positions in CreateBlackProfile.
        ///
        /// @param name Name supplied by the game.
        void Review(const MenuLabel& name);

        /// Activates a visible button, preserving its original choice after reordering.
        ///
        /// @param frontEnd Game action owner.
        /// @param row Visible choice.
        /// @return Whether the action was accepted.
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;

        /// Cancels a slot selection or name review.
        ///
        /// @param frontEnd Game action owner.
        /// @return Whether the page has a Back action and it ran.
        bool GoBack(black::FrontEnd& frontEnd) override;

        /// Ignores input on noninteractive disk notices.
        ///
        /// @param frontEnd Active front end.
        /// @param input Pending input.
        /// @param shortcut Pointed footer command.
        /// @return Whether the page is waiting on the game.
        bool HandleInput(black::FrontEnd& frontEnd, black::MenuInput input, std::optional<std::size_t> shortcut) override;

        StoragePage pageKind;            ///< Active storage movie.
        std::vector<MenuButton> buttons; ///< Choices retaining their game indices.
        MenuAction back;                 ///< Group-specific cancellation.
    };
}
