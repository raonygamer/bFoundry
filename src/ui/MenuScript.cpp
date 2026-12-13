#include <foundry/ui/MenuScript.hpp>

#include <foundry/black/Black.hpp>

namespace foundry::ui
{
    namespace
    {
        /// ActionScript object that handles focus and menu sounds on level 4.
        constexpr std::string_view MenuPath = "_level4.MyMenu";
    }

    GPointer<apt::CIH> MenuScript::GetRoot() noexcept
    {
        const GPointer<apt::AnimationPool> pool = apt::AnimationPool::GetCurrent();
        return pool && apt::AnimationPool::IsReady() ? pool->Level(apt::AnimationPool::MenuLevel) : nullptr;
    }

    GPointer<apt::Value> MenuScript::Member(GPointer<apt::Value> object, std::string_view name)
    {
        const GPointer<apt::Value> found = apt::Script::Member(object, name);
        return found && found->GetType() != apt::ValueType::Undefined ? found : nullptr;
    }

    GPointer<apt::CIH> MenuScript::Clip(GPointer<apt::Value> object, std::string_view name)
    {
        const GPointer<apt::Value> found = Member(object, name);
        return found && found->IsCharacter() ? found.As<apt::CIH>() : nullptr;
    }

    GPointer<apt::Value> MenuScript::GetMenu() noexcept
    {
        return Member(GetRoot(), "MyMenu");
    }

    GPointer<apt::Value> MenuScript::Focus() noexcept
    {
        return Member(GetMenu(), "mFocusButton");
    }

    GPointer<apt::CIH> MenuScript::CopyClip(GPointer<apt::CIH> parent, std::string_view source, std::string_view name, std::int32_t depth)
    {
        GPointer<apt::CIH> copy = Clip(parent.As<apt::Value>(), name);
        if (!copy)
        {
            copy = script.DuplicateClip(parent, source, name, depth);
        }
        const GPointer<apt::SpriteInst> sprite = copy ? copy->GetSprite() : nullptr;
        if (!sprite)
        {
            return nullptr;
        }
        sprite->Bits &= ~apt::SpriteInst::PlayingFlag;
        return copy;
    }

    bool MenuScript::MakeButton(GPointer<apt::CIH> clip, GPointer<apt::Value> model)
    {
        const GPointer<apt::Value> frame = Member(model, "HighlightFrame");
        const GPointer<apt::Value> highlight = Member(model, "HighLight");
        const GPointer<apt::Value> unhighlight = Member(model, "UnHighLight");
        const GPointer<apt::Value> button = clip.As<apt::Value>();
        return frame && highlight && unhighlight && script.SetMember(button, "movieClip", button) && script.SetMember(button, "HighlightFrame", frame) && script.SetMember(button, "HighLight", highlight) && script.SetMember(button, "UnHighLight", unhighlight);
    }

    void MenuScript::Link(GPointer<apt::Value> above, GPointer<apt::Value> below)
    {
        if (above && below)
        {
            script.SetMember(above, "buttonDown", below);
            script.SetMember(below, "buttonUp", above);
        }
    }

    bool MenuScript::SetFocus(GPointer<apt::Value> button)
    {
        const GPointer<const char> path = apt::NameTable::Text(texts.Intern(MenuPath));
        const GPointer<const char> method = apt::NameTable::Text(texts.Intern("SetFocusButton"));
        if (!black::AptCallFunctionWithValues || !button || !path || !method)
        {
            return false;
        }
        // Variadic: one value after the count.
        black::AptCallFunctionWithValues(path, method, nullptr, 1, button);
        return true;
    }

    void MenuScript::PlayChange()
    {
        script.Call(MenuPath, "PlayChangeSound");
    }

    void MenuScript::PlayBack()
    {
        script.Call(MenuPath, "PlayBackSound");
    }

    void MenuScript::PlayError()
    {
        script.Call(MenuPath, "PlayErrorSound");
    }

    void MenuScript::RunActions()
    {
        if (const GPointer<apt::AnimationPool> pool = apt::AnimationPool::GetCurrent(); pool && apt::AnimationPool::RunActions)
        {
            apt::AnimationPool::RunActions(pool);
        }
    }
}
