#include <foundry/ui/screens/UpdateScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/platform/RunnerUpdate.hpp>

#include <format>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using scene::ButtonPromptBlueprint;
        using updates::Phase;
        constexpr std::size_t ToggleRow = 3; ///< Suppress future automatic checks.

        /// @param state Actual download state.
        /// @return States sharing a single progress page to avoid fading for short verification steps.
        Phase LayoutPhase(Phase state)
        {
            if (state == Phase::Verifying || state == Phase::Installing || state == Phase::Restart || state == Phase::Exit)
                return Phase::Downloading;
            return state;
        }

        /// @param service Worker supplying version and approved asset size.
        /// @param state Phase used by the scene's input dispatch.
        /// @return Native title-menu layout with keyboard and controller prompts.
        MenuPageDesign Design(const updates::UpdateService& service, Phase state)
        {
            MenuPageDesign page;
            page.Title = MenuLabel::Text("foundry-update/title");
            page.Prompts = {
                { ButtonPromptBlueprint::Select({}), MenuLabel::GameString("$FE_SELECT") },
                { ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") },
                { ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") },
            };
            const auto release = service.GetRelease();
            page.Rows = { MenuLabel::GameString("$FE_BACK") };
            switch (state)
            {
            case Phase::Available:
                if (release)
                {
                    auto versions = std::format("bRunner  {}  >  {}", service.GetVersion(), release->Version);
                    if (release->Size)
                        versions += std::format("   {:.1f} MB", static_cast<double>(release->Size) / 1'000'000.);
                    page.Body = MenuLabel::Literal(std::move(versions));
                    page.Rows = {
                        MenuLabel::Text(release->File.empty() ? "foundry-update/website" : "foundry-update/install"),
                        MenuLabel::Text("foundry-update/later"),
                        MenuLabel::Text("foundry-update/skip"),
                        MenuLabel::Text("foundry-update/hide"),
                    };
                    page.Focus = 1;
                    page.Values = true;
                }
                break;
            case Phase::Checking:
            case Phase::Downloading:
                page.Body = MenuLabel::Text(state == Phase::Checking ? "foundry-update/checking" : "foundry-update/downloading");
                page.Rows = { MenuLabel::Text("foundry-update/cancel") };
                page.Values = state == Phase::Downloading;
                break;
            case Phase::Failed:
                page.Body = MenuLabel::Text(release ? "foundry-update/failed" : "foundry-update/offline");
                page.Rows = { MenuLabel::Text("foundry-update/retry"), MenuLabel::Text("foundry-update/website"), MenuLabel::GameString("$FE_BACK") };
                break;
            case Phase::Permission:
                page.Body = MenuLabel::Text("foundry-update/permission");
                page.Rows = { MenuLabel::Text("foundry-update/retry"), MenuLabel::GameString("$FE_BACK") };
                break;
            case Phase::Confirmation:
                page.Body = MenuLabel::Text("foundry-update/confirm");
                break;
            default:
                page.Body = MenuLabel::Text("foundry-update/current");
                break;
            }
            return page;
        }
    }

    UpdateScene::UpdateScene(UpdatePrompt& controller, UpdatePrompt::Destination destination) :
        UpdateScene(controller, std::move(destination), LayoutPhase(controller.GetService().GetPhase()))
    {
    }

    UpdateScene::UpdateScene(UpdatePrompt& controller, UpdatePrompt::Destination destination, updates::Phase state) :
        MenuPageScene(Design(controller.GetService(), state)),
        prompt(controller),
        back(std::move(destination)),
        shown(state)
    {
        if (shown == Phase::Available)
            RefreshToggle();
    }

    void UpdateScene::RefreshToggle()
    {
        SetValue(ToggleRow, GetRuntime().GetTexts().Caption(prompt.IsEnabled() ? "foundry-update/off" : "foundry-update/on", true), true, true);
    }

    void UpdateScene::FrontEndUpdate(black::FrontEnd& front)
    {
        front.AllowAttractMode = 0;
        auto& service = prompt.GetService();
        const auto current = service.GetPhase();
        if (!leaving && shown != LayoutPhase(current))
        {
            leaving = Follow(std::make_unique<UpdateScene>(prompt, back));
            return;
        }
        if (shown == Phase::Downloading)
        {
            SetAvailable(0, current == Phase::Downloading || current == Phase::Verifying);
            SetProgress(0, service.GetProgress());
        }
        MenuPageScene::FrontEndUpdate(front);
    }

    bool UpdateScene::Confirm(black::FrontEnd& front, std::size_t row)
    {
        if (leaving)
            return false;
        auto& service = prompt.GetService();
        const auto release = service.GetRelease();
        if (shown == Phase::Available && release)
        {
            if (row == 0)
            {
                if (release->File.empty())
                    return platform::OpenRunnerRelease(release->GetPage());
                service.Install();
                return true;
            }
            if (row == ToggleRow)
            {
                prompt.Enable(!prompt.IsEnabled());
                RefreshToggle();
                return true;
            }
            if (row == 2)
                prompt.Skip(release->Version);
        }
        if ((shown == Phase::Failed || shown == Phase::Permission) && row == 0)
        {
            service.Check();
            return true;
        }
        if (shown == Phase::Failed && row == 1)
            return platform::OpenRunnerRelease(release ? release->GetPage() : "https://github.com/raonygamer/bRunner/releases/latest");
        return GoBack(front);
    }

    bool UpdateScene::GoBack(black::FrontEnd&)
    {
        auto& service = prompt.GetService();
        service.Cancel();
        const auto phase = service.GetPhase();
        if (leaving || phase == Phase::Installing || phase == Phase::Restart || phase == Phase::Exit)
            return false;
        leaving = Follow(back());
        return leaving;
    }

    bool UpdateScene::HandleInput(black::FrontEnd& front, black::MenuInput input, std::optional<std::size_t>)
    {
        if (shown == Phase::Available && GetFocus() == ToggleRow && (input == black::MenuInput::Left || input == black::MenuInput::Right))
            return Confirm(front, ToggleRow);
        return false;
    }
}
