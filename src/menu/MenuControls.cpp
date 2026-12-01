#include "MenuControls.hpp"
#include "game/Flash.hpp"
#include <algorithm>
#include <blackout/FlashClip.hpp>

namespace ui
{
    using namespace blackout::movie;
    blackout::ButtonState MenuControls::appendButton(const blackout::MenuScript& script, const blackout::ButtonRing& ring, const blackout::MenuButton& button)
    {
        using enum blackout::ButtonState;
        if (!ring.Holder)
            return Unavailable;
        blackout::GPointer<Clip> anchor(script.member(ring.Holder, ring.Anchor));
        if (!anchor)
            return Unavailable;
        blackout::GPointer<Clip> clip(script.member(ring.Holder, button.Name));
        if (!clip && (script.Leaving || script.RequestedPage))
            return Unavailable;

        // The navigation ring is committed last so initialization may be retried
        // if the authored button or its text field is still being constructed.
        const bool initialize = !clip || !script.member(clip.address(), "buttonDown");
        if (initialize)
        {
            const auto first = script.member(script.Root, ring.FirstButton);
            const auto last = script.member(script.Root, ring.LastButton);
            if (!first || !last || script.Leaving || script.RequestedPage)
                return Unavailable;
            if (!clip)
                clip = blackout::GPointer<Clip>(script.duplicateClip(ring.Holder, ring.AnchorPath, button.Name, button.Depth));
            if (!clip || !clip->Data || clip->Data.address() == flash::s_NoData)
                return Unavailable;
            clip->Data->Flags &= ~flash::s_DataPlaying;
            auto field = script.findTextField(clip.address());
            if (!field || !script.setString(field, "variable", button.Label))
                return Unavailable;
            script.runActions();
            if (!script.makeButton(clip.address(), first) || !script.setString(clip.address(), "actionSelectPage", button.TargetPage))
                return Unavailable;
            script.link(last, clip.address());
            script.link(clip.address(), first);
        }
        clip->Transform.X = anchor->Transform.X;
        clip->Transform.Y = anchor->Transform.Y + button.RowOffset;
        std::copy_n(anchor->Colours, std::size(anchor->Colours), clip->Colours);
        return initialize ? Created : Present;
    }

    bool MenuControls::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::MenuControls s_Controls{ appendButton };
        return blackout::bindGuestMemory(api) && api.publishService(blackout::MenuControlsService, &s_Controls);
    }
}
