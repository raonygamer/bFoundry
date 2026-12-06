#include <foundry/ui/menus/OptionsScene.hpp>

#include <foundry/Features.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/i18n/Captions.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/options/OptionControls.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/parts/MenuRow.hpp>
#include <foundry/ui/parts/Prompt.hpp>
#include <foundry/ui/parts/Selector.hpp>
#include <foundry/ui/scene/SceneManager.hpp>
#include <foundry/ui/widgets/Animation.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <utility>

namespace foundry::ui::menus
{
    namespace
    {
        // How one of the options movies lays its rows out, as USA default.xbe's movies do.
        struct Layout
        {
            // Apt's name for the movie.
            std::string_view Movie;
            // The page as the front end loads it.
            std::string_view Page;
            // The first row's clip, which the runtime's rows hang from.
            std::string_view Anchor;
            // The movie's own rows and what shows their values, hidden.
            std::span<const std::string_view> Hidden;
            // The rows' pitch, and how many show at once, above the page's prompts.
            float Pitch;
            std::size_t Window;
            // The clip whose timeline shows the rows, one every RevealEvery frames from
            // RevealFrom, top to bottom; none where they show with the page.
            std::string_view Reveal;
            std::uint32_t RevealFrom;
            std::uint32_t RevealEvery;
            // Where Back goes from the menu's own rows: a native, or else a page.
            std::string_view BackNative;
            std::string_view BackPage;
        };

        constexpr std::array<std::string_view, 4> TitleRows = { "Main.TextAnim.ControllerSetup_Text", "Main.TextAnim.SoundSetup_Text", "Main.TextAnim.PictureSetup_Text", "Main.TextAnim.Playerprofile_Text" };
        constexpr std::array<std::string_view, 13> PauseRows = {
            "Main.ToggleCrouch",
            "Main.ToggleCrouchOn_Text",
            "Main.ToggleCrouchOff_Text",
            "Main.InvertLook",
            "Main.InvertLookOn_Text",
            "Main.InvertLookOff_Text",
            "Main.Vibration",
            "Main.VibrationOn_Text",
            "Main.VibrationOff_Text",
            "Main.SFXVolume",
            "Main.Sound_Volume",
            "Main.MusicVolume",
            "Main.Music_Volume",
        };

        // OptionsMenuXbox: its rows in TextAnim, which shows them from its frame 46 (Flash's
        // 47), three frames apart; its script's SelectBack saves the settings and goes back.
        constexpr Layout TitleLayout = { "optionsmenuxbox", OptionsScene::TitleMovie, TitleRows[0], TitleRows, 25.f, 8, "Main.TextAnim", 46, 3, "StartAutosaveSettings", {} };
        // PauseMenuOptionXbox: its rows in Main, which slide in with it; Back to PauseMenu.
        constexpr Layout PauseLayout = { "pausemenuoptionxbox", OptionsScene::PauseMovie, PauseRows[0], PauseRows, 27.f, 8, {}, 0, 0, {}, "PauseMenu" };

        const Layout& layoutOf(OptionsScene::Menu menu) noexcept
        {
            return menu == OptionsScene::Menu::Title ? TitleLayout : PauseLayout;
        }

        // The title menu's PROFILE, the game's ProfileOptions, among the catalog's pages
        // by its order.
        constexpr std::string_view ProfileLabel = "$FE_PLAYERPROFILE";
        constexpr std::string_view ProfilePage = "ProfileOptions";
        constexpr std::int32_t ProfileOrder = 3;
        // The field the page's title shows in.
        constexpr std::string_view TitleField = "$FE_OPTIONS";
        // The values end this far inside the selector's right tick.
        constexpr float ValueGap = 7.f;
        // The page's commands, right of BACK and APPLY above it, in its units, as Blackout
        // Legacy offered them; dimmed this far while they cannot run.
        constexpr std::string_view BackExport = "Control_Prompt_BACK";
        constexpr float CommandIndent = 110.f;
        constexpr float CommandPitch = 28.f;
        constexpr float Dimmed = 0.45f;
        // The pause menu's window over the world, as legacy's PreviewStage opened it: how
        // long it takes, its edges once open, by the canvas's width, and the curtains either
        // side of it, Main's clips at these depths.
        constexpr float PreviewSeconds = 0.35f;
        constexpr float LongestPreviewStep = 0.1f;
        constexpr float WindowLeft = 0.045f;
        constexpr float WindowRight = 0.53f;
        constexpr std::string_view LeftCurtain = "Main.#1";
        constexpr std::string_view RightCurtain = "Main.#8";
        constexpr scene::Point StageSize = { 640.f, 480.f };
        // What APPLY shows as while the row focused has its own settings.
        constexpr std::string_view SettingsLabel = "foundry-interface/settings";
    }

