#include <foundry/ui/screens/ModsScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using black::MenuInput;
        using mods::BrowserFocus;
        using mods::BrowserTarget;
        using mods::ModBrowserView;

        constexpr float FadeMilliseconds = 250.f; ///< Browser transition at normal menu speed.
    }

    std::unique_ptr<PageScene> ModsScene::Make(options::OptionMenus menu, std::size_t selection, std::string message)
    {
        auto result = std::unique_ptr<ModsScene>(new ModsScene(menu, selection));
        result->view.SetMessage(std::move(message));
        return result;
    }

    ModsScene::ModsScene(options::OptionMenus parent, std::size_t selection) :
        menu(parent),
        view(GetNodes()),
        selected(selection)
    {
        Refresh();
    }

    void ModsScene::Refresh()
    {
        auto& runtime = GetRuntime();
        auto& modManager = runtime.GetMods();
        const auto& entries = catalog.GetEntries();
        const std::string id = selected < entries.size() ? entries[selected].UUID : std::string();
        revision = modManager.GetRevision();
        language = runtime.GetTexts().GetRevision();
        catalog.Refresh(modManager);
        pending = modManager.IsRestartPending();
        // The runtime itself is always the first entry.
        const auto found = std::ranges::find(entries, id, &mods::ModListing::UUID);
        const bool removed = found == entries.end();
        selected = removed ? std::min(selected, entries.size() - 1) : static_cast<std::size_t>(found - entries.begin());
        if (removed && focus == BrowserFocus::Actions)
        {
            focus = BrowserFocus::List;
            view.Focus(focus);
        }
        view.Show(catalog, selected, pending, removed);
    }

    std::array<bool, 3> ModsScene::Pressed()
    {
        constexpr std::array Bindings = { ModBrowserView::Toggle, ModBrowserView::Import, ModBrowserView::Restart };
        const auto* controls = GetRuntime().GetFeatures().GetOptionPrompts();
        std::array<bool, 3> pressed = {};
        for (std::size_t index = 0; index < Bindings.size(); ++index)
        {
            const auto& binding = Bindings[index];
            const bool down = controls && controls->Held(binding.Key, binding.Button);
            pressed[index] = down && !held[index];
            held[index] = down;
        }
        return pressed;
    }

    void ModsScene::Prepare(FrontEnd&)
    {
        Pressed();
        opacity = interface::MenuTiming::HasAnimations() ? 0.f : 1.f;
        GetNodes().EditTransform(GetNodes().GetRoot()).Opacity = opacity;
        Play(FrontEnd::Sound::Expand);
    }

    void ModsScene::Update(const scene::FrameTime& time, scene::SceneInput& input)
    {
        if (!leaving && opacity > 0.f)
        {
            SamplePointer(input);
        }
        const float step = interface::MenuTiming::HasAnimations() ? MovieMilliseconds(time.Delta) / FadeMilliseconds : 1.f;
        const float next = std::clamp(opacity + (leaving ? -step : step), 0.f, 1.f);
        if (opacity != next)
        {
            opacity = next;
            GetNodes().EditTransform(GetNodes().GetRoot()).Opacity = opacity;
        }
        view.Update(interface::MenuTiming::HasAnimations() ? MovieMilliseconds(time.Delta) / (1000.f * FrameSeconds) : 0.f);
    }

    bool ModsScene::Release()
    {
        leaving = true;
        Play(FrontEnd::Sound::Collapse);
        return interface::MenuTiming::HasAnimations() && opacity > 0.f;
    }

    bool ModsScene::IsPlayedOut() const
    {
        return leaving && opacity <= 0.f;
    }

    void ModsScene::Toggle()
    {
        const auto& mod = catalog.GetEntries()[selected];
        auto& modManager = GetRuntime().GetMods();
        if (!mod.CanToggle() || modManager.GetRevision() != revision || !modManager.SetEnabled(mod.UUID, !mod.Enabled))
        {
            Play(FrontEnd::Sound::Cancel);
            return;
        }
        Refresh();
        Play(FrontEnd::Sound::Scroll);
    }

    void ModsScene::FrontEndUpdate(FrontEnd& frontEnd)
    {
        if (leaving || !frontEnd.GetRequested().empty() || frontEnd.PageState != FrontEnd::RunningPage)
        {
            return;
        }
        auto& runtime = GetRuntime();
        auto shortcuts = Pressed();
        const auto gesture = TakePointer();
        MenuInput command = frontEnd.Input;
        if (gesture && command == MenuInput::None && runtime.GetMods().GetRevision() == revision && std::ranges::none_of(shortcuts, std::identity{}))
        {
            command = PointAt(*gesture, shortcuts);
        }
        const auto [toggle, importPressed, restart] = shortcuts;
        if (focus == BrowserFocus::Restart || focus == BrowserFocus::Import)
        {
            Confirm(command);
            return;
        }

        auto& imports = runtime.GetImports();
        if (auto message = imports.Poll())
        {
            view.SetMessage(std::move(*message));
        }
        if (runtime.GetMods().GetRevision() != revision || runtime.GetTexts().GetRevision() != language)
        {
            Refresh();
        }
        auto preview = imports.GetPreview();
        if (!preview.empty() || (pending && restart))
        {
            focus = preview.empty() ? BrowserFocus::Restart : BrowserFocus::Import;
            accept = false;
            view.Focus(focus, std::move(preview));
            Play(FrontEnd::Sound::Scroll);
        }
        else if (importPressed)
        {
            imports.Choose();
            Play(FrontEnd::Sound::Proceed);
        }
        else if (toggle)
        {
            Toggle();
        }
        else
        {
            Navigate(command);
        }
    }

    MenuInput ModsScene::PointAt(const Pointer& gesture, std::array<bool, 3>& pressed)
    {
        std::size_t index = 0;
        const auto target = view.TargetAt(gesture.Position, index);
        const bool dialog = focus == BrowserFocus::Restart || focus == BrowserFocus::Import;
        if (gesture.Wheel)
        {
            if (dialog)
            {
                return gesture.Wheel > 0 ? MenuInput::Left : MenuInput::Right;
            }
            const bool details = target == BrowserTarget::Details && view.HasActions();
            const auto next = details ? BrowserFocus::Actions : BrowserFocus::List;
            if (focus != next)
            {
                focus = next;
                view.Focus(focus);
            }
            return gesture.Wheel > 0 ? MenuInput::Up : MenuInput::Down;
        }
        if (target == BrowserTarget::List && index < catalog.GetEntries().size())
        {
            if (focus == BrowserFocus::Actions)
            {
                if (!gesture.Clicked)
                {
                    return MenuInput::None;
                }
                focus = BrowserFocus::List;
                view.Focus(focus);
            }
            if (selected != index)
            {
                SelectMod(index);
            }
            return gesture.Clicked && view.HasActions() ? MenuInput::Confirm : MenuInput::None;
        }
        if (target == BrowserTarget::Cancel || target == BrowserTarget::Accept)
        {
            Confirm(target == BrowserTarget::Accept ? MenuInput::Down : MenuInput::Up);
            return gesture.Clicked ? MenuInput::Confirm : MenuInput::None;
        }
        if (!gesture.Clicked)
        {
            return MenuInput::None;
        }
        switch (target)
        {
        case BrowserTarget::Select:
            return MenuInput::Down;
        case BrowserTarget::Confirm:
            return MenuInput::Confirm;
        case BrowserTarget::Back:
            return MenuInput::Back;
        case BrowserTarget::Toggle:
            pressed[0] = true;
            break;
        case BrowserTarget::Import:
            pressed[1] = true;
            break;
        case BrowserTarget::Restart:
            pressed[2] = true;
            break;
        default:
            break;
        }
        return MenuInput::None;
    }

    void ModsScene::SelectMod(std::size_t index)
    {
        selected = index;
        view.Show(catalog, selected, pending, true);
        Play(FrontEnd::Sound::Scroll);
    }

    void ModsScene::Navigate(MenuInput command)
    {
        const bool actions = focus == BrowserFocus::Actions;
        switch (command)
        {
        case MenuInput::Up:
        case MenuInput::Down: {
            const bool forward = command == MenuInput::Down;
            if (actions)
            {
                if (view.Scroll(forward))
                {
                    Play(FrontEnd::Sound::Scroll);
                }
                return;
            }
            const auto count = catalog.GetEntries().size();
            if (count > 1)
            {
                SelectMod((selected + (forward ? 1 : count - 1)) % count);
            }
            break;
        }
        case MenuInput::Confirm:
            if (actions)
            {
                Toggle();
                return;
            }
            if (!view.HasActions())
            {
                Play(FrontEnd::Sound::Cancel);
                return;
            }
            focus = BrowserFocus::Actions;
            view.Focus(focus);
            Play(FrontEnd::Sound::Scroll);
            break;
        case MenuInput::Back:
            if (actions)
            {
                focus = BrowserFocus::List;
                view.Focus(focus);
                Play(FrontEnd::Sound::Back);
            }
            else if (Follow(OptionsMenuScene::Make(menu, options::pages::Mods.ID)))
            {
                Play(FrontEnd::Sound::Back);
            }
            break;
        default:
            break;
        }
    }

    void ModsScene::Confirm(MenuInput command)
    {
        switch (command)
        {
        case MenuInput::Up:
        case MenuInput::Down:
            if (accept != (command == MenuInput::Down))
            {
                accept = !accept;
                view.SelectAction(accept);
                Play(FrontEnd::Sound::Scroll);
            }
            break;
        case MenuInput::Left:
        case MenuInput::Right:
            if (focus == BrowserFocus::Import && view.Scroll(command == MenuInput::Right))
            {
                Play(FrontEnd::Sound::Scroll);
            }
            break;
        case MenuInput::Confirm:
        case MenuInput::Back: {
            const bool proceed = command == MenuInput::Confirm && accept;
            auto& runtime = GetRuntime();
            if (focus == BrowserFocus::Import)
            {
                view.SetMessage(runtime.GetImports().Finish(proceed));
            }
            else if (proceed && !runtime.GetMods().RequestRestart())
            {
                view.SetMessage("Could not restart the game");
            }
            focus = BrowserFocus::List;
            view.Focus(focus);
            Refresh();
            Play(proceed ? FrontEnd::Sound::Proceed : FrontEnd::Sound::Back);
            break;
        }
        default:
            break;
        }
    }
}
