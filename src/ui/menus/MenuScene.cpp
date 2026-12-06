#include <foundry/ui/menus/MenuScene.hpp>

#include <foundry/Features.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/parts/MenuRow.hpp>
#include <foundry/ui/parts/Prompt.hpp>
#include <foundry/ui/parts/Selector.hpp>
#include <foundry/ui/widgets/Animation.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <algorithm>
#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        using fixes::layout::MenuInput;

        constexpr std::string_view TextAnim = "Main.TextAnim";
        constexpr std::string_view Selector = "Main.ButtonSelector";
        constexpr std::string_view SelectPrompt = "Main.SelectPrompt";
        constexpr std::string_view ConfirmPrompt = "Main.ConfirmPrompt";
        constexpr std::string_view BackPrompt = "Main.BackPrompt";
        constexpr std::string_view OpenSound = "SNDOpen";
        constexpr std::string_view SelectSound = "SNDSelect";
        constexpr std::string_view ChangeSound = "SNDChange";
        constexpr std::string_view BackSound = "SNDBack";
        constexpr std::string_view ErrorSound = "SNDError";
        // A sound's or a prompt's frame its play starts at (gotoAndPlay(2)).
        constexpr std::uint32_t PlayFrame = 1;
        // The front end waits for a page's closing where it was let go in Main's last frames
        // (0x1245D6); before them, it leaves at once.
        constexpr std::uint32_t PlayOutFrames = 10;
        // The movie's stage, centred in the 4:3 area as the front end shows it.
        constexpr scene::Point Stage = { 640.f, 480.f };
        constexpr std::string_view Xbox = "Xbox";

        // The movies' prompts, and the buttons and keys they are for: the controller's A, B
        // and the pad's up and down, by the console's order (interface::MenuLegends).
        // Each is found by the name CorePS2 exports it by, as some movies leave theirs
        // unnamed.
        struct PromptButton
        {
            std::string_view Path;
            std::string_view Export;
            std::int32_t Button;
            std::string_view Key;
        };

        constexpr std::array<PromptButton, 3> Prompts = { {
            { SelectPrompt, "Control_Prompt_SELECT", 8, "K:UP+DOWN" },
            { ConfirmPrompt, "Control_Prompt_CONFIRM", 0, "K:ENTER" },
            { BackPrompt, "Control_Prompt_BACK", 1, "K:ESCAPE" },
        } };
    }

    namespace
    {
        // Highlights a row's view, or takes it back, at the menus' speed, or at once with
        // animations off.
        void lightRow(widgets::Widget& row, float target)
        {
            if (auto* const view = row.component<parts::MenuRowView>())
            {
                view->Target = target;
                view->Speed = static_cast<float>(interface::MenuTiming::speed());
                if (!interface::MenuTiming::animations())
                {
                    view->Level = target;
                }
            }
        }
    }

    MenuScene::MenuScene(PageScripts& scripts, std::string movie) :
        m_Scripts(scripts)
    {
        widgets::Widget& stage = root().addChild("stage").place({ 0.5f, 0.5f }, Stage);
        m_Stage = &stage;
        m_Clip = &stage.addComponent<widgets::MovieClip>(std::move(movie));
        // The selector is the menus' part, drawn where the movie's is, and shown at once: it
        // stays out of sight until the page is prepared.
        m_Selector = &stage.add(parts::Selector());
        m_Selector->Opacity = 0.f;
        m_Clip->standIn(std::string(Selector), *m_Selector);
        // The prompts are the menus' parts, the player's buttons' glyphs in place of the
        // console's.
        // Each copy, as some pages have a set for each of their states; each by what it
        // shows, not its name.
        for (const PromptButton& prompt : Prompts)
        {
            for (std::string& path : m_Clip->findImports(Main, prompt.Export))
            {
                widgets::Widget& shown = stage.add(parts::Prompt());
                m_Clip->standIn(path, shown);
                m_Prompts.push_back({ prompt.Path, std::move(path), &shown, prompt.Button, prompt.Key });
            }
        }
        refreshPrompts();
        // Main plays out to its last frame once let go, where the front end goes on.
        if (const std::optional<std::uint32_t> count = m_Clip->frameCount(Main); count && *count > 1)
        {
            m_Clip->onFrame(std::string(Main), *count - 1, [this]
            {
                if (m_Released)
                {
                    m_Clip->stop(Main);
                    m_PlayedOut = true;
                }
            });
        }
    }

    bool MenuScene::ready() const noexcept
    {
        return m_Clip && m_Clip->loaded();
    }

    MenuScene::Button& MenuScene::addButton(std::string clip)
    {
        Button& made = m_Buttons.emplace_back();
        made.Clip = std::move(clip);
        return made;
    }

    MenuScene::Button& MenuScene::addRow(widgets::Widget& row)
    {
        Button& made = m_Buttons.emplace_back();
        made.Row = &row;
        return made;
    }

    void MenuScene::clearButtons()
    {
        m_Focus = nullptr;
        m_SelectorFrom.reset();
        m_Buttons.clear();
    }

    void MenuScene::setFocus(Button& button)
    {
        if (m_Focus)
        {
            unhighlight(*m_Focus);
        }
        m_Focus = &button;
        highlight(button);
        lockSelector();
    }

    void MenuScene::setBackNative(std::string native)
    {
        m_BackNative = std::move(native);
    }

    void MenuScene::setBackFunction(std::function<void()> function)
    {
        m_BackFunction = std::move(function);
    }

    void MenuScene::setPageBack(std::string page)
    {
        m_PageBack = std::move(page);
    }

    bool MenuScene::onXbox() const
    {
        const std::optional<PageScripts::Value> platform = m_Scripts.variable("FEPlatform");
        const auto* const name = platform ? std::get_if<std::string>(&*platform) : nullptr;
        return name && *name == Xbox;
    }

    void MenuScene::frontEndUpdate(fixes::layout::FrontEnd& frontEnd)
    {
        if (m_Released)
        {
            return;
        }
        if (!m_Prepared)
        {
            // Prepare.
            m_Prepared = true;
            m_Clip->goTo(OpenSound, PlayFrame, true);
            prepare();
            if (m_Focus && m_SelectorShown)
            {
                playSelector(parts::Selector::Appear);
            }
        }
        time();
        refreshPrompts();
        // Update: the page takes the press while the front end runs it.
        if (frontEnd.Leaving == 0)
        {
            processInput(frontEnd);
            inputTaken(frontEnd);
        }
    }

    bool MenuScene::release()
    {
        m_Released = true;
        released();
        const std::optional<std::uint32_t> frame = m_Clip->frame(Main);
        const std::optional<std::uint32_t> count = m_Clip->frameCount(Main);
        // Flash counts from 1: the front end waits where Main's frame and ten more reach
        // its count.
        if (!frame || !count || *frame + 1 + PlayOutFrames < *count)
        {
            return false;
        }
        m_ReleasedAt = *frame;
        playSelector(parts::Selector::Disappear);
        m_Clip->play(Main);
        time();
        return true;
    }

    bool MenuScene::playedOut() const
    {
        const std::optional<std::uint32_t> frame = m_Clip->frame(Main);
        // Or gone round to before where it was let go, where the front end goes on too.
        return m_PlayedOut || !frame || *frame < m_ReleasedAt;
    }

    bool MenuScene::openingPlays() const
    {
        const auto playing = [this](std::string_view path)
        {
            return m_Clip->playing(path);
        };
        return playing(Main) || playing(TextAnim);
    }

    void MenuScene::time()
    {
        if (!interface::MenuTiming::animations())
        {
            // Each frame still runs its scripts and plays its sounds.
            m_Clip->Speed = 1.f;
            for (std::uint32_t step = 0; step < interface::MenuTiming::MostSteps && (m_Released ? !playedOut() : openingPlays()); ++step)
            {
                m_Clip->step();
            }
            return;
        }
        const float speed = static_cast<float>(interface::MenuTiming::speed());
        m_Clip->Speed = !m_Released && openingPlays() ? speed + m_OpeningBoost : speed;
    }

    void MenuScene::processInput(const fixes::layout::FrontEnd& frontEnd)
    {
        m_SoundPlayed = false;
        if (!m_Focus)
        {
            return;
        }
        // The selector follows the focus's highlight as it plays.
        if (const std::optional<float> between = highlighting(); between && m_SelectorFrom)
        {
            moveSelector(*between);
        }
        else
        {
            lockSelector();
        }
        bool moved = false;
        bool confirmed = false;
        bool backed = false;
        switch (frontEnd.Input)
        {
        case MenuInput::Up:
        case MenuInput::Down:
        case MenuInput::Left:
        case MenuInput::Right: {
            const bool sideways = frontEnd.Input == MenuInput::Left || frontEnd.Input == MenuInput::Right;
            if (sideways && m_Focus->Step)
            {
                const std::function<bool(int)> step = m_Focus->Step;
                if (step(frontEnd.Input == MenuInput::Left ? -1 : 1))
                {
                    playSound(ChangeSound);
                    moved = true;
                }
                break;
            }
            Button* const to = frontEnd.Input == MenuInput::Up ? m_Focus->Up : frontEnd.Input == MenuInput::Down ? m_Focus->Down
                                                                           : frontEnd.Input == MenuInput::Left   ? m_Focus->Left
                                                                                                                 : m_Focus->Right;
            moved = to != nullptr;
            changeFocus(to);
            break;
        }
        case MenuInput::Confirm:
            confirmed = confirm(frontEnd);
            playSound(confirmed ? SelectSound : ErrorSound);
            break;
        case MenuInput::Back:
            backed = back();
            playSound(backed ? BackSound : ErrorSound);
            break;
        default:
            break;
        }
        if (moved)
        {
            flashPrompt(SelectPrompt);
        }
        if (confirmed)
        {
            flashPrompt(ConfirmPrompt);
        }
        if (backed)
        {
            flashPrompt(BackPrompt);
        }
    }

    void MenuScene::changeFocus(Button* to)
    {
        if (!to)
        {
            return;
        }
        playSound(ChangeSound);
        unhighlight(*m_Focus);
        playSelector(parts::Selector::Scan);
        m_SelectorFrom = m_Clip->position(Selector);
        m_Focus = to;
        highlight(*to);
    }

    bool MenuScene::confirm(const fixes::layout::FrontEnd& frontEnd)
    {
        const Button& button = *m_Focus;
        if (button.Press)
        {
            const std::function<bool()> press = button.Press;
            return press();
        }
        bool pressed = false;
        if (button.SelectNative.empty() && button.SelectPage.empty() && !button.SelectFunction)
        {
            // Without an action of its own, the page's back.
            if (m_BackFunction)
            {
                m_BackFunction();
                pressed = true;
            }
            if (!m_PageBack.empty())
            {
                pressed = m_Scripts.open(m_PageBack) || pressed;
            }
            return pressed;
        }
        if (!button.SelectNative.empty() && frontEnd.CallPending != 1)
        {
            pressed = m_Scripts.call(button.SelectNative);
        }
        if (!button.SelectPage.empty())
        {
            pressed = m_Scripts.open(button.SelectPage) || pressed;
        }
        if (button.SelectFunction)
        {
            const std::function<void()> function = button.SelectFunction;
            function();
            pressed = true;
        }
        return pressed;
    }

    bool MenuScene::back()
    {
        bool pressed = false;
        if (!m_Focus->BackNative.empty())
        {
            pressed = m_Scripts.call(m_Focus->BackNative);
        }
        if (!m_BackNative.empty())
        {
            pressed = m_Scripts.call(m_BackNative) || pressed;
        }
        if (m_BackFunction)
        {
            const std::function<void()> function = m_BackFunction;
            function();
            pressed = true;
        }
        if (!m_PageBack.empty())
        {
            pressed = m_Scripts.open(m_PageBack) || pressed;
        }
        return pressed;
    }

    std::optional<float> MenuScene::highlighting() const
    {
        if (m_Focus->Row)
        {
            const auto* const view = m_Focus->Row->component<parts::MenuRowView>();
            return view && view->Level < 1.f ? std::optional<float>(view->Level) : std::nullopt;
        }
        if (m_Focus->Clip.empty())
        {
            return std::nullopt;
        }
        const std::optional<std::uint32_t> frame = m_Clip->frame(m_Focus->Clip);
        const float highlighted = highlightFrame(m_Focus->Clip);
        if (!frame || static_cast<float>(*frame + 1) == highlighted || highlighted <= 0.f)
        {
            return std::nullopt;
        }
        return static_cast<float>(*frame + 1) / highlighted;
    }

    std::optional<scene::Point> MenuScene::selectorPlace(const Button& button) const
    {
        if (!button.Row)
        {
            if (button.Clip.empty())
            {
                return std::nullopt;
            }
            // The button's position in its own parent, as the class sets the selector's _x
            // and _y from the button's.
            return m_Clip->position(button.Clip);
        }
        // The row's origin, as last laid out, from the canvas into the stage and then into
        // the selector's parent.
        scene::Affine fromCanvas;
        scene::Affine fromStage;
        const std::optional<scene::Affine> parent = m_Clip->transform(Main);
        if (!parent || !m_Stage->world().invert(fromCanvas) || !parent->invert(fromStage))
        {
            return std::nullopt;
        }
        return fromStage.apply(fromCanvas.apply(button.Row->world().apply({})));
    }

    float MenuScene::highlightFrame(std::string_view clip) const
    {
        const std::optional<std::uint32_t> count = m_Clip->frameCount(clip);
        return count ? static_cast<float>(*count + 1) / 2.f : 0.f;
    }

    void MenuScene::highlight(const Button& button)
    {
        if (!button.HighlightNative.empty())
        {
            m_Scripts.call(button.HighlightNative, { button.HighlightValue });
        }
        if (button.Row)
        {
            lightRow(*button.Row, 1.f);
            return;
        }
        highlightClip(button.Clip);
    }

    void MenuScene::highlightClip(std::string_view clip)
    {
        // A button with no clip, as a page whose movie shows none has.
        if (clip.empty())
        {
            return;
        }
        const std::optional<std::uint32_t> frame = m_Clip->frame(clip);
        if (!frame)
        {
            return;
        }
        // From 1, as the class counts: back out from as far in, or in from the start.
        const float current = static_cast<float>(*frame + 1);
        const float middle = highlightFrame(clip);
        if (current > middle)
        {
            const float to = middle - (current - middle) + 1.f;
            m_Clip->goTo(clip, static_cast<std::uint32_t>(std::max(to, 1.f)) - 1, true);
        }
        else if (*frame == 0)
        {
            m_Clip->play(clip);
        }
    }

    void MenuScene::unhighlight(const Button& button)
    {
        if (button.Row)
        {
            lightRow(*button.Row, 0.f);
            return;
        }
        unhighlightClip(button.Clip);
    }

    void MenuScene::unhighlightClip(std::string_view clip)
    {
        // A button with no clip, as a page whose movie shows none has.
        if (clip.empty())
        {
            return;
        }
        const std::optional<std::uint32_t> frame = m_Clip->frame(clip);
        if (!frame)
        {
            return;
        }
        const float current = static_cast<float>(*frame + 1);
        const float middle = highlightFrame(clip);
        if (current < middle)
        {
            const float to = middle + (middle - current);
            m_Clip->goTo(clip, static_cast<std::uint32_t>(std::max(to, 1.f)) - 1, true);
        }
        else if (*frame != 0)
        {
            m_Clip->play(clip);
        }
    }

    void MenuScene::lockSelector()
    {
        // The selector takes the button's position in its own parent, as the class sets
        // its _x and _y from the button's.
        if (const std::optional<scene::Point> at = m_Focus ? selectorPlace(*m_Focus) : std::nullopt)
        {
            m_Clip->moveTo(Selector, *at);
            m_SelectorFrom = *at;
        }
    }

    void MenuScene::moveSelector(float between)
    {
        const std::optional<scene::Point> to = selectorPlace(*m_Focus);
        if (!to || !m_SelectorFrom)
        {
            return;
        }
        m_Clip->moveTo(Selector, { m_SelectorFrom->X * (1.f - between) + to->X * between, m_SelectorFrom->Y * (1.f - between) + to->Y * between });
    }

    void MenuScene::showSelector(bool shown)
    {
        m_SelectorShown = shown;
        if (m_Prepared)
        {
            playSelector(shown ? parts::Selector::Appear : parts::Selector::Disappear);
        }
    }

    void MenuScene::playSelector(std::string_view animation)
    {
        widgets::Animation* const played = m_Selector->animation(animation);
        if (!played)
        {
            return;
        }
        played->play();
        // At the menus' speed, or at once with animations off.
        played->Speed = static_cast<float>(interface::MenuTiming::speed());
        if (!interface::MenuTiming::animations())
        {
            played->seek(played->length());
            played->stop();
        }
    }

    void MenuScene::playSound(std::string_view sound)
    {
        if (m_SoundPlayed)
        {
            return;
        }
        const std::string own = m_Focus && !m_Focus->Clip.empty() ? m_Focus->Clip + "." + std::string(sound) : std::string();
        m_SoundPlayed = (!own.empty() && m_Clip->goTo(own, PlayFrame, true)) || m_Clip->goTo(sound, PlayFrame, true);
    }

    void MenuScene::playChange()
    {
        playSound(ChangeSound);
    }

    void MenuScene::flashPrompt(std::string_view prompt)
    {
        if (!interface::MenuTiming::animations())
        {
            return;
        }
        for (const ShownPrompt& shown : m_Prompts)
        {
            widgets::Animation* const flash = shown.Path == prompt ? shown.Widget->animation(parts::Prompt::Flash) : nullptr;
            if (flash)
            {
                flash->Speed = static_cast<float>(interface::MenuTiming::speed());
                flash->play();
            }
        }
    }

    void MenuScene::refreshPrompts()
    {
        interface::MenuLegends& legends = runtime().features().interface().legends();
        for (const ShownPrompt& prompt : m_Prompts)
        {
            if (auto* const caption = prompt.Widget->component<parts::PromptCaption>())
            {
                caption->Caption = m_Clip->shownText(prompt.Found).value_or(std::string());
            }
            widgets::Widget* const glyph = prompt.Widget->find(parts::Prompt::GlyphName);
            if (auto* const image = glyph ? glyph->component<parts::PromptGlyph>() : nullptr)
            {
                image->Image = legends.image(prompt.Button, prompt.Key);
            }
        }
    }
}