    OptionsScene::OptionsScene(PageScripts& scripts, Menu menu, options::OptionCatalog& catalog, OptionsNavigation& navigation, const i18n::Captions& captions) :
        MenuScene(scripts, std::string(layoutOf(menu).Movie)),
        m_Menu(menu),
        m_Catalog(catalog),
        m_Navigation(navigation),
        m_Captions(captions)
    {
        // The page's title in the menu's.
        clip().setText([this](std::string_view source)
        {
            const options::OptionPage* const shown = page();
            return shown && source.starts_with(TitleField) ? text(shown->Title) : widgets::MovieClip::textFor(source);
        });
        m_List = &stage().addChild("rows");
        clip().pin(std::string(layoutOf(menu).Anchor), *m_List);
        if (const std::optional<std::string> back = clip().findImported(Main, BackExport))
        {
            widgets::Widget& commands = stage().addChild("commands");
            clip().pin(*back, commands);
            for (std::size_t index = 0; index < m_Commands.size(); ++index)
            {
                widgets::Widget& command = commands.add(parts::Prompt());
                command.Position = { CommandIndent, static_cast<options::OptionCommand>(index) == options::OptionCommand::Apply ? -CommandPitch : 0.f };
                command.Visible = false;
                m_Commands[index] = &command;
            }
        }
    }

    options::OptionPage* OptionsScene::page() const noexcept
    {
        return m_Navigation.Pages.empty() ? nullptr : m_Navigation.Pages.back().Page;
    }

    std::string OptionsScene::text(std::string_view label) const
    {
        if (label.starts_with('$'))
        {
            return PageScripts::gameString(label.substr(1)).value_or(std::string(label));
        }
        return m_Captions.render(label, true);
    }

    OptionsScene::Row& OptionsScene::addRow(std::string label)
    {
        parts::MenuRow made;
        made.Label = std::move(label);
        widgets::Widget& widget = m_List->add(made);
        widget.Opacity = 0.f;
        Row& row = m_Rows.emplace_back();
        row.Widget = &widget;
        row.Pressed = &MenuScene::addRow(widget);
        return row;
    }

    void OptionsScene::addMenuRows()
    {
        const auto menu = static_cast<std::uint32_t>(m_Menu == Menu::Title ? options::OptionMenus::Title : options::OptionMenus::Pause);
        bool profile = m_Menu == Menu::Title;
        const auto addProfile = [this]
        {
            addRow(text(ProfileLabel)).Pressed->SelectPage = std::string(ProfilePage);
        };
        for (options::OptionPage* const entry : m_Catalog.entries())
        {
            if ((static_cast<std::uint32_t>(entry->Menus) & menu) == 0)
            {
                continue;
            }
            if (profile && entry->Order > ProfileOrder)
            {
                addProfile();
                profile = false;
            }
            addRow(text(entry->Title)).Pressed->Press = [this, entry]
            {
                return open(*entry);
            };
        }
        if (profile)
        {
            addProfile();
        }
    }

    void OptionsScene::addPageRows(options::OptionPage& shown)
    {
        for (options::OptionRow& option : shown.Rows)
        {
            Row& row = addRow(text(option.label()));
            row.Option = &option;
            options::OptionRow* const target = &option;
            row.Pressed->Press = [this, target]
            {
                if (!target->available())
                {
                    return false;
                }
                if (options::OptionPage* const linked = target->linked())
                {
                    return open(*linked);
                }
                return target->press();
            };
            row.Pressed->Step = [target](int direction)
            {
                return target->available() && target->step(direction);
            };
        }
    }

    void OptionsScene::prepare()
    {
        const Layout& layout = layoutOf(m_Menu);
        options::OptionPage* const shown = page();
        if (shown)
        {
            addPageRows(*shown);
            setBackFunction([this]
            {
                close();
            });
            if (shown->Opened)
            {
                shown->Opened();
            }
        }
        else
        {
            addMenuRows();
            if (!layout.BackNative.empty())
            {
                setBackNative(std::string(layout.BackNative));
            }
            if (!layout.BackPage.empty())
            {
                setPageBack(std::string(layout.BackPage));
            }
            // Out of the menu: it opens again on its first row.
            setBackFunction([this]
            {
                m_BackedOut = true;
            });
        }
        if (m_Rows.empty())
        {
            return;
        }
        for (std::size_t index = 0; index + 1 < m_Rows.size(); ++index)
        {
            m_Rows[index].Pressed->Down = m_Rows[index + 1].Pressed;
            m_Rows[index + 1].Pressed->Up = m_Rows[index].Pressed;
        }
        if (m_Rows.size() > 1)
        {
            m_Rows.front().Pressed->Up = m_Rows.back().Pressed;
            m_Rows.back().Pressed->Down = m_Rows.front().Pressed;
        }
        const std::size_t focus = std::min(shown ? m_Navigation.Pages.back().Focus : m_Navigation.Focus, m_Rows.size() - 1);
        m_First = focus >= layout.Window ? focus - layout.Window + 1 : 0;
        place();
        setFocus(*m_Rows[focus].Pressed);
    }

