#include <foundry/Runtime.hpp>

#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/menus/ConfirmWarningScene.hpp>
#include <foundry/ui/menus/LoadingScene.hpp>
#include <foundry/ui/menus/MissionFailedScene.hpp>
#include <foundry/ui/menus/PauseMenuScene.hpp>
#include <foundry/ui/menus/PressStartScene.hpp>
#include <foundry/ui/menus/TitleMenuScene.hpp>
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
        m_OptionsMenu(m_FrontEnd, m_Texts, m_Options, m_Features.interface().selector()),
        m_Mods(runner, mods, std::move(manifest), m_Symbols),
        m_Gameplay(*runner.Recompiler, m_Mods),
        m_Imports(m_Mods, runner.Window),
        m_Browser(m_Texts, m_Mods, m_Imports, runner.Presentation)
    {
        // The runtime's own service, which outlives the mods; the table holds no reference.
        s_Current = this;
        m_OptionsMenu.setFooterControls(m_Features.optionPrompts());
        ui::options::FullscreenScenes& scenes = m_OptionsMenu.scenes();
        scenes.setTiming(&interface::MenuTiming::animations, &interface::MenuTiming::speed);
        m_Features.interface().setOptions(&m_OptionsMenu);
        m_Features.interface().setMenusHidden([this]
        {
            return m_Scenes.hidesMenus();
        });
        if (input::Controls* const controls = m_Features.controls())
        {
            controls->menuPointer().setSuspended([this, &scenes]
            {
                return scenes.active() || m_Scenes.capturesInput();
            });
            controls->menuPointer().setDrawnOffset([this](GPointer<const apt::CIH> clip)
            {
                return m_OptionsMenu.preview().offset(clip);
            });
        }
        m_Browser.setControls(m_Features.optionPrompts());
        const std::shared_ptr<ui::options::OptionPage> modsPage = m_Options.page(ui::options::pages::Mods.ID, std::string(ui::options::pages::Mods.Title), ui::options::pages::Mods.Order);
        modsPage->Persistent = true;
        modsPage->Scene = &m_Browser;
        m_Mods.services().publish(this, I18NService, std::shared_ptr<const void>(std::shared_ptr<void>(), static_cast<const I18N*>(&m_Texts)));
        m_PageScenes.replace(std::string(ui::menus::LoadingScene::Movie), []() -> std::unique_ptr<ui::scene::Scene>
        {
            auto scene = std::make_unique<ui::menus::LoadingScene>();
            return scene->ready() ? std::move(scene) : nullptr;
        });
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
        m_Mods.start();
    }
}
