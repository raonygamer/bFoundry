#include <blackout/ui/MenuScript.hpp>

#include <blackout/Logger.hpp>

namespace blackout::ui
{
    namespace
    {
        constexpr std::string_view MenuPath = "_level4.MyMenu";

        template <typename Signature>
        GFunction<Signature> named(const GSymbolTable& symbols, std::string_view alias)
        {
            const GFunction<Signature> function = symbols.function<Signature>(alias);
            if (!function)
            {
                Logger::warn("the options menus need {}, which is not named", alias);
            }
            return function;
        }
    }

    MenuScript::MenuScript(const GSymbolTable& symbols) :
        m_Script(symbols),
        m_CallWithValue(named<CallWithValue>(symbols, "AptCallFunctionWithValues")),
        m_RunActions(named<RunActions>(symbols, "AptAnimationPoolData::runActions"))
    {
    }

    GPointer<apt::CIH> MenuScript::root() noexcept
    {
        const GPointer<apt::AnimationPool> pool = apt::AnimationPool::current();
        return pool && apt::AnimationPool::ready() ? pool->level(apt::AnimationPool::MenuLevel) : nullptr;
    }

    GPointer<apt::Value> MenuScript::member(GPointer<apt::Value> object, std::string_view name)
    {
        const GPointer<apt::Value> found = apt::Script::member(object, name);
        return found && found->type() != apt::ValueType::Undefined ? found : nullptr;
    }

    GPointer<apt::CIH> MenuScript::clip(GPointer<apt::Value> object, std::string_view name)
    {
        const GPointer<apt::Value> found = member(object, name);
        return found && found->isCharacter() ? found.as<apt::CIH>() : nullptr;
    }

    GPointer<apt::Value> MenuScript::menu() noexcept
    {
        return member(root(), "MyMenu");
    }

    GPointer<apt::Value> MenuScript::focus() noexcept
    {
        return member(menu(), "mFocusButton");
    }

    GPointer<apt::CIH> MenuScript::copyClip(GPointer<apt::CIH> parent, std::string_view source, std::string_view name, std::int32_t depth)
    {
        GPointer<apt::CIH> copy = clip(parent.as<apt::Value>(), name);
        if (!copy)
        {
            copy = m_Script.duplicateClip(parent, source, name, depth);
        }
        const GPointer<apt::SpriteInst> sprite = copy ? copy->sprite() : nullptr;
        if (!sprite)
        {
            return nullptr;
        }
        sprite->Bits &= ~apt::SpriteInst::PlayingFlag;
        return copy;
    }

    bool MenuScript::makeButton(GPointer<apt::CIH> clip, GPointer<apt::Value> model)
    {
        const GPointer<apt::Value> frame = member(model, "HighlightFrame");
        const GPointer<apt::Value> highlight = member(model, "HighLight");
        const GPointer<apt::Value> unhighlight = member(model, "UnHighLight");
        const GPointer<apt::Value> button = clip.as<apt::Value>();
        return frame && highlight && unhighlight && m_Script.setMember(button, "movieClip", button) && m_Script.setMember(button, "HighlightFrame", frame) && m_Script.setMember(button, "HighLight", highlight) && m_Script.setMember(button, "UnHighLight", unhighlight);
    }

    void MenuScript::link(GPointer<apt::Value> above, GPointer<apt::Value> below)
    {
        if (above && below)
        {
            m_Script.setMember(above, "buttonDown", below);
            m_Script.setMember(below, "buttonUp", above);
        }
    }

    bool MenuScript::setFocus(GPointer<apt::Value> button)
    {
        const GPointer<const char> path = apt::NameTable::text(m_Texts.intern(MenuPath));
        const GPointer<const char> method = apt::NameTable::text(m_Texts.intern("SetFocusButton"));
        if (!m_CallWithValue || !button || !path || !method)
        {
            return false;
        }
        m_CallWithValue.withRegisters({ { bjit::Register::EAX, path.address() } }, method, nullptr, 1, button);
        return true;
    }

    void MenuScript::playChange()
    {
        m_Script.call(MenuPath, "PlayChangeSound");
    }

    void MenuScript::playBack()
    {
        m_Script.call(MenuPath, "PlayBackSound");
    }

    void MenuScript::playError()
    {
        m_Script.call(MenuPath, "PlayErrorSound");
    }

    void MenuScript::runActions()
    {
        if (const GPointer<apt::AnimationPool> pool = apt::AnimationPool::current(); pool && m_RunActions)
        {
            m_RunActions(pool);
        }
    }
}