    void OptionsScene::released()
    {
        if (!m_Navigation.Reloading)
        {
            // Out of the options: the pages open close.
            options::OptionPage* const shown = page();
            if (shown && shown->Closed)
            {
                shown->Closed();
            }
            // Back to the menu's row as the page it opened, as PROFILE's, comes back to it;
            // out of the menu, to its first.
            m_Navigation.Focus = m_BackedOut ? 0 : shown == nullptr ? focusedRow()
                                                                    : m_Navigation.Focus;
            m_Navigation.Pages.clear();
            m_Navigation.Preview = 0.f;
        }
        m_Navigation.Reloading = false;
    }

    bool OptionsScene::open(options::OptionPage& opened)
    {
        // A full-screen page, as MODS, opens over the menu, which stays as it is.
        if (opened.Scene)
        {
            std::unique_ptr<scene::Scene> made = opened.Scene([this]
            {
                playChange();
            });
            if (!made)
            {
                return false;
            }
            runtime().scenes().push(std::move(made));
            return true;
        }
        // A page listed without rows, as MOD SETTINGS without mods, does not open.
        if (opened.Rows.empty())
        {
            return false;
        }
        options::OptionPage* const shown = page();
        if (shown)
        {
            m_Navigation.Pages.back().Focus = focusedRow();
            if (shown->Closed)
            {
                shown->Closed();
            }
        }
        else
        {
            m_Navigation.Focus = focusedRow();
        }
        m_Navigation.Pages.push_back({ &opened, 0 });
        reload();
        return true;
    }

    void OptionsScene::close()
    {
        if (options::OptionPage* const shown = page(); shown && shown->Closed)
        {
            shown->Closed();
        }
        m_Navigation.Pages.pop_back();
        reload();
    }

    void OptionsScene::reload()
    {
        m_Navigation.Reloading = true;
        scripts().open(layoutOf(m_Menu).Page);
    }

    std::size_t OptionsScene::focusedRow() const noexcept
    {
        const Button* const focused = focus();
        const auto found = std::ranges::find(m_Rows, focused, &Row::Pressed);
        return found == m_Rows.end() ? 0 : static_cast<std::size_t>(found - m_Rows.begin());
    }

    void OptionsScene::frontEndUpdate(fixes::layout::FrontEnd& frontEnd)
    {
        // The page's own handling of the press comes first, as while it waits for a key to
        // bind.
        options::OptionPage* const shown = page();
        if (shown && shown->Command && !m_Rows.empty() && frontEnd.Leaving == 0 && shown->Command(focusedRow(), frontEnd.Input))
        {
            frontEnd.Input = fixes::layout::MenuInput::None;
        }
        if (runCommands(frontEnd))
        {
            frontEnd.Input = fixes::layout::MenuInput::None;
        }
        MenuScene::frontEndUpdate(frontEnd);
        place();
        preview();
    }

    void OptionsScene::preview()
    {
        if (m_Menu != Menu::Pause)
        {
            return;
        }
        const options::OptionPage* const display = m_Catalog.find(options::pages::Display.ID);
        const options::OptionPage* const graphics = m_Catalog.find(options::pages::Graphics.ID);
        const bool wanted = std::ranges::any_of(m_Navigation.Pages, [display, graphics](const OptionsNavigation::Opened& opened)
        {
            return opened.Page && (opened.Page == display || opened.Page == graphics);
        });
        const auto now = std::chrono::steady_clock::now();
        const float seconds = std::min(std::chrono::duration<float>(now - m_Navigation.PreviewMoved).count(), LongestPreviewStep);
        m_Navigation.PreviewMoved = now;
        const float step = interface::MenuTiming::animations() ? seconds * static_cast<float>(interface::MenuTiming::speed()) / PreviewSeconds : 1.f;
        m_Navigation.Preview = std::clamp(m_Navigation.Preview + (wanted ? step : -step), 0.f, 1.f);
        const float time = m_Navigation.Preview;
        const float open = time * time * (3.f - 2.f * time);
        const std::optional<scene::Rect> left = clip().bounds(LeftCurtain);
        const std::optional<scene::Rect> right = clip().bounds(RightCurtain);
        const std::optional<scene::Affine> main = clip().transform(Main);
        if (!(open > 0.f) || !left || !right || !main || !(main->A > 0.f))
        {
            clip().clearAdjustments();
            stage().Position.X = 0.f;
            return;
        }
        // The curtains go to the window's edges; the rest of the page moves over by as much
        // as its curtain is short of the window, and the values stay, as the selector's
        // right end does.
        const float inset = std::max(0.f, (root().Size.X - StageSize.X) * 0.5f);
        const float width = StageSize.X + 2.f * inset;
        const float openLeft = WindowLeft * width - inset;
        const float openRight = WindowRight * width - inset;
        const float leftEdge = left->X + left->Width;
        const float rightEdge = right->X;
        const float shift = std::max(0.f, openRight - rightEdge) * open;
        stage().Position.X = shift;
        clip().adjust(std::string(LeftCurtain), { { ((openLeft - leftEdge) * open - shift) / main->A, 0.f }, open });
        clip().adjust(std::string(RightCurtain), { { ((openRight - rightEdge) * open - shift) / main->A, 0.f }, open });
    }

