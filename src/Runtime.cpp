#include <foundry/Runtime.hpp>
#include <foundry/ui/debug/InstructionPanel.hpp>

#include <foundry/debug/MissionTools.hpp>
#include <foundry/debug/Performance.hpp>
#include <foundry/debug/http/Server.hpp>
#include <foundry/ui/debug/DebugOverlay.hpp>
#include <foundry/ui/debug/LogOverlays.hpp>
#include <foundry/ui/screens/BriefingScene.hpp>
#include <foundry/ui/screens/ChooseDifficultyScene.hpp>
#include <foundry/ui/screens/ConfirmScene.hpp>
#include <foundry/ui/screens/ControllerNoticeScene.hpp>
#include <foundry/ui/screens/DifficultyScene.hpp>
#include <foundry/ui/screens/FilmScene.hpp>
#include <foundry/ui/screens/LegalScene.hpp>
#include <foundry/ui/screens/LoadingScene.hpp>
#include <foundry/ui/screens/MissionCompleteScene.hpp>
#include <foundry/ui/screens/MissionFailedScene.hpp>
#include <foundry/ui/screens/MissionReportScene.hpp>
#include <foundry/ui/screens/MissionSelectScene.hpp>
#include <foundry/ui/screens/ObjectiveStatusScene.hpp>
#include <foundry/ui/screens/OperatorProfileScene.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>
#include <foundry/ui/screens/PauseMenuScene.hpp>
#include <foundry/ui/screens/PressStartScene.hpp>
#include <foundry/ui/screens/StorageScene.hpp>
#include <foundry/ui/screens/TitleMenuScene.hpp>
#include <foundry/ui/screens/VirtualKeyboardScene.hpp>

#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/OptionEvents.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <foundry/Logger.hpp>

#include <bjit/guest/Machine.hpp>
#include <bjit/hook/Manager.hpp>

#include <runner/Presentation.hpp>

