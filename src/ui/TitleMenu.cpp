#include "ui/TitleMenu.hpp"

#include "game/CodeSearch.hpp"
#include "game/CodeSite.hpp"
#include "ui/TextBindings.hpp"

#include <brunner/Presentation.hpp>

#include <bjit/Memory.hpp>

#include <array>
#include <iterator>

namespace blackout::ui
{
    namespace
    {
        namespace layout = fixes::layout;

        // The front end's update (0x124330), with the front end in EBP, right after it has
        // read the frame's press (call 0x118B70) and before it runs the page: cmp dword
        // [ebp+0x3884], 1; push ebx; jne.
        constexpr game::CodeSite PageInput = { 0x00124374, "83 BD 84 38 00 00 01 53 0F 85" };
        // Sets one of ConfirmWarning's texts, with the text binding in EAX and the text in
        // EBX, as SetupConfirmWarning (0x11A660) does: push esi; xor edx, edx; test ebx, ebx.
        constexpr game::CodeSite SetConfirmText = { 0x0011A4A0, "56 33 D2 85 DB 57 8B F8 8B CB 74" };
        // The menus' sounds, by number, the first argument: mov eax, [0x2D0D60]; mov edx,
        // [esp+4].
        constexpr game::CodeSite PlaySound = { 0x0011A610, "A1 ? ? ? ? 8B 54 24 04 8B 88 C8 D3 00 00" };

        // ConfirmWarning's title and body, which SetupConfirmWarning sets (0x11A6A3,
        // 0x11A6BA).
        constexpr game::Address TitleText = { 0x002EC600 };
        constexpr game::Address BodyText = { 0x002EC8F8 };
        // The game's string table, which StringTable::lookup is called on (0x11A695).
        constexpr game::Address Strings = { 0x002D45D8 };
        // FE_QUIT, "quit", and "are you sure you want to quit?".
        constexpr std::uint32_t QuitTitle = 0x4A8272D7;
        constexpr std::uint32_t QuitBody = 0x50756353;

        constexpr std::string_view ConfirmPage = "ConfirmWarning";
        constexpr std::string_view QuitName = "QuitButton";
        // Above the movie's own clips.
        constexpr std::int32_t QuitDepth = 100;
        // Under the last row, by the rows' pitch.
        constexpr float RowPitch = 25.f;
    }

    const TitleMenu::Page TitleMenu::Pages[2] = {
        { "blacktitlemenu", "operatorprofile_text", "_level4.Main.TextAnim.operatorprofile_text", "continueButton", "profileButton" },
        { "blacktitlemenu2", "options_text", "_level4.Main.TextAnim.options_text", "startButton", "optionsButton" },
    };

    TitleMenu::TitleMenu(bjit::Recompiler& recompiler, const GSymbolTable& symbols, brunner::Presentation* presentation) :
        m_Presentation(presentation),
        m_Script(symbols),
        m_Lookup(symbols.function<GPointer<const char>(std::uint32_t)>("StringTable::lookup")),
        m_Hooks(recompiler)
    {
        constexpr std::array sites = { PageInput, SetConfirmText, PlaySound };
        if (!m_Presentation || !m_Lookup || !game::present(game::CodeSearch(recompiler), "the title menu's QUIT", sites))
        {
            return;
        }
        m_Hooks.hookInstruction(PageInput.Address, [this](bjit::InstructionContext& context)
        {
            update(*bjit::toPointer<layout::FrontEnd>(context.registerValue(bjit::Register::EBP)));
        });
        m_Hooks.hookInstruction(PlaySound.Address, [this](bjit::InstructionContext& context)
        {
            const bjit::Address argument = context.registerValue(bjit::Register::ESP) + 4;
            bjit::store(argument, sound(bjit::load<std::uint32_t>(argument)));
        });
    }

    void TitleMenu::update(layout::FrontEnd& frontEnd)
    {
        if (frontEnd.PageState != layout::FrontEnd::RunningPage || !MenuScript::root())
        {
            return;
        }
        const std::string_view page = frontEnd.page();
        if (m_Return && !apt::sameName(page, ConfirmPage) && !apt::sameName(page, m_Return->Name))
        {
            m_Return = nullptr;
        }
        if (m_Return && apt::sameName(page, ConfirmPage))
        {
            if (confirm(frontEnd))
            {
                frontEnd.Input = layout::MenuInput::None;
                m_Presentation->requestExit();
            }
            return;
        }
        for (const Page& title : Pages)
        {
            if (!apt::sameName(page, title.Name))
            {
                continue;
            }
            addQuit(title);
            // The texts as the request goes out, before ConfirmWarning's movie shows them.
            if (apt::sameName(frontEnd.requested(), ConfirmPage) && !m_Return)
            {
                setText(TitleText, QuitTitle);
                setText(BodyText, QuitBody);
                m_Return = &title;
                m_Routed = false;
            }
        }
    }