    bool OptionsScene::runCommands(const fixes::layout::FrontEnd& frontEnd)
    {
        options::OptionPage* const shown = page();
        const options::OptionControls* const controls = runtime().features().optionPrompts();
        const std::size_t focused = focusedRow();
        const options::OptionRow* const row = focused < m_Rows.size() ? m_Rows[focused].Option : nullptr;
        options::OptionPage* const details = row ? row->details() : nullptr;
        bool ran = false;
        for (std::size_t index = 0; index < m_Commands.size(); ++index)
        {
            widgets::Widget* const widget = m_Commands[index];
            if (!widget)
            {
                continue;
            }
            const auto command = static_cast<options::OptionCommand>(index);
            const bool offersDetails = details && command == options::OptionCommand::Apply;
            const options::OptionAction* const action = shown ? &shown->Actions[index] : nullptr;
            const bool offered = controls && (offersDetails || (action && !action->Label.empty() && action->Run));
            widget->Visible = offered;
            if (!offered)
            {
                m_CommandHeld[index] = true;
                continue;
            }
            const bool held = controls->held(command);
            const bool enabled = offersDetails || !action->Enabled || action->Enabled();
            widget->Opacity = enabled ? 1.f : Dimmed;
            if (auto* const caption = widget->component<parts::PromptCaption>())
            {
                caption->Caption = m_Captions.render(offersDetails ? SettingsLabel : std::string_view(action->Label), true);
            }
            widgets::Widget* const glyph = widget->find(parts::Prompt::GlyphName);
            if (auto* const image = glyph ? glyph->component<parts::PromptGlyph>() : nullptr)
            {
                image->Image = controls->glyph(command);
            }
            const bool pressed = held && !std::exchange(m_CommandHeld[index], held);
            m_CommandHeld[index] = held;
            if (!pressed || !enabled || ran || frontEnd.Leaving != 0)
            {
                continue;
            }
            if (widgets::Animation* const flash = widget->animation(parts::Prompt::Flash); flash && interface::MenuTiming::animations())
            {
                flash->play();
            }
            if (offersDetails)
            {
                playChange();
                ran = open(*details);
            }
            else if (action->Run())
            {
                if (shown->Closed)
                {
                    shown->Closed();
                }
                playChange();
                ran = true;
            }
        }
        return ran;
    }

    void OptionsScene::place()
    {
        const Layout& layout = layoutOf(m_Menu);
        for (const std::string_view hidden : layout.Hidden)
        {
            clip().setVisible(hidden, false);
        }
        if (m_Rows.empty())
        {
            return;
        }
        // The window follows the focus.
        const std::size_t focused = focusedRow();
        if (focused < m_First)
        {
            m_First = focused;
        }
        else if (focused >= m_First + layout.Window)
        {
            m_First = focused - layout.Window + 1;
        }
        const parts::SelectorShape* const shape = selector().component<parts::SelectorShape>();
        const float right = shape ? shape->right() - ValueGap : parts::MenuRow{}.Right;
        const std::optional<std::uint32_t> revealed = layout.Reveal.empty() ? std::nullopt : clip().frame(layout.Reveal);
        for (std::size_t index = 0; index < m_Rows.size(); ++index)
        {
            const Row& row = m_Rows[index];
            const bool inWindow = index >= m_First && index < m_First + layout.Window;
            const auto place = static_cast<float>(index) - static_cast<float>(m_First);
            row.Widget->Position = { 0.f, place * layout.Pitch };
            row.Widget->Visible = inWindow;
            const bool shownNow = !revealed || *revealed >= layout.RevealFrom + layout.RevealEvery * static_cast<std::uint32_t>(std::max(place, 0.f));
            row.Widget->Opacity = shownNow ? 1.f : 0.f;
            if (auto* const view = row.Widget->component<parts::MenuRowView>())
            {
                view->Right = right;
                if (row.Option)
                {
                    view->Value = text(row.Option->value());
                    view->Available = row.Option->available();
                }
            }
        }
    }
}
