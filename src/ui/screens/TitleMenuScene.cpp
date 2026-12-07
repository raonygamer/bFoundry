#include <foundry/ui/screens/TitleMenuScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/events/EventBus.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>

#include <string>
#include <utility>
#include <variant>

namespace foundry::ui::screens
{
    namespace
    {
        using fixes::layout::FrontEnd;
        using scene::ButtonPromptBlueprint;

        // What PagePrepare asks of the front end: its second film, looped, and the attract
        // mode once left idle.
        constexpr std::uint32_t Film = 2;
        // Both movies' OPTIONS opens the Xbox's options page.
        constexpr std::string_view OptionsPage = "OptionsMenuXbox";
        // The game's "are you sure you want to quit?", by its ID.
        constexpr std::uint32_t QuitText = 0x50756353;

        MenuButton pageButton(std::string id, std::string label, std::string page)
        {
            return { .ID = std::move(id), .Label = MenuLabel::gameString(std::move(label)), .Action = OpenPage{ std::move(page) } };
        }

        // The buttons each movie's PagePrepare makes, top to bottom, and where they open,
        // then QUIT.
        std::vector<MenuButton> baseButtons(TitleMenuSet set, const MenuCallback& quit)
        {
            std::vector<MenuButton> buttons;
            if (set == TitleMenuSet::Continue)
            {
                buttons.push_back(pageButton("continue-mission", "$FE_CONTINUEMISSION", "MissionModeSelect"));
                buttons.push_back(pageButton("options", "$FE_OPTIONS", std::string(OptionsPage)));
                buttons.push_back(pageButton("operator-profile", "$FE_OPERATORPROFILE", "OperatorProfile"));
            }
            else
            {
                buttons.push_back(pageButton("start-mission", "$FE_STARTMISSION", "Difficulty"));
                buttons.push_back(pageButton("options", "$FE_OPTIONS", std::string(OptionsPage)));
            }
            buttons.push_back({ .ID = "quit", .Label = MenuLabel::gameString("$FE_QUIT"), .Action = quit });
            return buttons;
        }

        MenuPageDesign design(const std::vector<MenuButton>& buttons, std::size_t focus)
        {
            MenuPageDesign made;
            made.Focus = focus;
            for (const MenuButton& button : buttons)
            {
                made.Rows.push_back(button.Label);
            }
            made.Prompts = {
                { ButtonPromptBlueprint::select({}), MenuLabel::gameString("$FE_SELECT") },
                { ButtonPromptBlueprint::confirm({}), MenuLabel::gameString("$FE_CONFIRM") },
                { ButtonPromptBlueprint::back({}), MenuLabel::gameString("$FE_QUIT") },
            };
            return made;
        }
    }

    std::unique_ptr<PageScene> TitleMenuScene::make(events::EventBus& events, TitleMenuSet set, std::shared_ptr<Confirmations> confirmations, std::function<void()> exit)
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
            confirmations->ask({ .Title = MenuLabel::gameString("$FE_QUIT"), .Body = MenuLabel::gameString(QuitText), .Return = std::string(frontEnd.page()), .Yes = yes });
            return frontEnd.open(ConfirmScene::Page);
        };
        std::vector<MenuButton> buttons = baseButtons(set, quit);
        TitleMenuBuilding building(set, buttons);
        events.publish(building);
        Logger::info("ui: title menu: {} buttons", buttons.size());
        return std::make_unique<TitleMenuScene>(std::move(buttons), building.Focus, std::move(quit));
    }

    TitleMenuScene::TitleMenuScene(std::vector<MenuButton> buttons, std::size_t focus, MenuCallback quit) :
        MenuPageScene(design(buttons, focus)),
        m_Buttons(std::move(buttons)),
        m_Quit(std::move(quit))
    {
    }

    void TitleMenuScene::prepare(FrontEnd& frontEnd)
    {
        if (fixes::layout::FrontEndState* const state = fixes::layout::FrontEndState::current())
        {
            state->Film = Film;
            state->LoopFilm = 1;
        }
        frontEnd.AllowAttractMode = 1;
        MenuPageScene::prepare(frontEnd);
    }

    bool TitleMenuScene::confirm(FrontEnd& frontEnd, std::size_t row)
    {
        if (row >= m_Buttons.size())
        {
            return false;
        }
        const MenuButton& button = m_Buttons[row];
        if (const OpenPage* const page = std::get_if<OpenPage>(&button.Action))
        {
            Logger::info("ui: title menu: {} -> {}", button.ID, page->Page);
            return frontEnd.open(page->Page);
        }
        if (const MenuCallback* const callback = std::get_if<MenuCallback>(&button.Action))
        {
            Logger::info("ui: title menu: {}", button.ID);
            return *callback && (*callback)(frontEnd);
        }
        return false;
    }

    bool TitleMenuScene::goBack(FrontEnd& frontEnd)
    {
        Logger::info("ui: title menu: back -> quit");
        return m_Quit && m_Quit(frontEnd);
    }
}
