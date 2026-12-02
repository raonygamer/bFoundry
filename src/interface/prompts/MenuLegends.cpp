#include "MenuLegends.hpp"
#include "ButtonPrompts.hpp"
#include "ControllerArtwork.hpp"
#include "InlinePrompts.hpp"
#include "MenuArtwork.hpp"
#include "ui/flash/MoviePlayer.hpp"
#include "ui/menu/FullscreenScenes.hpp"
#include <blackout/FlashClip.hpp>
#include <blackout/MovieDecorations.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstring>
#include <string>

namespace presentation
{
    namespace
    {
        using namespace blackout::movie;
        const blackout::PointerInput* s_Pointer{};

        const char* textVariable(ClipHandle clip, unsigned depth)
        {
            unsigned remaining = 256;
            for (auto child = firstChild(clip); child && remaining--; child = child->Next)
            {
                if (clipType(child) == TextFieldType)
                {
                    blackout::GPointer<const TextFieldData> data(child->Data.address());
                    if (data && data->Variable)
                        return data->Variable->Text;
                }
                if (depth)
                    if (auto variable = textVariable(child, depth - 1))
                        return variable;
            }
            return nullptr;
        }

        int action(ClipHandle group, ClipHandle text)
        {
            std::string id = group->Name ? group->Name->Text : "";
            if (auto variable = textVariable(text, 4))
                id += variable;
            return ButtonPrompts::legend(id.c_str());
        }

        void place(ClipHandle root, bool keyboard, unsigned depth)
        {
            unsigned remaining = 4096;
            for (auto group = firstChild(root); group && remaining; group = group->Next)
            {
                --remaining;
                ClipHandle icon, text;
                for (auto part = firstChild(group); part && remaining; part = part->Next)
                {
                    --remaining;
                    const auto type = clipType(part);
                    if (!part->Name || type < FirstClipType || type > MovieType)
                        continue;
                    if (_stricmp(part->Name->Text, "Button") == 0)
                        icon = part;
                    else if (_stricmp(part->Name->Text, "Text") == 0)
                        text = part;
                }

                if (!icon && text && action(group, text) == 8)
                {
                    if (MenuArtwork::place(text.address(), ControllerArtwork::legend(8, "K:UP+DOWN", keyboard)))
                    {
                        unsigned budget = 4096;
                        for (auto part = firstChild(group); part && budget--; part = part->Next)
                            if (blackout::movie::depth(part) < blackout::movie::depth(text) && !named(part))
                                showClip(part, false);
                    }
                    continue;
                }
                if (!icon || !text)
                {
                    if (depth)
                        place(group, keyboard, depth - 1);
                    continue;
                }
                const int custom = ui::FullscreenScenes::legend(group.address());
                const int button = custom >= 0 ? custom : action(group, text);
                if (button < 0)
                    continue;
                const char* key = button == 8 ? "K:UP+DOWN" : button == 1 ? (custom == 1 ? "K:BACKSPACE" : "K:ESCAPE")
                                                                          : "K:ENTER";
                if (MenuArtwork::place(text.address(), ControllerArtwork::legend(button, key, keyboard)))
                    showClip(icon, false);
            }
        }
    }

    void MenuLegends::decorate(std::uint32_t address)
    {
        const ClipHandle root(address);
        const bool keyboard = s_Pointer->keyboardActive();
        InlinePrompts::update(keyboard);
        MenuArtwork::clear();
        place(root, keyboard, 8);
    }

    bool MenuLegends::start(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::PointerInput> pointer(api, blackout::PointerInputService);
        if (!pointer)
            return false;
        s_Pointer = &*pointer;
        static constexpr blackout::MovieDecorations s_Service{ [](X86Context&, std::uint32_t root)
        {
            decorate(root);
        } };
        return api.publishService(blackout::MovieDecorationsService, &s_Service);
    }

    void MenuLegends::update()
    {
        decorate(ui::MoviePlayer::level(4).address());
    }
}
