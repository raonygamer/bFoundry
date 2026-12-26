#include <foundry/ui/screens/UpdatePrompt.hpp>
#include <foundry/ui/screens/UpdateScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/host/Context.hpp>
#include <foundry/host/Presentation.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/MenuEvents.hpp>
#include <foundry/ui/screens/OptionPageScene.hpp>
#include <foundry/ui/screens/TitleMenuScene.hpp>

#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using updates::Phase;
        constexpr std::string_view Feature = "runner_updates"; ///< Settings group for runner notifications.
    }

    UpdatePrompt::UpdatePrompt(Runtime& runtime, host::Context& session) :
        owner(runtime),
        host(session),
        settings(runtime.GetFeatures().GetSettings()),
        service(updates::Installation::From(session.Runner.Startup))
    {
        using namespace options;
        started = runtime.GetEvents().Subscribe<StartPromptChanged>([this](const StartPromptChanged& event)
        {
            if (checked || event.Current != StartPromptChanged::Stage::CheckingProfile)
                return;
            checked = true;
            if (IsEnabled())
            {
                pending = true;
                service.Check();
            }
        });
        const auto general = runtime.GetOptions().Page(pages::General.ID, std::string(pages::General.Title), pages::General.Order);
        general->Add(OptionRow::Toggle("foundry-update/automatic", [this]
        {
            return IsEnabled();
        }, [this](bool enabled)
        {
            Enable(enabled);
        }),
                     90);
        auto check = OptionRow::Action("foundry-update/check", [this]
        {
            CheckNow();
        });
        check.Menus = OptionMenus::Title;
        general->Add(std::move(check), 91);
        runtime.GetFrontEnd().Add("runner updates", [this](black::FrontEnd& front)
        {
            Tick(front);
        });
    }

    std::unique_ptr<PageScene> UpdatePrompt::Title(Destination make)
    {
        title = std::move(make);
        return title();
    }

    bool UpdatePrompt::IsEnabled() const
    {
        return settings.Flag(Feature, "automatic", true);
    }

    void UpdatePrompt::Enable(bool enabled)
    {
        if (!enabled)
            pending = false;
        settings.SetFlag(Feature, "automatic", enabled);
        settings.Save();
    }

    void UpdatePrompt::Skip(std::string_view version)
    {
        settings.SetText(Feature, "skip", version);
        settings.Save();
    }

    updates::UpdateService& UpdatePrompt::GetService() noexcept
    {
        return service;
    }

    void UpdatePrompt::CheckNow()
    {
        using namespace options;
        if (auto* page = owner.GetPages().Shown())
        {
            pending = false;
            settings.Save();
            service.Check();
            page->Follow(std::make_unique<UpdateScene>(*this, []
            {
                return OptionPageScene::Make(OptionMenus::Title, pages::General.ID, false);
            }));
        }
    }

    void UpdatePrompt::Tick(black::FrontEnd& front)
    {
        const auto phase = service.GetPhase();
        if (!exiting && (phase == Phase::Restart || phase == Phase::Exit))
        {
            exiting = true;
            if (phase == Phase::Restart)
                host.Presentation->RequestRestart();
            else
                host.Presentation->RequestExit();
            return;
        }
        if (!pending || phase == Phase::Checking)
            return;
        if (phase != Phase::Available)
        {
            pending = false;
            return;
        }
        if (!title || front.PageState != black::FrontEnd::RunningPage || !front.GetRequested().empty())
            return;
        auto* page = dynamic_cast<TitleMenuScene*>(owner.GetPages().Shown());
        if (!page)
            return;
        pending = false;
        const auto release = service.GetRelease();
        if (release && IsEnabled() && settings.Text(Feature, "skip", "") != release->Version)
            page->Follow(std::make_unique<UpdateScene>(*this, title));
    }
}
