#pragma once
#include <blackout/MenuPage.hpp>

namespace blackout
{
    struct MenuButton
    {
        const char *Name, *Depth, *Label, *TargetPage;
        float RowOffset;
    };

    // Native clip names refer to the current scene. The holder owns the anchor and its duplicate.
    struct ButtonRing
    {
        std::uint32_t Holder;
        const char *Anchor, *AnchorPath, *FirstButton, *LastButton;
    };

    enum class ButtonState
    {
        Unavailable,
        Created,
        Present
    };

    struct MenuControls
    {
        ButtonState (*AppendButton)(const MenuScript&, const ButtonRing&, const MenuButton&);

        ButtonState appendButton(const MenuScript& script, const ButtonRing& ring, const MenuButton& button) const
        {
            return AppendButton(script, ring, button);
        }
    };

    inline constexpr char MenuControlsService[] = "blackout-ui.controls.1";
}
