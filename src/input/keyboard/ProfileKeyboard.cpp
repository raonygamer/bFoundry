#include "ProfileKeyboard.hpp"
#include <algorithm>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <string>

namespace input
{
    ProfileKeyboard ProfileKeyboard::s_Instance;

    void ProfileKeyboard::type(const blackout::MenuScript& page)
    {
        auto menu = *retail::MenuRequest::Current;
        if (!menu || menu->CallPending || page.Leaving || page.RequestedPage)
            return;
        char16_t unit;
        if (!m_Input->read(unit))
            return;
        constexpr std::string_view level = "_level4";
        switch (unit)
        {
        case u'\b':
            m_Script.call(level, "BackSpace");
            return;
        case u' ':
            m_Script.call(level, "DoSpace");
            return;
        case u'\r':
            m_Script.call(level, "DONE");
            return;
        default:
            break;
        }

        constexpr std::string_view keys = "abcdefghijklmnopqrstuvwxyz0123456789()&_^%\\/@#[]$;:'\"<>?!-*+={},.";
        if (unit >= u'A' && unit <= u'Z')
            unit += u'a' - u'A';
        if (unit > 127 || !keys.contains(static_cast<char>(unit)))
            return;

        const auto length = ui::MovieScript::integer(page.member(page.Root, "stringMaxLength"));
        const auto caret = ui::MovieScript::integer(page.member(page.Root, "stringIndex"));
        std::string name(ui::MovieScript::text(page.member(page.Root, "FINALRESULTSTRING")));
        if (!length || *length <= 0 || !caret || name.size() >= static_cast<std::size_t>(*length))
            return;
        name.insert(std::min<std::size_t>(std::max(0, *caret), name.size()), 1, static_cast<char>(unit));
        if (m_Script.setString("_level4.FINALRESULTSTRING", name) && m_Script.call(level, "CursorForward"))
        {
            // UpdateString sends the new caret as well as the name in one retail frontend request.
            menu->CallPending = 0;
            m_Script.call(level, "UpdateString");
        }
    }

    bool ProfileKeyboard::start(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::TextInput> input(api, blackout::TextInputService);
        if (!input)
            return true; // Older hosts process physical typing themselves.
        s_Instance.m_Input = &*input;
        static constexpr blackout::MenuPage s_Page{ [](const blackout::MenuScript& page)
        {
            s_Instance.type(page);
            return false;
        }, nullptr };
        return api.publishService("menu.page.2.virtualkeyboard", &s_Page);
    }

    void ProfileKeyboard::update(const blackout::EventInfo& event)
    {
        if (event.Type != blackout::Event::Frame || !s_Instance.m_Input)
            return;
        const auto menu = *retail::MenuRequest::Current;
        s_Instance.m_Input->capture(event.Focused && menu && menu->running("VirtualKeyboard"));
    }

    void ProfileKeyboard::stop()
    {
        if (s_Instance.m_Input)
            s_Instance.m_Input->capture(false);
        s_Instance.m_Input = nullptr;
        s_Instance.m_Script.release();
    }
}
