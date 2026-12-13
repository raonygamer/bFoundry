#include <foundry/ui/screens/ConfirmScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/FrontEnd.hpp>

#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using scene::ButtonPromptBlueprint;

        constexpr std::size_t YesRow = 0; ///< First choice, dispatching the requested action.
        constexpr std::size_t NoRow = 1;  ///< Initially focused choice, returning to the calling page.

        /// Builds the question, buttons and footer.
        ///
        /// @note BLACK's confirmwarning uses Main alone without TextAnim, Core's Ruler_Line1 on the left and
        ///       InGameOn's ruler motion.
        /// @param confirmation Request supplying the heading and body.
        /// @return Menu specification with NO focused.
        MenuPageDesign Design(const Confirmation& confirmation)
        {
            return {
                .Logo = true,
                .Title = confirmation.Title,
                .Body = confirmation.Body,
                .Rows = { MenuLabel::GameString("$FE_YES"), MenuLabel::GameString("$FE_NO") },
                .Focus = NoRow,
                .TextAnim = MenuTextAnim::None,
                .LeftRuler = scene::RulerType::PlainBar,
                .Rulers = MenuRulers::InGame,
                .Prompts = {
                    { ButtonPromptBlueprint::Select({}), MenuLabel::GameString("$FE_SELECT") },
                    { ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") },
                    { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") },
                },
            };
        }
    }

    std::unique_ptr<PageScene> ConfirmScene::Make(Confirmations& confirmations)
    {
        std::optional<Confirmation> asked = confirmations.Take();
        if (!asked)
        {
            return nullptr;
        }
        return std::make_unique<ConfirmScene>(std::move(*asked));
    }

    ConfirmScene::ConfirmScene(Confirmation request) :
        MenuPageScene(Design(request)),
        confirmation(std::move(request))
    {
    }

    bool ConfirmScene::Confirm(FrontEnd& frontEnd, std::size_t row)
    {
        if (row == YesRow)
        {
            Logger::Info("ui: confirm: yes");
            return confirmation.Yes && confirmation.Yes(frontEnd);
        }
        return GoBack(frontEnd);
    }

    bool ConfirmScene::GoBack(FrontEnd& frontEnd)
    {
        Logger::Info("ui: confirm: no -> {}", confirmation.Return);
        return frontEnd.Open(confirmation.Return);
    }
}
