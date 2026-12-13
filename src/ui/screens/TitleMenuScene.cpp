#include <foundry/ui/screens/TitleMenuScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/events/EventBus.hpp>

#include <string>
#include <utility>
#include <variant>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using scene::ButtonPromptBlueprint;

        // What PagePrepare asks of the front end: its second film, looped, and the attract
        // mode once left idle.
        constexpr std::uint32_t Film = 2;
        // Both movies' OPTIONS opens the Xbox's options page.
        constexpr std::string_view OptionsPage = "OptionsMenuXbox";
        // The game's "are you sure you want to quit?", by its ID.
        constexpr std::uint32_t QuitText = 0x50756353;

        MenuButton PageButton(std::string id, std::string label, std::string page)
        {
            return { .ID = std::move(id), .Label = MenuLabel::GameString(std::move(label)), .Action = OpenPage{ std::move(page) } };
        }

        // The buttons each movie's PagePrepare makes, top to bottom, and where they open,
        // then QUIT.
        std::vector<MenuButton> BaseButtons(TitleMenuSet set, const MenuCallback& quit)
        {
            std::vector<MenuButton> buttons;
            if (set == TitleMenuSet::Continue)
            {
                buttons.push_back(PageButton("continue-mission", "$FE_CONTINUEMISSION", "MissionModeSelect"));
                buttons.push_back(PageButton("options", "$FE_OPTIONS", std::string(OptionsPage)));
                buttons.push_back(PageButton("operator-profile", "$FE_OPERATORPROFILE", "OperatorProfile"));
            }
            else
            {
                buttons.push_back(PageButton("start-mission", "$FE_STARTMISSION", "Difficulty"));
                buttons.push_back(PageButton("options", "$FE_OPTIONS", std::string(OptionsPage)));
            }
            buttons.push_back({ .ID = "quit", .Label = MenuLabel::GameString("$FE_QUIT"), .Action = quit });
            return buttons;
        }

        MenuPageDesign Design(const std::vector<MenuButton>& buttons, std::size_t focus)
        {
            MenuPageDesign made;
            made.Focus = focus;
            for (const MenuButton& button : buttons)
            {
                made.Rows.push_back(button.Label);
            }
            made.Prompts = {
                { ButtonPromptBlueprint::Select({}), MenuLabel::GameString("$FE_SELECT") },
                { ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") },
                { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_QUIT") },
            };
            return made;
        }
    }

    std::unique_ptr<PageScene> TitleMenuScene::Make(events::EventBus& events, TitleMenuSet set, std::shared_ptr<Confirmations> confirmations, std::function<void()> exit)
    {
        // QUIT asks first, with the game's quit texts, the title's FE_QUIT and the text
        // "are you sure you want to quit?", whose name the game does not keep; NO goes back
        // to this page.
        MenuCallback quit = [confirmations = std::move(confirmations), exit = std::move(exit)](FrontEnd& frontEnd)
        {
            const MenuCallback yes = [exit](FrontEnd&)
            {
                if (exit)
                {
                    exit();
                }
                return true;
            };
            confirmations->Ask({ .Title = MenuLabel::GameString("$FE_QUIT"), .Body = MenuLabel::GameString(QuitText), .Return = std::string(frontEnd.GetPage()), .Yes = yes });
            return frontEnd.Open(ConfirmScene::Page);
        };
        std::vector<MenuButton> buttons = BaseButtons(set, quit);
        TitleMenuBuilding building(set, buttons);
        events.Publish(building);
        Logger::Info("ui: title menu: {} buttons", buttons.size());
        return std::make_unique<TitleMenuScene>(std::move(buttons), building.Focus, std::move(quit));
    }

    TitleMenuScene::TitleMenuScene(std::vector<MenuButton> menuButtons, std::size_t initialFocus, MenuCallback quitHandler) :
        MenuPageScene(Design(menuButtons, initialFocus)),
        buttons(std::move(menuButtons)),
        quit(std::move(quitHandler))
    {
    }

    void TitleMenuScene::Prepare(FrontEnd& frontEnd)
    {
        if (black::FrontEndState* const state = black::FrontEndState::Get())
        {
            state->Film = Film;
            state->LoopFilm = 1;
        }
        frontEnd.AllowAttractMode = 1;
        MenuPageScene::Prepare(frontEnd);
    }

    bool TitleMenuScene::Confirm(FrontEnd& frontEnd, std::size_t row)
    {
        if (row >= buttons.size())
        {
            return false;
        }
        const MenuButton& button = buttons[row];
        if (const OpenPage* const opening = std::get_if<OpenPage>(&button.Action))
        {
            Logger::Info("ui: title menu: {} -> {}", button.ID, opening->Page);
            return frontEnd.Open(opening->Page);
        }
        if (const MenuCallback* const callback = std::get_if<MenuCallback>(&button.Action))
        {
            Logger::Info("ui: title menu: {}", button.ID);
            return *callback && (*callback)(frontEnd);
        }
        return false;
    }

    bool TitleMenuScene::GoBack(FrontEnd& frontEnd)
    {
        Logger::Info("ui: title menu: back -> quit");
        return quit && quit(frontEnd);
    }
}
