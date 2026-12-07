#include <foundry/input/pointer/MenuPointer.hpp>

#include <foundry/input/desktop/DesktopWindow.hpp>
#include <foundry/input/keyboard/KeyboardPad.hpp>
#include <foundry/interface/HUDLayout.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>

#include <algorithm>
#include <array>
#include <cctype>

namespace foundry::input
{
    namespace
    {
        namespace layout = fixes::layout;

        bool startsWith(std::string_view page, std::string_view prefix)
        {
            return page.size() >= prefix.size() && std::ranges::equal(page.substr(0, prefix.size()), prefix, [](unsigned char a, unsigned char b)
            {
                return std::tolower(a) == std::tolower(b);
            });
        }

        // Whether the page is a menu, rather than a film the front end plays.
        bool interactive(std::string_view page)
        {
            constexpr std::string_view Films[] = { "FMVPlayer", "BootSequence", "IntroCredits", "BlackIntroSequence" };
            return !page.empty() && std::ranges::none_of(Films, [page](std::string_view film)
            {
                return startsWith(page, film);
            });
        }

        bool acceptsInput(const layout::FrontEnd& frontEnd)
        {
            return frontEnd.takesInput() && frontEnd.Leaving == 0;
        }

        // The pointer, from 0 to 1 over the picture, on the page's stage.
        bool toStage(const layout::FrontEnd& frontEnd, float& x, float& y)
        {
            const interface::layout::Display* display = interface::layout::Display::current();
            if (!display || display->Width <= 0 || display->Height <= 0 || !(frontEnd.StageScaleX > 0.f && frontEnd.StageScaleY > 0.f))
            {
                return false;
            }
            const float scaleX = frontEnd.StageScaleX / static_cast<float>(display->Width);
            const float scaleY = frontEnd.StageScaleY / static_cast<float>(display->Height);
            x = x / scaleX - (display->Wide != 0 ? ui::ClipGeometry::stageInset() : 0.f);
            y /= scaleY;
            return true;
        }
    }

    MenuPointer::MenuPointer(DesktopWindow& window, KeyboardPad& pad) :
        m_Window(window),
        m_Pad(pad)
    {
    }

    bool MenuPointer::install(ui::FrontEndUpdate& frontEnd)
    {
        return frontEnd.add("the menus' pointer", [this](fixes::layout::FrontEnd& page)
        {
            update(page);
        });
    }

    void MenuPointer::update(layout::FrontEnd& frontEnd)
    {
        // While the runtime's scenes take the input, the window stays in menu mode for their
        // pointer, which the scene stack also asks for at the frame's end: the two never
        // disagree, which would hide and show the cursor each frame.
        const bool suspended = m_Suspended && m_Suspended();
        const bool menu = interactive(frontEnd.page());
        m_Window.setMenu(menu || suspended);
        const std::int32_t wheel = m_Window.takeWheel();
        bool down = false;
        const std::optional<std::array<float, 2>> pointer = menu && !suspended ? m_Window.visible(down) : std::nullopt;
        const bool click = down && !m_Down;
        m_Down = down;
        if (pointer && frontEnd.WaitingForStart != 0 && click)
        {
            m_Pad.tapConfirm();
        }
        if (!pointer || frontEnd.WaitingForStart != 0 || !acceptsInput(frontEnd))
        {
            m_Navigation.reset();
            return;
        }
        float x = (*pointer)[0];
        float y = (*pointer)[1];
        if (!toStage(frontEnd, x, y))
        {
            m_Navigation.reset();
            return;
        }
        if (const layout::MenuInput command = m_Navigation.update(m_Geometry, x, y, down, click, wheel, frontEnd.Input != layout::MenuInput::None); command != layout::MenuInput::None)
        {
            frontEnd.Input = command;
        }
    }
}
