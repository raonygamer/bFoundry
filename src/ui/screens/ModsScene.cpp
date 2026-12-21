#include <foundry/ui/screens/ModsScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <algorithm>
#include <format>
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
        using mods::ModTab;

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
        const bool keep = catalog.GetTab() == tab && selected < entries.size();
        const std::string id = keep ? entries[selected].UUID : std::string();
        const auto profile = keep ? entries[selected].Profile : 0;
        revision = modManager.GetRevision();
        language = runtime.GetTexts().GetRevision();
        auto& imports = runtime.GetImports();
        catalog.Refresh(modManager, imports.GetRuntimeUpdate());
        catalog.Select(tab, imports.GetReleases(), imports.GetDirectoryStatus());
        pending = modManager.IsRestartPending();
        const auto found = std::ranges::find_if(entries, [&](const mods::ModListing& entry)
        {
            return keep && (profile ? profile == entry.Profile : entry.UUID == id);
        });
        const bool removed = found == entries.end();
        if (!removed)
            selected = static_cast<std::size_t>(found - entries.begin());
        else
            selected = entries.empty() ? 0 : std::min(selected, entries.size() - 1);
        if (removed && (focus == BrowserFocus::Actions || focus == BrowserFocus::Files))
        {
            focus = BrowserFocus::List;
            view.Focus(focus);
        }
        view.Show(catalog, selected, pending, removed);
    }

    void ModsScene::SwitchTab(std::size_t index)
    {
        if (index >= positions.size() || index == static_cast<std::size_t>(tab))
            return;
        positions[static_cast<std::size_t>(tab)] = selected;
        selected = positions[index];
        tab = static_cast<ModTab>(index);
        if (tab != ModTab::Installed && !requested)
        {
            requested = true;
            GetRuntime().GetImports().RefreshDirectory();
        }
        focus = BrowserFocus::List;
        view.Focus(focus);
        Refresh();
        Play(FrontEnd::Sound::Scroll);
    }

    std::array<bool, 5> ModsScene::Pressed()
    {
        constexpr std::array Bindings = { ModBrowserView::Toggle, ModBrowserView::Import, ModBrowserView::Restart, ModBrowserView::Previous, ModBrowserView::Next };
        const auto* controls = GetRuntime().GetFeatures().GetOptionPrompts();
        std::array<bool, 5> pressed = {};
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
        const bool animated = interface::MenuTiming::HasAnimations();
        const float elapsed = MovieMilliseconds(time.Delta);
        const float step = animated ? elapsed / FadeMilliseconds : 1.f;
        const float next = std::clamp(opacity + (leaving ? -step : step), 0.f, 1.f);
        if (opacity != next)
        {
            opacity = next;
            GetNodes().EditTransform(GetNodes().GetRoot()).Opacity = opacity;
        }
        if (!animated || elapsed > 0.f)
            view.Update(animated ? elapsed / (1000.f * FrameSeconds) : 0.f);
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

    void ModsScene::Section(bool files)
    {
        const auto next = files ? BrowserFocus::Files : BrowserFocus::Actions;
        if (focus == next)
            return;
        focus = next;
        loadingFiles = files;
        view.Focus(focus);
        Play(FrontEnd::Sound::Scroll);
    }

    void ModsScene::Toggle()
    {
        if (selected >= catalog.GetEntries().size())
            return;
        const auto& mod = catalog.GetEntries()[selected];
        if (mod.Available)
        {
            downloadOrigin = focus;
            focus = BrowserFocus::Download;
            accept = false;
            view.Focus(focus, {
                                  mod.Name + "  " + mod.Version,
                                  std::format("{}  /  {:.2f} MB", mod.Author, static_cast<double>(mod.Bytes) / 1000000.0),
                                  "This mod runs native code with the game's permissions. Only download from authors you trust.",
                              });
            Play(FrontEnd::Sound::Scroll);
            return;
        }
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
        const auto [toggle, importPressed, restart, previous, next] = shortcuts;
        if (focus == BrowserFocus::Restart || focus == BrowserFocus::Import || focus == BrowserFocus::Download)
        {
            Confirm(command);
            return;
        }

        auto& imports = runtime.GetImports();
        if (auto message = imports.Poll())
        {
            view.SetMessage(std::move(*message));
        }
        if (imports.PollDirectory() || runtime.GetMods().GetRevision() != revision || runtime.GetTexts().GetRevision() != language)
        {
            Refresh();
        }
        if (focus == BrowserFocus::Files && loadingFiles)
        {
            const auto& mod = catalog.GetEntries()[selected];
            if (const auto* history = imports.PollFiles(mod.Profile))
            {
                view.ShowFiles(mods::ModCatalog::Files(*history, mod.Details->Active.ID));
                loadingFiles = false;
            }
        }
        auto preview = imports.GetPreview();
        if (!preview.empty() || (pending && restart))
        {
            focus = preview.empty() ? BrowserFocus::Restart : BrowserFocus::Import;
            accept = false;
            view.Focus(focus, std::move(preview));
            Play(FrontEnd::Sound::Scroll);
        }
        else if (previous || next)
        {
            if (tab != ModTab::Installed && focus != BrowserFocus::List)
                Section(focus != BrowserFocus::Files);
            else
                SwitchTab((static_cast<std::size_t>(tab) + (next ? 1 : positions.size() - 1)) % positions.size());
        }
        else if (importPressed && focus == BrowserFocus::List)
        {
            if (tab == ModTab::Installed)
                imports.Choose();
            else
            {
                imports.RefreshDirectory();
                focus = BrowserFocus::List;
                view.Focus(focus);
                Refresh();
            }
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

    MenuInput ModsScene::PointAt(const Pointer& gesture, std::array<bool, 5>& pressed)
    {
        std::size_t index = 0;
        const auto target = view.TargetAt(gesture.Position, index);
        if (gesture.Wheel)
            return gesture.Wheel > 0 ? MenuInput::Up : MenuInput::Down;
        if (target == BrowserTarget::List && index < catalog.GetEntries().size())
        {
            if (selected != index)
            {
                SelectMod(index);
            }
            return gesture.Clicked && view.HasActions() ? MenuInput::Confirm : MenuInput::None;
        }
        if (target == BrowserTarget::Cancel || target == BrowserTarget::Accept)
        {
            Confirm(target == BrowserTarget::Accept ? MenuInput::Right : MenuInput::Left);
            return gesture.Clicked ? MenuInput::Confirm : MenuInput::None;
        }
        if (!gesture.Clicked)
        {
            return MenuInput::None;
        }
        switch (target)
        {
        case BrowserTarget::Section:
            Section(index == 1);
            break;
        case BrowserTarget::Tab:
            SwitchTab(index);
            break;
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
        const bool actions = focus == BrowserFocus::Actions || focus == BrowserFocus::Files;
        switch (command)
        {
        case MenuInput::Left:
        case MenuInput::Right:
        case MenuInput::Up:
        case MenuInput::Down: {
            const bool vertical = command == MenuInput::Down || command == MenuInput::Up;
            const bool forward = command == MenuInput::Down || command == MenuInput::Right;
            if (actions)
            {
                if (!vertical && tab != ModTab::Installed)
                    Section(forward);
                else if (view.Scroll(forward))
                {
                    Play(FrontEnd::Sound::Scroll);
                }
                return;
            }
            const auto count = catalog.GetEntries().size();
            const auto adjacent = ModBrowserView::Adjacent(selected, count, vertical, forward);
            if (adjacent != selected)
                SelectMod(adjacent);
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
            Section(false);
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
        case MenuInput::Left:
        case MenuInput::Right:
            if (accept != (command == MenuInput::Right))
            {
                accept = !accept;
                view.SelectAction(accept);
                Play(FrontEnd::Sound::Scroll);
            }
            break;
        case MenuInput::Up:
        case MenuInput::Down:
            if (focus != BrowserFocus::Restart && view.Scroll(command == MenuInput::Down))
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
            else if (focus == BrowserFocus::Download)
            {
                if (proceed && !runtime.GetImports().Download(catalog.GetEntries()[selected].Profile))
                    view.SetMessage("Another import is in progress");
            }
            else if (proceed && !runtime.GetMods().RequestRestart())
            {
                view.SetMessage("Could not restart the game");
            }
            focus = !proceed && focus == BrowserFocus::Download ? downloadOrigin : BrowserFocus::List;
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