#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace foundry
{
    namespace
    {
        Runtime* Current = nullptr; ///< Runtime published before mods start, valid through their Stop callbacks.
    }

    Runtime& GetRuntime() noexcept
    {
        return *Current;
    }

    Runtime::Runtime(runner::Context& runner, const std::filesystem::path& modsFolder, const std::filesystem::path& own, mods::Manifest manifest) :
        symbols(*runner.Machine),
        fixes(*runner.Machine, runner.Options.ConsoleTiming),
        frontEnd(*runner.Machine),
        frameEnd(*runner.Machine),
        texts(*runner.Machine, runner.Disc, own),
        options(&events),
        features(*runner.Machine, runner.Presentation, runner.Sound, runner.Input, frontEnd, frameEnd, fixes.GetFilms(), texts, modsFolder / "data" / manifest.ID / "settings.json", own / "assets", options),
        scenes(frameEnd, &features.GetInterface().GetCanvas(), runner.Presentation, runner.Input, features.GetControls()),
        pages(*runner.Machine, frontEnd, frameEnd, scenes, events),
        missionTools(std::make_unique<debug::MissionTools>(*runner.Machine, frameEnd, runner.Input, features.GetControls(), [this]
    {
        return scenes.CapturesInput();
    })),
        performance(std::make_unique<debug::Performance>(*runner.Machine)),
        debug(std::make_unique<ui::debug::DebugOverlay>(frameEnd, scenes, pages, *missionTools, runner.Input, features.GetDeveloperFont())),
        logs(std::make_unique<ui::debug::LogOverlays>(frameEnd, scenes, runner.Logs, runner.Input, features.GetDeveloperFont())),
        mods(runner, modsFolder, std::move(manifest), symbols),
        gameplay(*runner.Machine, mods),
        imports(mods, runner.Window)
    {
        imports.SetAssets(own / "assets");
        if (runner.Window && runner.Renderer && runner.Options.GPUThreads == 2 && runner.Machine->GetDebugger())
        {
            if (auto face = text::NativeFont::Load(own / "assets" / "fonts" / "JetBrainsMono-Regular.ttf"))
            {
                inspector = std::make_unique<ui::debug::InstructionPanel>(*runner.Machine, *runner.Window, *runner.Renderer, std::move(face));
            }
        }
        Current = this;
        if (runner.Options.TranslationRules)
        {
            translation.emplace(*runner.Machine);
        }
        features.GetInterface().SetMenusHidden([this]
        {
            return scenes.HidesMenus();
        });
        if (input::Controls* const controls = features.GetControls())
        {
            controls->GetMenuPointer().SetSuspended([this](const black::FrontEnd& page)
            {
                return scenes.CapturesInput() || (!page.WaitingForStart && pages.Shown());
            });
        }
        if (display::DisplaySettings* const display = features.GetDisplay())
        {
            display->SetUIScaleChanged([this](float scale)
            {
                scenes.SetUIScale(scale);
            });
        }
        scenes.SetGlyphs(&features.GetInterface().GetLegends());
        ui::screens::BriefingScene::Install(pages);
        pages.ReplaceOnShow(std::string(ui::screens::ControllerNoticeScene::Movie), &ui::screens::ControllerNoticeScene::Make);
        ui::screens::FilmScene::Install(pages);
        pages.Replace(std::string(ui::screens::LegalScene::Movie), &ui::screens::LegalScene::Make);
        pages.Replace(std::string(ui::screens::LoadingScene::Movie), &ui::screens::LoadingScene::Make);
        pages.Replace(std::string(ui::screens::PressStartScene::Movie), &ui::screens::PressStartScene::Make);
        // The title menus' QUIT asks the native confirmation, whose YES ends the run.
        auto confirmations = std::make_shared<ui::screens::Confirmations>();
        const std::function<void()> exit = [presentation = runner.Presentation]
        {
            if (presentation)
            {
                presentation->RequestExit();
            }
        };
        pages.Replace(std::string(ui::screens::TitleMenuScene::ContinueMovie), [this, confirmations, exit](GPointer<const char>)
        {
            return ui::screens::TitleMenuScene::Make(events, ui::screens::TitleMenuSet::Continue, confirmations, exit);
        });
        pages.Replace(std::string(ui::screens::TitleMenuScene::NewProfileMovie), [this, confirmations, exit](GPointer<const char>)
        {
            return ui::screens::TitleMenuScene::Make(events, ui::screens::TitleMenuSet::NewProfile, confirmations, exit);
        });
        pages.Replace(std::string(ui::screens::ConfirmScene::Movie), [confirmations](GPointer<const char>)
        {
            return ui::screens::ConfirmScene::Make(*confirmations);
        });
        pages.Replace(std::string(ui::screens::PauseMenuScene::Movie), [confirmations](GPointer<const char>)
        {
            return ui::screens::PauseMenuScene::Make(confirmations);
        });
        pages.Replace(std::string(ui::screens::ObjectiveStatusScene::Movie), [](GPointer<const char>)
        {
            return ui::screens::ObjectiveStatusScene::Make();
        });
        pages.Replace(std::string(ui::screens::ChooseDifficultyScene::Movie), &ui::screens::ChooseDifficultyScene::Make);
        pages.Replace(std::string(ui::screens::DifficultyScene::Movie), &ui::screens::DifficultyScene::Make);
        pages.Replace(std::string(ui::screens::MissionCompleteScene::Movie), &ui::screens::MissionCompleteScene::Make);
        pages.Replace(std::string(ui::screens::MissionFailedScene::Movie), [confirmations](GPointer<const char>)
        {
            return ui::screens::MissionFailedScene::Make(confirmations);
        });
        pages.Replace(std::string(ui::screens::MissionSelectScene::Movie), &ui::screens::MissionSelectScene::Make);
        pages.Replace(std::string(ui::screens::OperatorProfileScene::Movie), &ui::screens::OperatorProfileScene::Make);
        ui::screens::MissionReportScene::Install(pages);
        ui::screens::StorageScene::Install(pages);
        pages.Replace(std::string(ui::screens::VirtualKeyboardScene::Movie), &ui::screens::VirtualKeyboardScene::Make);
        ui::screens::OptionsMenuScene::Install(pages);
        const std::shared_ptr<ui::options::OptionPage> modsPage = options.Page(ui::options::pages::Mods.ID, std::string(ui::options::pages::Mods.Title), ui::options::pages::Mods.Order);
        modsPage->Persistent = true;
        // Mods have placed none yet: every hook so far is the runtime's.
        Logger::Info("hooks: {} placed", runner.Machine->GetHookManager().GetHooks().size());
        mods.Start(own);
        ui::options::OptionCatalogBuilding building(options);
        events.Publish(building);
        options.Refresh();
        if (runner.Options.DebugHTTP)
        {
            server = std::make_unique<debug::http::Server>(*this, runner.Options.DebugHTTP, runner.Options.DebugWrite);
        }
    }

    Runtime::~Runtime() = default;

    void Runtime::DismissInstructionPanel()
    {
        if (inspector)
        {
            inspector->Dismiss();
        }
    }

    void Runtime::OpenInstructionPanel()
    {
        if (inspector)
        {
            inspector->Open();
        }
    }
}
