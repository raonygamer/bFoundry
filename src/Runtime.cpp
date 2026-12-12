#include <foundry/Runtime.hpp>

#include <foundry/debug/MissionTools.hpp>
#include <foundry/ui/debug/DebugOverlay.hpp>
#include <foundry/ui/debug/LogOverlays.hpp>
#include <foundry/ui/screens/ConfirmScene.hpp>
#include <foundry/ui/screens/LoadingScene.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>
#include <foundry/ui/screens/PressStartScene.hpp>
#include <foundry/ui/screens/TitleMenuScene.hpp>

#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <bjit/guest/Machine.hpp>

#include <runner/Presentation.hpp>

#include <functional>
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
        m_Scenes(m_FrameEnd, &m_Features.interface().canvas(), runner.Presentation, runner.Input, m_Features.controls()),
        m_Pages(*runner.Recompiler, m_FrontEnd, m_FrameEnd, m_Scenes, m_Events),
        m_MissionTools(std::make_unique<debug::MissionTools>(*runner.Recompiler, m_FrameEnd, runner.Input, m_Features.controls(), [this]
    {
        return m_Scenes.capturesInput();
    })),
        m_Debug(std::make_unique<ui::debug::DebugOverlay>(m_FrameEnd, m_Scenes, m_Pages, *m_MissionTools, runner.Input, m_Features.developerFont())),
        m_Logs(std::make_unique<ui::debug::LogOverlays>(m_FrameEnd, m_Scenes, runner.Logs, runner.Input, m_Features.developerFont())),
        m_Mods(runner, mods, std::move(manifest), m_Symbols),
        m_Gameplay(*runner.Recompiler, m_Mods),
        m_Imports(m_Mods, runner.Window)
    {
        s_Current = this;
        if (runner.Options.TranslationRules)
        {
            m_Translation.emplace(*runner.Recompiler);
        }
        m_Features.interface().setMenusHidden([this]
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
        if (display::DisplaySettings* const display = m_Features.display())
        {
            display->setUIScaleChanged([this](float scale)
            {
                m_Scenes.setUIScale(scale);
            });
        }
        m_Scenes.setGlyphs(&m_Features.interface().legends());
        m_Pages.replace(std::string(ui::screens::LoadingScene::Movie), &ui::screens::LoadingScene::make);
        m_Pages.replace(std::string(ui::screens::PressStartScene::Movie), &ui::screens::PressStartScene::make);
        // The title menus' QUIT asks the native confirmation, whose YES ends the run.
        auto confirmations = std::make_shared<ui::screens::Confirmations>();
        const std::function<void()> exit = [presentation = runner.Presentation]
        {
            if (presentation)
            {
                presentation->requestExit();
            }
        };
        m_Pages.replace(std::string(ui::screens::TitleMenuScene::ContinueMovie), [this, confirmations, exit](GPointer<const char>)
        {
            return ui::screens::TitleMenuScene::make(m_Events, ui::screens::TitleMenuSet::Continue, confirmations, exit);
        });
        m_Pages.replace(std::string(ui::screens::TitleMenuScene::NewProfileMovie), [this, confirmations, exit](GPointer<const char>)
        {
            return ui::screens::TitleMenuScene::make(m_Events, ui::screens::TitleMenuSet::NewProfile, confirmations, exit);
        });
        m_Pages.replace(std::string(ui::screens::ConfirmScene::Movie), [confirmations](GPointer<const char>)
        {
            return ui::screens::ConfirmScene::make(*confirmations);
        });
        m_Pages.replace(std::string(ui::screens::OptionsMenuScene::Movie), [](GPointer<const char>)
        {
            return ui::screens::OptionsMenuScene::make();
        });
        const std::shared_ptr<ui::options::OptionPage> modsPage = m_Options.page(ui::options::pages::Mods.ID, std::string(ui::options::pages::Mods.Title), ui::options::pages::Mods.Order);
        modsPage->Persistent = true;
        m_Mods.start();
    }

    Runtime::~Runtime() = default;
}
