#include <foundry/ui/screens/ConfirmScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>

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

    MenuCallback Confirmations::MissionWarning(const std::shared_ptr<Confirmations>& confirmations, std::string_view source, std::string warning, std::string action)
    {
        return [confirmations, page = std::string(source), warning = std::move(warning), action = std::move(action)](FrontEnd& frontEnd)
        {
            if (!options::NativeOption(action).Available() || !options::NativeOption("SetupConfirmWarning").Call(warning))
            {
                return false;
            }
            auto title = options::NativeOption::Text(game::NameHash("FE_CONFIRMTITLE"));
            auto question = options::NativeOption::Text(game::NameHash("FE_CONFIRMMESSAGE"));
            if (title.empty() || question.empty() || !frontEnd.Open(ConfirmScene::Page))
            {
                return false;
            }
            confirmations->Ask({
                .Title = MenuLabel::Literal(std::move(title)),
                .Body = MenuLabel::Literal(std::move(question)),
                .Return = page,
                .Yes = [action](FrontEnd&)
            {
                return options::NativeOption::Queue(action);
            },
            });
            return true;
        };
    }

    std::unique_ptr<PageScene> ConfirmScene::Make(Confirmations& confirmations)
    {
        std::optional<Confirmation> asked = confirmations.Take();
        if (!asked)
        {
            return nullptr;
        }
        ConfirmationBuilding event;
        event.Request = std::move(*asked);
        GetRuntime().GetEvents().Publish(event);
        return std::make_unique<ConfirmScene>(std::move(event.Request));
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
            Logger::Debug("ui: confirm: yes");
            return confirmation.Yes && confirmation.Yes(frontEnd);
        }
        return GoBack(frontEnd);
    }

    bool ConfirmScene::GoBack(FrontEnd& frontEnd)
    {
        Logger::Debug("ui: confirm: no -> {}", confirmation.Return);
        return frontEnd.Open(confirmation.Return);
    }
}
