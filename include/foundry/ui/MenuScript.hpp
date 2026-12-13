#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/apt/Script.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::ui
{
    // The front end's menus, as their movie's ActionScript keeps them: the movie in level
    // 4, whose MyMenu object holds the focused button, and the buttons, linked up and down
    // through buttonUp and buttonDown, each with the clip it highlights in movieClip. On the
    // title's thread, from the front end's update.
    class FOUNDRY_API MenuScript
    {
    public:
        MenuScript() = default;

        apt::Script& GetScript() noexcept
        {
            return script;
        }

        // _level4, the menus' movie, or null.
        static GPointer<apt::CIH> GetRoot() noexcept;

        // object.name, or null; object a value, or a clip.
        static GPointer<apt::Value> Member(GPointer<apt::Value> object, std::string_view name);

        static GPointer<apt::Value> Member(GPointer<apt::CIH> clip, std::string_view name)
        {
            return Member(clip.As<apt::Value>(), name);
        }

        // A clip that is a member of object, or null.
        static GPointer<apt::CIH> Clip(GPointer<apt::Value> object, std::string_view name);

        // _level4.MyMenu.
        static GPointer<apt::Value> GetMenu() noexcept;
        // The focused button.
        static GPointer<apt::Value> Focus() noexcept;

        // The clip named name in parent, made where there is none by duplicating the clip at
        // source, a path from level 0, at depth; stopped, so that its timeline does not
        // undo what the runtime sets. Null where it cannot be made.
        GPointer<apt::CIH> CopyClip(GPointer<apt::CIH> parent, std::string_view source, std::string_view name, std::int32_t depth);

        // Makes clip a button as model is: with model's highlight, highlighting clip.
        bool MakeButton(GPointer<apt::CIH> clip, GPointer<apt::Value> model);

        // Links above and below as neighbours.
        void Link(GPointer<apt::Value> above, GPointer<apt::Value> below);

        // Moves the focus to button, as MyMenu.SetFocusButton does.
        bool SetFocus(GPointer<apt::Value> button);

        // MyMenu's sounds.
        void PlayChange();
        void PlayError();
        void PlayBack();

        // Runs the actions queued by what the runtime has done, such as the frame actions
        // of clips it has duplicated, so that they are set up before they are used.
        void RunActions();

    private:
        apt::Script script;
        apt::NameTable texts;
    };
}
