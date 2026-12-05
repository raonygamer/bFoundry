#include "input/pointer/MenuPointer.hpp"

#include "Runner.hpp"
#include "game/CodeSearch.hpp"
#include "game/CodeSite.hpp"
#include "input/desktop/DesktopWindow.hpp"
#include "input/keyboard/KeyboardPad.hpp"
#include "interface/HUDLayout.hpp"

#include <blackout/HookGroup.hpp>

#include <algorithm>
#include <array>
#include <cctype>

namespace blackout::input
{
    namespace
    {
        namespace layout = fixes::layout;

        // The front end's update (0x124330), with the front end in EBP, right after it has
        // read the frame's press (call 0x118B70) and before it runs the page: cmp dword
        // [ebp+0x3884], 1; push ebx; jne.
        constexpr game::CodeSite PageInput = { 0x00124374, "83 BD 84 38 00 00 01 53 0F 85" };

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

    MenuPointer::MenuPointer(const GSymbolTable& symbols, DesktopWindow& window, KeyboardPad& pad) :
        m_Window(window),
        m_Pad(pad),
        m_Geometry(symbols)
    {
    }

    bool MenuPointer::install(HookGroup& hooks)
    {
        constexpr std::array sites = { PageInput };
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the menus' pointer", sites))
        {
            return false;
        }
        hooks.hookInstruction(PageInput.Address, [this](bjit::InstructionContext& context)
        {
            update(*bjit::toPointer<layout::FrontEnd>(context.registerValue(bjit::Register::EBP)));
        });
        return true;
    }

    void MenuPointer::update(layout::FrontEnd& frontEnd)
    {
        const bool menu = interactive(frontEnd.page());
        m_Window.setMenu(menu);
        const std::int32_t wheel = m_Window.takeWheel();
        bool down = false;
        const std::optional<std::array<float, 2>> pointer = menu ? m_Window.visible(down) : std::nullopt;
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
