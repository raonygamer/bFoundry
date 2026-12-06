#include <foundry/ui/menus/PressStartScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie, in FEMain.bin.
        constexpr std::string_view MovieName = "pressstart";
        // Its clips, by their instance names.
        constexpr std::string_view Main = "Main";
        constexpr std::string_view Selector = "Main.ButtonSelector";
        constexpr std::string_view Button = "Main.PressStart";
        constexpr std::string_view OpenSound = "SNDOpen";
        constexpr std::string_view SelectSound = "SNDSelect";
        constexpr std::string_view CloseSound = "SNDClose";
        // Main's frames whose scripts do more than its timeline: the end of the opening,
        // where it stops, and the first of the closing, which Release plays on to.
        constexpr std::uint32_t Opened = 124;
        constexpr std::uint32_t Closing = 125;
        // The selector's frame its closing starts at (gotoAndPlay(11)).
        constexpr std::uint32_t SelectorClosing = 10;
        // A sound sprite's frame its sound starts at (gotoAndPlay(2)).
        constexpr std::uint32_t SoundFrame = 1;
        // What PagePrepare asks of the front end: its second film, looped, and the attract
        // mode.
        constexpr std::int32_t Film = 2;
        // The movie's stage, centred in the 4:3 area as the front end shows it.
        constexpr scene::Point Stage = { 640.f, 480.f };
        constexpr std::string_view Xbox = "Xbox";
    }

    PressStartScene::PressStartScene(PageScripts& scripts) :
        m_Scripts(scripts)
    {
        widgets::Widget& stage = root().addChild("stage").place({ 0.5f, 0.5f }, Stage);
        m_Clip = &stage.addComponent<widgets::MovieClip>(std::string(MovieName));
        m_Clip->onFrame(std::string(Main), Opened, [this]
        {
            opened();
        });
        m_Clip->onFrame(std::string(Main), Closing, [this]
        {
            m_Clip->goTo(Selector, SelectorClosing, true);
            m_Clip->goTo(CloseSound, SoundFrame, true);
        });
        if (const std::optional<std::uint32_t> count = m_Clip->frameCount(Main); count && *count > Closing)
        {
            m_Clip->onFrame(std::string(Main), *count - 1, [this]
            {
                m_Clip->stop(Main);
                m_PlayedOut = true;
            });
        }
    }

    bool PressStartScene::ready() const noexcept
    {
        return m_Clip && m_Clip->loaded();
    }

    void PressStartScene::opened()
    {
        m_Clip->play(Selector);
        const std::optional<PageScripts::Value> platform = m_Scripts.variable("FEPlatform");
        const auto* const name = platform ? std::get_if<std::string>(&*platform) : nullptr;
        if (name && *name == Xbox)
        {
            m_Native = "StartBootCheckProfile";
        }
        else
        {
            m_Page = "IntroCredits";
        }
        if (!m_Scripts.call("ListenForPlayer", { "0" }))
        {
            Logger::warn("ui: PressStart: ListenForPlayer not registered");
        }
        m_Clip->stop(Main);
    }

    void PressStartScene::frontEndUpdate(fixes::layout::FrontEnd& frontEnd)
    {
        if (m_Released)
        {
            return;
        }
        if (!m_Prepared)
        {
            // Prepare and PagePrepare.
            m_Prepared = true;
            m_Clip->goTo(OpenSound, SoundFrame, true);
            m_Scripts.setVariable("FECurrentFmv", Film);
            m_Scripts.setVariable("FELoopFmv", 1);
            m_Scripts.setVariable("FEAllowAttractMode", 1);
        }
        // The menu keeps the selector on its button (LockSelectorPos).
        if (const std::optional<scene::Point> at = m_Clip->position(Button))
        {
            m_Clip->moveTo(Selector, *at);
        }
        // The page takes input while the front end runs it (FERelease 0).
        const std::optional<PageScripts::Value> release = m_Scripts.variable("FERelease");
        const auto* const released = release ? std::get_if<std::int32_t>(&*release) : nullptr;
        if (frontEnd.Input == fixes::layout::MenuInput::Confirm && (!released || *released == 0))
        {
            confirm(frontEnd);
        }
    }

    void PressStartScene::confirm(const fixes::layout::FrontEnd& frontEnd)
    {
        bool pressed = false;
        if (!m_Native.empty() && frontEnd.CallPending != 1)
        {
            pressed = m_Scripts.call(m_Native);
        }
        if (!m_Page.empty())
        {
            pressed = m_Scripts.open(m_Page) || pressed;
        }
        // Without an action, the error sound, which this page lacks.
        if (pressed)
        {
            m_Clip->goTo(SelectSound, SoundFrame, true);
        }
    }

    bool PressStartScene::release()
    {
        m_Released = true;
        // Release plays Main on from where its opening stopped, into its closing.
        return m_Clip->frame(Main) == Opened && m_Clip->play(Main);
    }

    bool PressStartScene::playedOut() const
    {
        return m_PlayedOut || !m_Clip->has(Main);
    }
}
