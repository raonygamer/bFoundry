#include <foundry/input/pointer/MenuPointer.hpp>

#include <foundry/black/Display.hpp>
#include <foundry/input/desktop/DesktopWindow.hpp>
#include <foundry/input/keyboard/KeyboardPad.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>

#include <algorithm>
#include <array>
#include <cctype>

namespace foundry::input
{
    namespace
    {

        /// Compares a front-end page prefix without regard to case.
        ///
        /// @param page Current page name.
        /// @param prefix Known page family.
        /// @return True when the full prefix matches.
        bool StartsWith(std::string_view page, std::string_view prefix)
        {
            return page.size() >= prefix.size() && std::ranges::equal(page.substr(0, prefix.size()), prefix, [](unsigned char a, unsigned char b)
            {
                return std::tolower(a) == std::tolower(b);
            });
        }

        /// Distinguishes menus from films.
        ///
        /// @note BLACK uses FMVPlayer, BootSequence, IntroCredits and BlackIntroSequence page families for
        ///       playback.
        /// @param page Front-end page name.
        /// @return False for an empty name or a playback page.
        bool IsInteractive(std::string_view page)
        {
            constexpr std::string_view Films[] = { "FMVPlayer", "BootSequence", "IntroCredits", "BlackIntroSequence" };
            return !page.empty() && std::ranges::none_of(Films, [page](std::string_view film)
            {
                return StartsWith(page, film);
            });
        }

        /// Checks whether the menu can receive pointer commands.
        ///
        /// @param frontEnd Current front-end state.
        /// @return True if accepting input and not leaving.
        bool AcceptsInput(const black::FrontEnd& frontEnd)
        {
            return frontEnd.TakesInput() && frontEnd.Leaving == 0;
        }

        /// Maps normalized picture coordinates onto the page, accounting for the widescreen inset.
        ///
        /// @param frontEnd Page supplying the stage scales.
        /// @param x Horizontal coordinate converted in place.
        /// @param y Vertical coordinate converted in place.
        /// @return False with coordinates unchanged for missing or invalid display dimensions or stage scales.
        bool ToStage(const black::FrontEnd& frontEnd, float& x, float& y)
        {
            const black::Display* display = black::Display::Get();
            if (!display || display->Width <= 0 || display->Height <= 0 || !(frontEnd.StageScaleX > 0.f && frontEnd.StageScaleY > 0.f))
            {
                return false;
            }
            const float scaleX = frontEnd.StageScaleX / static_cast<float>(display->Width);
            const float scaleY = frontEnd.StageScaleY / static_cast<float>(display->Height);
            x = x / scaleX - (display->Wide != 0 ? ui::ClipGeometry::GetStageInset() : 0.f);
            y /= scaleY;
            return true;
        }
    }

    MenuPointer::MenuPointer(DesktopWindow& desktopWindow, KeyboardPad& keyboardPad) :
        window(desktopWindow),
        pad(keyboardPad)
    {
    }

    bool MenuPointer::Install(ui::FrontEndUpdate& frontEnd)
    {
        return frontEnd.Add("the menus' pointer", [this](black::FrontEnd& page)
        {
            Update(page);
        });
    }

    void MenuPointer::Update(black::FrontEnd& frontEnd)
    {
        // While the runtime's scenes take the input, the window stays in menu mode for their
        // pointer, which the scene stack also asks for at the frame's end: the two never
        // disagree, which would hide and show the cursor each frame.
        const bool suspendedNow = suspended && suspended();
        const bool menu = IsInteractive(frontEnd.GetPage());
        window.SetMenu(menu || suspendedNow);
        const std::int32_t wheel = window.TakeWheel();
        bool buttonDown = false;
        const std::optional<std::array<float, 2>> pointer = menu && !suspendedNow ? window.Visible(buttonDown) : std::nullopt;
        const bool click = buttonDown && !down;
        down = buttonDown;
        if (pointer && frontEnd.WaitingForStart != 0 && click)
        {
            pad.TapConfirm();
        }
        if (!pointer || frontEnd.WaitingForStart != 0 || !AcceptsInput(frontEnd))
        {
            navigation.Reset();
            return;
        }
        float x = (*pointer)[0];
        float y = (*pointer)[1];
        if (!ToStage(frontEnd, x, y))
        {
            navigation.Reset();
            return;
        }
        if (const black::MenuInput command = navigation.Update(geometry, x, y, buttonDown, click, wheel, frontEnd.Input != black::MenuInput::None); command != black::MenuInput::None)
        {
            frontEnd.Input = command;
        }
    }
}
