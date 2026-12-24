#include <foundry/ui/screens/OptionPageScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/ui/options/GameOptions.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/InputScene.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using black::MenuInput;
        using options::OptionCommand;
        using options::OptionMenus;
        using options::OptionPage;
    }

    std::unique_ptr<PageScene> OptionPageScene::Make(OptionMenus menu, std::string_view id, bool movie)
    {
        auto& catalog = GetRuntime().GetOptions();
        auto* definition = catalog.Find(id);
        if (!definition || !definition->IsVisible(menu))
        {
            return nullptr;
        }
        if (id == options::pages::Input.ID && GetRuntime().GetFeatures().GetInputMenus())
            return InputScene::Make(menu, movie, *definition);
        auto path = std::make_unique<Visit>(catalog, menu, id, movie);
        if (!path->Navigator.Open(definition))
        {
            return nullptr;
        }
        return Build(std::move(path), 0);
    }

    std::unique_ptr<PageScene> OptionPageScene::Build(std::unique_ptr<Visit> path, std::size_t selection)
    {
        const auto* definition = path->Navigator.GetPage();
        if (!definition)
        {
            return OptionsMenuScene::Make(path->Menu, path->ID);
        }
        OptionPageNotice notice(*definition);
        GetRuntime().GetEvents().Publish(notice);
        if (!notice.Message.empty())
        {
            auto warningDesign = OptionsMenuScene::Design(path->Menu, MenuLabel::Caption("WARNING"));
            warningDesign.Values = true;
            warningDesign.Rows.push_back(MenuLabel::Caption("I UNDERSTAND"));
            path->Details = false;
            auto screen = std::unique_ptr<OptionPageScene>(new OptionPageScene(warningDesign, std::move(path), {}));
            screen->warning = true;
            const auto section = screen->AddSection(Section::AboveRows);
            screen->GetNodes().EditLayout(section).Margin.Bottom = SectionGap * 2;
            const auto caption = screen->AddCaption(section, MenuLabel::Caption(notice.Message), Shaded, ValueWidth);
            screen->GetNodes().Edit<scene::Text>(caption)->Size = 12.f;
            return screen;
        }
        std::vector<std::size_t> order;
        const auto visible = [&](std::size_t index)
        {
            return index < definition->Rows.size() && definition->Rows[index].IsVisible(path->Menu);
        };
        for (std::size_t index = 0; index < definition->Rows.size(); ++index)
        {
            if (visible(index))
            {
                order.push_back(index);
            }
        }
        OptionPageBuilding event(path->Menu, *definition, order, selection);
        GetRuntime().GetEvents().Publish(event);
        std::erase_if(order, [&](std::size_t index)
        {
            return !visible(index);
        });
        auto design = OptionsMenuScene::Design(path->Menu, MenuLabel::Caption(definition->Title));
        design.Values = true;
        design.Focus = event.Focus;
        path->Details = false;
        for (const auto index : order)
        {
            path->Details = path->Details || definition->Rows[index].HasDetails();
            design.Rows.push_back(MenuLabel::Caption(definition->Rows[index].GetLabel()));
        }
        if (auto* bindings = GetRuntime().GetFeatures().GetOptionPrompts())
        {
            for (std::size_t index = 0; index < definition->Actions.size(); ++index)
            {
                const auto& action = definition->Actions[index];
                const auto command = static_cast<OptionCommand>(index);
                const bool dynamic = command == OptionCommand::Apply && path->Details;
                if (action.Run || dynamic)
                {
                    if (!design.ShortcutRow)
                        design.ShortcutRow = static_cast<std::uint8_t>(1 + index);
                    scene::ButtonPromptBlueprint button;
                    button.Key = bindings->Key(command);
                    button.Button = bindings->Button(command);
                    design.Prompts.push_back({ std::move(button), dynamic ? MenuLabel::Literal({}) : MenuLabel::Caption(action.Label) });
                }
            }
        }
        Logger::Debug("ui: options: {} rows on {}", order.size(), definition->Title);
        return std::unique_ptr<PageScene>(new OptionPageScene(design, std::move(path), std::move(order)));
    }

    OptionPageScene::OptionPageScene(const MenuPageDesign& design, std::unique_ptr<Visit> path, std::vector<std::size_t> order) :
        MenuPageScene(design),
        visit(std::move(path)),
        indices(std::move(order))
    {
        const auto& texts = GetRuntime().GetTexts();
        if (std::ranges::any_of(design.Rows, [&](const MenuLabel& label)
        {
            return label.Value.contains('/') && texts.HasKey(label.Value + "/help");
        }))
        {
            // Reserve the same space for every row, even when only some
            // contributors to the shared page supply descriptions.
            const auto section = AddSection(Section::AbovePrompts);
            GetNodes().Edit<scene::Stack>(section)->Justify = 1.f;
            help = AddCaption(section, MenuLabel::Literal({}), Shaded, ValueWidth);
        }
        if (visit->Menu == OptionMenus::Pause && visit->ID == options::pages::Display.ID)
        {
            SetWorldPreview(visit->PreviewOpen);
            visit->PreviewOpen = true;
        }
    }

    void OptionPageScene::Update(const scene::FrameTime& time, scene::SceneInput& input)
    {
        MenuPageScene::Update(time, input);
        auto& tree = GetNodes();
        if (!help || !visit || !tree.GetSurface().Text)
            return;
        const auto& texts = GetRuntime().GetTexts();
        const auto row = GetFocus();
        const float width = GetValueWidth();
        const auto* current = std::as_const(tree).GetComponent<scene::Text>(help);
        const bool resize = described == SIZE_MAX || language != texts.GetRevision() || current->WrapWidth != width;
        if (!resize && described == row)
            return;

        const auto* definition = visit->Navigator.GetPage();
        const auto description = [&](std::size_t index) -> std::string
        {
            if (!definition || index >= definition->Rows.size())
                return {};
            const auto key = definition->Rows[index].GetLabel() + "/help";
            return texts.HasKey(key) ? texts.Caption(key, true) : std::string{};
        };
        auto* caption = tree.Edit<scene::Text>(help);
        const auto fit = [&](std::size_t index)
        {
            // Reduce the size before taking extra lines from the row list.
            // Keep room for navigation even with a long translation.
            constexpr float PreferredHeight = 90.f;
            constexpr float MinimumSize = 9.f;
            constexpr float MaximumHeight = 14.f * MinimumSize;
            caption->Value = description(index);
            caption->Size = 11.f;
            float height = 0.f;
            for (;;)
            {
                height = static_cast<float>(caption->GetLines(tree).size()) * caption->Size;
                if (height <= PreferredHeight || caption->Size <= MinimumSize)
                    return std::min(height, MaximumHeight);
                caption->Size -= 1.f;
            }
        };
        if (resize)
        {
            // Measure each translation at the same width used to draw it.
            // A longer explanation must never move a row away from the pointer.
            caption->WrapWidth = width;
            float height = 33.f;
            for (const auto index : indices)
                height = std::max(height, fit(index));
            tree.EditLayout(tree.Parent(help)).Height = scene::Length::Fixed(height);
        }
        described = row;
        language = texts.GetRevision();
        // Text clips by the top of the last line, inclusive.
        const float height = fit(row < indices.size() ? indices[row] : SIZE_MAX);
        caption->MaxHeight = std::max(0.f, height - caption->Size);
    }

    void OptionPageScene::Prepare(FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        if (warning)
            return;
        if (auto* bindings = GetRuntime().GetFeatures().GetOptionPrompts())
        {
            for (std::size_t index = 0; index < held.size(); ++index)
            {
                held[index] = bindings->Held(static_cast<OptionCommand>(index));
            }
        }
        if (const auto* definition = visit->Navigator.GetPage())
        {
            Refresh(*definition);
        }
    }

    void OptionPageScene::Refresh(const OptionPage& definition)
    {
        const auto& texts = GetRuntime().GetTexts();
        for (std::size_t row = 0; row < indices.size(); ++row)
        {
            if (indices[row] >= definition.Rows.size())
            {
                SetValue(row, {}, false);
                continue;
            }
            const auto& source = definition.Rows[indices[row]];
            const auto* linked = source.GetLinked();
            const bool enabled = source.IsAvailable() && (!linked || linked->HasRows(visit->Menu));
            const float progress = source.Progress ? source.Progress() : -1.f;
            SetValue(row, progress < 0.f ? texts.Caption(source.GetValue(), true) : std::string(), enabled, source.CanStep());
            SetProgress(row, progress);
        }
        const auto selectedRow = GetFocus();
        const bool toggle = selectedRow < indices.size() && indices[selectedRow] < definition.Rows.size() && definition.Rows[indices[selectedRow]].HasToggle() && definition.Rows[indices[selectedRow]].IsAvailable();
        if (toggle != toggling)
        {
            toggling = toggle;
            SetPrompt(1, true, options::OptionCaption(toggle ? "foundry-input/toggle" : "$FE_CONFIRM"));
        }
        // Commands follow SELECT, CONFIRM and BACK.
        std::size_t prompt = 3;
        for (std::size_t index = 0; index < definition.Actions.size(); ++index)
        {
            const auto& action = definition.Actions[index];
            if (visit->Details && index == static_cast<std::size_t>(OptionCommand::Apply))
            {
                const auto row = GetFocus();
                const bool details = row < indices.size() && indices[row] < definition.Rows.size() && definition.Rows[indices[row]].GetDetails();
                SetPromptVisible(prompt, details || action.Run);
                const auto label = details || !action.Run ? "foundry-i18n/settings" : action.Label;
                SetPrompt(prompt++, details || (action.Run && (!action.Enabled || action.Enabled())), options::OptionCaption(label));
            }
            else if (action.Run)
            {
                SetPrompt(prompt++, !action.Enabled || action.Enabled());
            }
        }
    }

    bool OptionPageScene::HandleInput(FrontEnd& frontEnd, MenuInput input, std::optional<std::size_t> shortcut)
    {
        if (!visit || frontEnd.PageState != FrontEnd::RunningPage)
        {
            return true;
        }
        auto& navigator = visit->Navigator;
        const auto* definition = navigator.GetPage();
        if (!definition)
        {
            return GoBack(frontEnd);
        }
        if (warning)
            return false;
        const auto row = GetFocus();
        const bool captured = row < indices.size() && indices[row] < definition->Rows.size() && navigator.Command(indices[row], input);
        bool consumed = captured;
        std::size_t prompt = 0;
        if (auto* bindings = GetRuntime().GetFeatures().GetOptionPrompts())
        {
            for (std::size_t index = 0; index < held.size(); ++index)
            {
                const auto command = static_cast<OptionCommand>(index);
                const bool down = bindings->Held(command);
                const bool shown = definition->Actions[index].Run || (command == OptionCommand::Apply && visit->Details);
                const bool clicked = shown && shortcut == prompt;
                if (shown)
                {
                    ++prompt;
                }
                const bool pressed = clicked || (down && !held[index]);
                held[index] = down;
                if (consumed || !pressed)
                {
                    continue;
                }
                if (command == OptionCommand::Apply && row < indices.size() && indices[row] < definition->Rows.size() && definition->Rows[indices[row]].GetDetails())
                {
                    Play(Change(0, true) ? FrontEnd::Sound::Proceed : FrontEnd::Sound::Cancel);
                    return true;
                }
                if (definition->Actions[index].Run)
                {
                    Play(navigator.Run(command) ? FrontEnd::Sound::Proceed : FrontEnd::Sound::Cancel);
                    consumed = true;
                }
            }
        }
        if (!consumed && (input == MenuInput::Left || input == MenuInput::Right || input == MenuInput::Confirm))
        {
            const auto* source = row < indices.size() && indices[row] < definition->Rows.size() ? &definition->Rows[indices[row]] : nullptr;
            const bool confirm = input == MenuInput::Confirm;
            const bool ownSound = source && source->PlaysChangeSound && (!confirm || !source->GetLinked());
            if (!confirm || ownSound)
            {
                const int step = input == MenuInput::Left ? -1 : 1;
                if (!Change(confirm ? 0 : step))
                {
                    Play(FrontEnd::Sound::Cancel);
                }
                else if (!ownSound)
                {
                    Play(FrontEnd::Sound::Scroll);
                }
                consumed = true;
            }
        }
        if (visit && visit->Navigator.GetPage() == definition)
        {
            Refresh(*definition);
        }
        return consumed;
    }

    bool OptionPageScene::Change(int direction, bool details)
    {
        const std::size_t row = GetFocus();
        const auto* definition = visit->Navigator.GetPage();
        if (!definition || row >= indices.size() || indices[row] >= definition->Rows.size())
            return false;
        const bool accepted = details ? visit->Navigator.Open(definition->Rows[indices[row]].GetDetails()) : visit->Navigator.Change(indices[row], direction);
        if (!accepted)
        {
            return false;
        }
        if (visit->Navigator.GetPage() != definition)
        {
            visit->Focus.push_back(row);
            if (visit->PreviewOpen)
                SetWorldPreview(true);
            return Follow(Build(std::move(visit), 0));
        }
        return true;
    }

    bool OptionPageScene::Confirm(FrontEnd&, std::size_t)
    {
        if (!warning)
            return Change(0);
        const auto* definition = visit->Navigator.GetPage();
        if (!definition)
            return false;
        OptionPageNotice accepted(*definition, true);
        GetRuntime().GetEvents().Publish(accepted);
        // Replace only the presentation. Back still returns to the calling page.
        return Follow(Build(std::move(visit), 0));
    }

    bool OptionPageScene::GoBack(FrontEnd& frontEnd)
    {
        if (visit->Navigator.Back() && !visit->Focus.empty())
        {
            const auto selection = visit->Focus.back();
            visit->Focus.pop_back();
            if (visit->PreviewOpen)
                SetWorldPreview(true);
            return Follow(Build(std::move(visit), selection));
        }
        if (visit->PreviewOpen)
            SetWorldPreview(false);
        if (visit->Movie)
        {
            return frontEnd.Open("OptionsMenuXbox");
        }
        return Follow(OptionsMenuScene::Make(visit->Menu, visit->ID));
    }
}
