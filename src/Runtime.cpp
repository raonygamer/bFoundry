#include <foundry/Runtime.hpp>

#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/menus/ConfirmWarningScene.hpp>
#include <foundry/ui/menus/DifficultyScene.hpp>
#include <foundry/ui/menus/FilmPageScene.hpp>
#include <foundry/ui/menus/LoadingScene.hpp>
#include <foundry/ui/menus/MemcardMessageScene.hpp>
#include <foundry/ui/menus/MemcardSlotsScene.hpp>
#include <foundry/ui/menus/MissionFailedScene.hpp>
#include <foundry/ui/menus/MissionModeSelectScene.hpp>
#include <foundry/ui/menus/ObjectivesScene.hpp>
#include <foundry/ui/menus/OperatorProfileScene.hpp>
#include <foundry/ui/menus/PauseMenuScene.hpp>
#include <foundry/ui/menus/PressStartScene.hpp>
#include <foundry/ui/menus/ProfileOptionsScene.hpp>
#include <foundry/ui/menus/TitleMenuScene.hpp>
#include <foundry/ui/menus/VirtualKeyboardScene.hpp>
#include <foundry/ui/mods/ModsScene.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <bjit/Recompiler.hpp>

#include <memory>
#include <string>
#include <utility>

namespace foundry
{
    namespace
    {
        Runtime* s_Current = nullptr;
    }

    Runtime& runtime() noexcept
    {
        return *s_Current;
    }

    Runtime::Runtime(runner::Context& runner, const std::filesystem::path& mods, const std::filesystem::path& own, mods::Manifest manifest) :
        m_Symbols(*runner.Recompiler),
        m_Fixes(*runner.Recompiler, runner.Options.ConsoleTiming),
        m_FrontEnd(*runner.Recompiler),
        m_FrameEnd(*runner.Recompiler),
        m_Texts(*runner.Recompiler, runner.Disc, own),
        m_Features(*runner.Recompiler, runner.Presentation, runner.Sound, runner.Input, m_FrontEnd, m_FrameEnd, m_Fixes.films(), m_Texts, mods / "data" / manifest.ID / "settings.json", own / "assets", m_Options),
        m_Scenes(m_FrameEnd, &m_Features.interface().canvas(), runner.Input, m_Features.controls()),
        m_PageScripts(m_FrontEnd, m_FrameEnd),
        m_PageScenes(*runner.Recompiler, m_FrontEnd, m_FrameEnd, m_Scenes),
        m_Mods(runner, mods, std::move(manifest), m_Symbols),
        m_Gameplay(*runner.Recompiler, m_Mods),
        m_Imports(m_Mods, runner.Window)
    {
        // The runtime's own service, which outlives the mods; the table holds no reference.
        s_Current = this;
        m_Features.interface().setMenusHidden([this]
        if (runner.Options.TranslationRules)
        {
            m_Translation.emplace(*runner.Recompiler);
        }
        {
            return m_Scenes.hidesMenus();
        });
        if (input::Controls* const controls = m_Features.controls())
        {
            controls->menuPointer().setSuspended([this]
            {
                return m_Scenes.capturesInput();
            });
        }
        const std::shared_ptr<ui::options::OptionPage> modsPage = m_Options.page(ui::options::pages::Mods.ID, std::string(ui::options::pages::Mods.Title), ui::options::pages::Mods.Order);
        modsPage->Persistent = true;
        modsPage->Scene = [this, presentation = runner.Presentation](std::function<void()> changed) -> std::unique_ptr<ui::scene::Scene>
        {
            return std::make_unique<ui::mods::ModsScene>(m_Texts.captions(), m_Mods, m_Imports, presentation, m_Features.optionPrompts(), std::move(changed));
        };
        m_Mods.services().publish(this, I18NService, std::shared_ptr<const void>(std::shared_ptr<void>(), static_cast<const I18N*>(&m_Texts)));
        m_PageScenes.replace(std::string(ui::menus::LoadingScene::Movie), []() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::LoadingScene>();
            return scene->ready() ? std::move(scene) : nullptr;
        });
        for (const ui::menus::FilmPageScene::Page& page : ui::menus::FilmPageScene::Pages)
        {
            m_PageScenes.replace(std::string(page.Movie), [this, &page]() -> std::unique_ptr<ui::scene::Scene>
            {
                auto scene = std::make_unique<ui::menus::FilmPageScene>(m_PageScripts, page);
                return scene->ready() ? std::move(scene) : nullptr;
            });
        }
        m_PageScenes.replace(std::string(ui::menus::PressStartScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::PressStartScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        using ui::menus::TitleMenuScene;
        for (const auto& [movie, kind] : { std::pair{ TitleMenuScene::ContinueMovie, TitleMenuScene::Kind::Continue }, std::pair{ TitleMenuScene::StartMovie, TitleMenuScene::Kind::Start } })
        {
            m_PageScenes.replace(std::string(movie), [this, kind, presentation = runner.Presentation]() -> std::unique_ptr<ui::scene::Scene>
            {
                auto scene = std::make_unique<TitleMenuScene>(m_PageScripts, kind, m_Confirmation, presentation);
                return scene->ready() ? std::move(scene) : nullptr;
            });
        }
        m_PageScenes.replace(std::string(ui::menus::MissionModeSelectScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::MissionModeSelectScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::OperatorProfileScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::OperatorProfileScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::ProfileOptionsScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::ProfileOptionsScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::MemcardMessageScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::MemcardMessageScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::MemcardSlotsScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::MemcardSlotsScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::VirtualKeyboardScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::VirtualKeyboardScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::DifficultyScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::DifficultyScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::ObjectivesScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::ObjectivesScene>(m_PageScripts);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::PauseMenuScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::PauseMenuScene>(m_PageScripts, m_Confirmation);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        m_PageScenes.replace(std::string(ui::menus::MissionFailedScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::MissionFailedScene>(m_PageScripts, m_Confirmation);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        // Only as a page asked it, which says what its answers do.
        m_PageScenes.replace(std::string(ui::menus::ConfirmWarningScene::Movie), [this]() -> std::unique_ptr<ui::scene::Scene>
        {
            if (m_Confirmation.NoPage.empty())
            {
                return nullptr;
            }
            auto scene = std::make_unique<ui::menus::ConfirmWarningScene>(m_PageScripts, m_Confirmation);
            return scene->ready() ? std::move(scene) : nullptr;
        });
        using ui::menus::OptionsScene;
        for (const auto& [movie, menu] : { std::pair{ OptionsScene::TitleMovie, OptionsScene::Menu::Title }, std::pair{ OptionsScene::PauseMovie, OptionsScene::Menu::Pause } })
        {
            m_PageScenes.replace(std::string(movie), [this, menu]() -> std::unique_ptr<ui::scene::Scene>
            {
                auto scene = std::make_unique<OptionsScene>(m_PageScripts, menu, m_Options, m_OptionsNavigation, m_Texts.captions());
                return scene->ready() ? std::move(scene) : nullptr;
            });
        }
        m_Mods.start();
    }
}
