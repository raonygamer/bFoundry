#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/apt/Script.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/GSymbol.hpp>

#include <cstdint>
#include <string_view>

namespace blackout::ui
{
    // The front end's menus, as their movie's ActionScript keeps them: the movie in level
    // 4, whose MyMenu object holds the focused button, and the buttons, linked up and down
    // through buttonUp and buttonDown, each with the clip it highlights in movieClip. On the
    // title's thread, from the front end's update.
    class BLACKOUT_API MenuScript
    {
    public:
        explicit MenuScript(const GSymbolTable& symbols);

        apt::Script& script() noexcept
        {
            return m_Script;
        }

        // _level4, the menus' movie, or null.
        static GPointer<apt::CIH> root() noexcept;

        // object.name, or null; object a value, or a clip.
        static GPointer<apt::Value> member(GPointer<apt::Value> object, std::string_view name);

        static GPointer<apt::Value> member(GPointer<apt::CIH> clip, std::string_view name)
        {
            return member(clip.as<apt::Value>(), name);
        }

        // A clip that is a member of object, or null.
        static GPointer<apt::CIH> clip(GPointer<apt::Value> object, std::string_view name);

        // _level4.MyMenu.
        static GPointer<apt::Value> menu() noexcept;
        // The focused button.
        static GPointer<apt::Value> focus() noexcept;

        // The clip named name in parent, made where there is none by duplicating the clip at
        // source, a path from level 0, at depth; stopped, so that its timeline does not
        // undo what the runtime sets. Null where it cannot be made.
        GPointer<apt::CIH> copyClip(GPointer<apt::CIH> parent, std::string_view source, std::string_view name, std::int32_t depth);

        // Makes clip a button as model is: with model's highlight, highlighting clip.
        bool makeButton(GPointer<apt::CIH> clip, GPointer<apt::Value> model);

        // Links above and below as neighbours.
        void link(GPointer<apt::Value> above, GPointer<apt::Value> below);

        // Moves the focus to button, as MyMenu.SetFocusButton does.
        bool setFocus(GPointer<apt::Value> button);

        // MyMenu's sounds.
        void playChange();
        void playError();
        void playBack();

        // Runs the actions queued by what the runtime has done, such as the frame actions
        // of clips it has duplicated, so that they are set up before they are used.
        void runActions();

    private:
        // void (method, result, count, values...), cdecl, the target's path in EAX.
        using CallWithValue = void(GPointer<const char>, GPointer<char>, std::int32_t, GPointer<apt::Value>);
        // void (pool), stdcall.
        using RunActions = void(GPointer<apt::AnimationPool>);

        apt::Script m_Script;
        apt::NameTable m_Texts;
        GFunction<CallWithValue> m_CallWithValue;
        GFunction<RunActions> m_RunActions;
    };
}