    void TitleMenu::addQuit(const Page& page)
    {
        const GPointer<apt::CIH> main = MenuScript::clip(MenuScript::root().as<apt::Value>(), "Main");
        const GPointer<apt::CIH> holder = MenuScript::clip(main.as<apt::Value>(), "TextAnim");
        const GPointer<apt::CIH> anchor = MenuScript::clip(holder.as<apt::Value>(), page.LastClip);
        if (!anchor)
        {
            return;
        }
        GPointer<apt::CIH> quit = MenuScript::clip(holder.as<apt::Value>(), QuitName);
        // The ring is joined last, so that a page still being made is tried again.
        if (!quit || !MenuScript::member(quit.as<apt::Value>(), "buttonDown"))
        {
            const GPointer<apt::Value> first = MenuScript::member(MenuScript::root(), page.FirstButton);
            const GPointer<apt::Value> last = MenuScript::member(MenuScript::root(), page.LastButton);
            quit = first && last ? m_Script.copyClip(holder, page.SourceClip, QuitName, QuitDepth) : nullptr;
            const GPointer<apt::CIH> field = quit ? TextBindings::field(quit, "") : nullptr;
            if (!field || !m_Script.script().setMember(field.as<apt::Value>(), "variable", "$FE_QUIT"))
            {
                return;
            }
            m_Script.runActions();
            if (!m_Script.makeButton(quit, first) || !m_Script.script().setMember(quit.as<apt::Value>(), "actionSelectPage", ConfirmPage))
            {
                return;
            }
            m_Script.link(last, quit.as<apt::Value>());
            m_Script.link(quit.as<apt::Value>(), first);
            if (const GPointer<apt::Value> menu = MenuScript::menu())
            {
                m_Script.script().setMember(menu, "mstrPageBack", ConfirmPage);
            }
        }
        quit->Matrix.X = anchor->Matrix.X;
        quit->Matrix.Y = anchor->Matrix.Y + RowPitch;
        quit->CXForm = anchor->CXForm;
    }

    bool TitleMenu::confirm(layout::FrontEnd& frontEnd)
    {
        const GPointer<apt::Value> menu = MenuScript::menu();
        const GPointer<apt::Value> no = MenuScript::member(MenuScript::root(), "noButton");
        if (menu && no && !m_Routed)
        {
            m_Routed = m_Script.script().setMember(no, "actionSelectPage", m_Return->Name) && m_Script.script().setMember(menu, "mstrPageBack", m_Return->Name);
        }
        if (!frontEnd.takesInput() || frontEnd.Input != layout::MenuInput::Confirm || !frontEnd.requested().empty() || frontEnd.Leaving != 0)
        {
            return false;
        }
        const GPointer<apt::Value> yes = MenuScript::member(MenuScript::root(), "yesButton");
        return yes && MenuScript::focus() == yes;
    }

    void TitleMenu::setText(bjit::Address binding, std::uint32_t id)
    {
        const GPointer<const char> text = m_Lookup.withRegisters({ { bjit::Register::ECX, bjit::load<bjit::Address>(Strings) } }, id);
        const GFunction<void()> set(SetConfirmText.Address);
        set.withRegisters({ { bjit::Register::EAX, binding }, { bjit::Register::EBX, text.address() } });
    }

    std::uint32_t TitleMenu::sound(std::uint32_t id) const noexcept
    {
        const layout::FrontEnd* const frontEnd = layout::FrontEnd::current();
        if (!m_Return || !frontEnd || !apt::sameName(frontEnd->page(), ConfirmPage))
        {
            return id;
        }
        // Its six, in the pause menu's numbering from 1.
        constexpr std::uint32_t FrontEndSounds[] = { 8, 6, 7, 10, 5, 4 };
        return id >= 1 && id <= std::size(FrontEndSounds) ? FrontEndSounds[id - 1] : id;
    }
}
