#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/ModsScene.hpp>
#include <foundry/ui/screens/OptionPageScene.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using options::OptionMenus;
        using scene::ButtonPromptBlueprint;
        namespace pages = options::pages;

        /// Original destinations which BLACK can also enter from other movies.
        ///
        /// @note OptionsMenuXbox's PagePrepare sets these four targets. ControllerCustomXbox and the memory
        ///       card flows return to the corresponding setup movies.
        constexpr std::array<std::pair<std::string_view, std::string_view>, 4> Setup = { { { pages::Input.ID, "ControllerSetup" }, { pages::Sound.ID, "SoundSetupXbox" }, { pages::Display.ID, "PictureSetupXbox" }, { pages::Profile.ID, "ProfileOptions" } } };
    }

    void OptionsMenuScene::Install(FrontEndPageRegistry& registry)
    {
        auto returning = std::make_shared<std::string>();
        registry.Replace(std::string(Movie), [returning](GPointer<const char>)
        {
            return Make(OptionMenus::Title, std::exchange(*returning, {}));
        });
        registry.Replace(std::string(PauseMovie), [](GPointer<const char>)
        {
            return Make(OptionMenus::Pause);
        });
        for (const auto& [id, movie] : Setup)
        {
            registry.Replace(std::string(movie), [returning, key = id](GPointer<const char>)
            {
                *returning = key;
                return OptionPageScene::Make(OptionMenus::Title, key, true);
            });
        }
    }

    MenuPageDesign OptionsMenuScene::Design(OptionMenus menu, MenuLabel title)
    {
        return {
            .Logo = menu == OptionMenus::Title,
            .Title = std::move(title),
            .TitleField = { 297.5f, 62.8f },
            .Body = std::nullopt,
            .Rows = {},
            .TextAnim = MenuTextAnim::Options,
            .MarkersTraceTitle = true,
            .LeftRuler = scene::RulerType::RollingBar,
            .Rulers = menu == OptionMenus::Title ? MenuRulers::Options : MenuRulers::InGame,
            .Prompts = {
                { ButtonPromptBlueprint::Select({}), MenuLabel::GameString("$FE_SELECT") },
                { ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") },
                { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") },
            }
        };
    }

    std::unique_ptr<PageScene> OptionsMenuScene::Make(OptionMenus menu, std::string_view selected)
    {
        auto& catalog = GetRuntime().GetOptions();
        catalog.Refresh();
        std::vector<MenuButton> entries;
        std::size_t focus = 0;
        for (const auto* page : catalog.GetEntries())
        {
            if (!page->IsVisible(menu))
            {
                continue;
            }
            const auto id = catalog.GetID(*page);
            MenuAction action;
            if (menu == OptionMenus::Title)
            {
                for (const auto& [key, movie] : Setup)
                {
                    if (id == key)
                    {
                        action = OpenPage{ std::string(movie) };
                        break;
                    }
                }
            }
            if (id == selected)
            {
                focus = entries.size();
            }
            entries.push_back({ std::string(id), MenuLabel::Caption(page->Title), std::move(action) });
        }
        OptionsMenuBuilding event(menu, entries, focus);
        GetRuntime().GetEvents().Publish(event);
        auto design = Design(menu, MenuLabel::GameString("$FE_OPTIONS"));
        design.Focus = event.Focus;
        for (const auto& button : entries)
        {
            design.Rows.push_back(button.Label);
        }
        Logger::Info("ui: options: {} entries", entries.size());
        return std::unique_ptr<PageScene>(new OptionsMenuScene(design, menu, std::move(entries)));
    }

    OptionsMenuScene::OptionsMenuScene(const MenuPageDesign& design, OptionMenus source, std::vector<MenuButton> entries) :
        MenuPageScene(design),
        menu(source),
        buttons(std::move(entries))
    {
        for (std::size_t index = 0; index < buttons.size(); ++index)
        {
            const auto& button = buttons[index];
            if (button.ID == pages::ModSettings.ID && std::holds_alternative<std::monostate>(button.Action))
            {
                const auto* definition = GetRuntime().GetOptions().Find(button.ID);
                SetAvailable(index, definition && definition->HasRows(menu));
            }
        }
    }

    void OptionsMenuScene::Prepare(FrontEnd& frontEnd)
    {
        if (menu == OptionMenus::Title)
        {
            if (black::FrontEndState* const state = black::FrontEndState::Get())
            {
                state->Film = 2;
                state->LoopFilm = 1;
            }
        }
        MenuPageScene::Prepare(frontEnd);
    }

    bool OptionsMenuScene::Confirm(FrontEnd& frontEnd, std::size_t row)
    {
        if (row >= buttons.size())
        {
            return false;
        }
        const auto& button = buttons[row];
        if (const auto* opening = std::get_if<OpenPage>(&button.Action))
        {
            return frontEnd.Open(opening->Page);
        }
        if (const auto* callback = std::get_if<MenuCallback>(&button.Action))
        {
            return *callback && (*callback)(frontEnd);
        }
        if (button.ID == pages::Mods.ID)
        {
            return Follow(ModsScene::Make(menu));
        }
        return Follow(OptionPageScene::Make(menu, button.ID, false));
    }

    bool OptionsMenuScene::GoBack(FrontEnd& frontEnd)
    {
        if (menu == OptionMenus::Pause)
        {
            return frontEnd.Open("PauseMenu");
        }
        const GPointer<const char> zero = NativeParameters(frontEnd);
        if (!zero || !black::FrontEnd::StartAutosaveSettings)
        {
            return false;
        }
        black::FrontEnd::StartAutosaveSettings(zero);
        return true;
    }
}
