#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/Component.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <functional>

namespace foundry::ui::widgets
{
    // Makes the widget focusable and pressable: the menu actions move the scene's focus
    // between selectable widgets, Confirm or a click selects the focused one, and the
    // pointer focuses the one it is over.
    class FOUNDRY_API Selectable : public Component
    {
    public:
        using Handler = std::function<void(Widget&)>;

        Handler OnSelect;
        Handler OnFocus;
        Handler OnBlur;
        // Where each direction moves the focus, where set, rather than to the nearest.
        WidgetRef Up;
        WidgetRef Down;
        WidgetRef Left;
        WidgetRef Right;
    };
}
