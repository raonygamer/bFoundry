#include <blackout/input/keyboard/ProfileKeyboard.hpp>

#include <blackout/apt/AptValue.hpp>
#include <blackout/input/desktop/DesktopWindow.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/MenuScript.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <string>

namespace blackout::input
{
    namespace
    {
        namespace layout = fixes::layout;

        constexpr std::string_view KeyboardPage = "VirtualKeyboard";
        // The keyboard's movie, whose functions its keys call.
        constexpr std::string_view Level = "_level4";
        // The characters the keyboard's keys type.
        constexpr std::string_view Keys = "abcdefghijklmnopqrstuvwxyz0123456789()&_^%\\/@#[]$;:'\"<>?!-*+={},.";

        bool running(const layout::FrontEnd& frontEnd)
        {
            return frontEnd.PageState == layout::FrontEnd::RunningPage && frontEnd.Leaving == 0 && frontEnd.page() == KeyboardPage;
        }

        std::optional<std::int32_t> integer(GPointer<apt::Value> value)
        {
            const std::optional<double> number = apt::number(value);
            return number ? std::optional(static_cast<std::int32_t>(*number)) : std::nullopt;
        }
    }

    ProfileKeyboard::ProfileKeyboard(const GSymbolTable& symbols, DesktopWindow& window) :
        m_Window(window),
        m_Script(symbols)
    {
    }

    bool ProfileKeyboard::install(ui::FrontEndUpdate& frontEnd)
    {
        return frontEnd.add("typing the profile's name", [this](fixes::layout::FrontEnd& page)
        {
            update(page);
        });
    }

    void ProfileKeyboard::update(layout::FrontEnd& frontEnd)
    {
        const bool typing = running(frontEnd) && ui::MenuScript::root();
        m_Window.setTextEntry(typing);
        if (!typing || frontEnd.CallPending != 0 || !frontEnd.requested().empty())
        {
            return;
        }
        if (const std::optional<char32_t> character = m_Window.takeText())
        {
            type(frontEnd, *character);
        }
    }

    void ProfileKeyboard::type(layout::FrontEnd& frontEnd, char32_t character)
    {
        switch (character)
        {
        case U'\b':
            m_Script.call(Level, "BackSpace");
            return;
        case U' ':
            m_Script.call(Level, "DoSpace");
            return;
        case U'\r':
            m_Script.call(Level, "DONE");
            return;
        default:
            break;
        }
        if (character >= U'A' && character <= U'Z')
        {
            character += U'a' - U'A';
        }
        if (character > 127 || !Keys.contains(static_cast<char>(character)))
        {
            return;
        }
        const GPointer<apt::CIH> root = ui::MenuScript::root();
        const std::optional<std::int32_t> length = integer(ui::MenuScript::member(root, "stringMaxLength"));
        const std::optional<std::int32_t> caret = integer(ui::MenuScript::member(root, "stringIndex"));
        std::string name(apt::text(ui::MenuScript::member(root, "FINALRESULTSTRING")));
        if (!length || *length <= 0 || !caret || name.size() >= static_cast<std::size_t>(*length))
        {
            return;
        }
        name.insert(std::min<std::size_t>(static_cast<std::size_t>(std::max(0, *caret)), name.size()), 1, static_cast<char>(character));
        if (m_Script.setVariable("_level4.FINALRESULTSTRING", name) && m_Script.call(Level, "CursorForward"))
        {
            // UpdateString sends the name and its new caret to the front end in one call,
            // which CursorForward has just made.
            frontEnd.CallPending = 0;
            m_Script.call(Level, "UpdateString");
        }
    }
}
