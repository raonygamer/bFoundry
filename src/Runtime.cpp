#include <foundry/Runtime.hpp>
#include <foundry/display/FrameSetup.hpp>
#include <foundry/display/MaterialImages.hpp>
#include <foundry/display/SceneRenderer.hpp>
#include <foundry/game/Services.hpp>
#include <foundry/graphics/Composition.hpp>
#include <foundry/graphics/SceneServices.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/ui/debug/InstructionPanel.hpp>
#include <foundry/ui/screens/UpdatePrompt.hpp>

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
#include <foundry/Runner.hpp>

#include <bjit/guest/Machine.hpp>
#include <bjit/hook/Manager.hpp>

#include <foundry/host/Presentation.hpp>
#include <foundry/host/render/Renderer.hpp>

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

    Runtime::Publication::Publication(Runtime& runtime) noexcept
    {
        Current = &runtime;
    }

    Runtime::Publication::~Publication()
    {
        Current = nullptr;
    }

    Runtime& GetRuntime() noexcept
    {
        return *Current;
    }

    Runtime::Runtime(host::Context& session, const std::filesystem::path& modsFolder, const runner::package::Path& own, mods::Manifest manifest) :
        Runtime(session, modsFolder, own, std::move(manifest), false)
    {
    }

    Runtime::Runtime(host::Context& session, const std::filesystem::path& modsFolder, const runner::package::Path& own, mods::Manifest manifest, bool cheats) :
        symbols(*session.Runner.Machine),
        fixes(*session.Runner.Machine, session.Options.ConsoleTiming),
        frontEnd(*session.Runner.Machine),
        frameEnd(*session.Runner.Machine),
        texts(*session.Runner.Machine, session.Runner.Disc, own),
        options(&events),
        // Install the underlying list replacement before the free camera wraps it.
        frameSetup(display::InstallFrameSetup(session)),
        composition(session.Direct3D ? std::make_unique<graphics::Composition>(*session.Renderer, 4096) : nullptr),
        sceneRenderer(composition ? std::make_unique<display::SceneRenderer>(session, *composition, own / "assets" / "shaders") : nullptr),
        features(*session.Runner.Machine, session.Presentation, session.Sound, session.Input, frontEnd, frameEnd, fixes.GetFilms(), texts, modsFolder / "data" / manifest.ID / "settings.json", own / "assets", options, sceneRenderer ? &sceneRenderer->GetImages().GetFilters() : nullptr),
        scenes(frameEnd, &features.GetInterface().GetCanvas(), session.Presentation, session.Input, features.GetControls()),
        pages(*session.Runner.Machine, frontEnd, frameEnd, scenes, events),
        missionTools(std::make_unique<debug::MissionTools>(*session.Runner.Machine, frameEnd, session.Input, features.GetControls(), [this]
    {
        return scenes.CapturesInput();
    })),
        performance(std::make_unique<debug::Performance>(*session.Runner.Machine)),
        debug(cheats && session.Window ? std::make_unique<ui::debug::DebugOverlay>(frameEnd, scenes, pages, *missionTools, session.Input, features.GetDeveloperFont()) : nullptr),
        logs(std::make_unique<ui::debug::LogOverlays>(frameEnd, scenes, session.Runner.Logs, session.Input, features.GetDeveloperFont())),
        publication(*this),
        mods(session, modsFolder, std::move(manifest), symbols, [this](mods::ModSession& activation, ModContext& context)
    {
        game::InstallServices(activation, context);
        if (composition)
            graphics::InstallSceneServices(activation, *composition, *context.Host.Direct3D);
    }),
        gameplay(*session.Runner.Machine, mods),
        imports(mods, session.Window)
    {
        if (sceneRenderer)
        {
            features.GetInterface().GetCanvas().SetNativeImages(sceneRenderer->GetImages());
            sceneRenderer->SetViewmodelVisibility([this]
            {
                const auto& camera = missionTools->GetCamera();
                return !camera.IsFlying() && !camera.IsViewmodelHidden();
            });
        }
        imports.SetAssets(own / "assets");
        if (session.Window && session.Renderer && session.Renderer->HasDirectOutput() && session.Runner.Machine->GetDebugger())
        {
            if (auto face = text::NativeFont::Load(own / "assets" / "fonts" / "JetBrainsMono-Regular.ttf"))
            {
                inspector = std::make_unique<ui::debug::InstructionPanel>(*session.Runner.Machine, *session.Window, *session.Renderer, std::move(face));
            }
        }
        if (session.Options.TranslationRules)
        {
            translation.emplace(*session.Runner.Machine, !frameSetup);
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
        const std::function<void()> exit = [presentation = session.Presentation]
        {
            if (presentation)
            {
                presentation->RequestExit();
            }
        };
        if (session.Presentation)
            updatePrompt = std::make_unique<ui::screens::UpdatePrompt>(*this, session);
        const auto title = [this, confirmations, exit](ui::screens::TitleMenuSet set)
        {
            return [this, make = [this, confirmations, exit, set]
            {
                return ui::screens::TitleMenuScene::Make(events, set, confirmations, exit);
            }](GPointer<const char>)
            {
                return updatePrompt ? updatePrompt->Title(make) : make();
            };
        };
        pages.Replace(std::string(ui::screens::TitleMenuScene::ContinueMovie), title(ui::screens::TitleMenuSet::Continue));
        pages.Replace(std::string(ui::screens::TitleMenuScene::NewProfileMovie), title(ui::screens::TitleMenuSet::NewProfile));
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
        Logger::Info("hooks: {} placed", session.Runner.Machine->GetHookManager().GetHooks().size());
        mods.Start(own);
        ui::options::OptionCatalogBuilding building(options);
        events.Publish(building);
        options.Refresh();
        if (session.Options.DebugHTTP)
        {
            server = std::make_unique<debug::http::Server>(*this, session.Options.DebugHTTP, session.Options.DebugWrite);
        }
    }

    Runtime::~Runtime()
    {
        // Drain recorded callbacks before the mods and their observers are destroyed.
        if (auto* renderer = GetHost().Renderer)
            renderer->Finish();
    }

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
