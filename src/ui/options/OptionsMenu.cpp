#include "ui/options/OptionsMenu.hpp"

#include "Runner.hpp"
#include "game/CodeSearch.hpp"
#include "game/CodeSite.hpp"
#include "ui/options/OptionCatalog.hpp"
#include "ui/options/OptionLayout.hpp"

#include <blackout/Logger.hpp>

#include <array>

namespace blackout::ui::options
{
    namespace
    {
        namespace layout = fixes::layout;

        // The front end's update (0x124330), with the front end in EBP, right after it has
        // read the frame's press (call 0x118B70) and before it runs the page: cmp dword
        // [ebp+0x3884], 1; push ebx; jne.
        constexpr game::CodeSite s_PageInput = { 0x00124374, "83 BD 84 38 00 00 01 53 0F 85" };
    }

    OptionsMenu::OptionsMenu(bjit::Recompiler& recompiler, const GSymbolTable& symbols, OptionCatalog& catalog, const animation::SelectorLayout& selector) :
        m_Catalog(catalog),
        m_Selector(selector),
        m_Script(symbols),
        m_Hooks(recompiler)
    {
        if (m_Catalog.pages().empty())
        {
            return;
        }
        constexpr std::array sites = { s_PageInput };
        if (!game::present(game::CodeSearch(recompiler), "the options menus", sites) || !m_Texts.hook(m_Hooks, symbols))
        {
            return;
        }
        m_Hooks.hookInstruction(s_PageInput.Address, [this](bjit::InstructionContext& context)
        {
            update(*bjit::toPointer<layout::FrontEnd>(context.registerValue(bjit::Register::EBP)));
        });
    }

    void OptionsMenu::open(std::size_t page, const OptionLayout& layout)
    {
        m_Page = page;
        m_Layout = &layout;
        m_Entered = false;
        m_List.reset();
    }

    void OptionsMenu::close()
    {
        if (m_Page && *m_Page < m_Catalog.pages().size())
        {
            if (const auto& closed = m_Catalog.pages()[*m_Page].Closed)
            {
                closed();
            }
        }
        m_Page.reset();
        m_Layout = nullptr;
        m_Entered = false;
        m_List.reset();
    }

    void OptionsMenu::update(layout::FrontEnd& frontEnd)
    {
        if (frontEnd.PageState != layout::FrontEnd::RunningPage || !MenuScript::root())
        {
            return;
        }
        const layout::MenuInput input = frontEnd.takesInput() ? frontEnd.Input : layout::MenuInput::None;
        const std::string_view page = frontEnd.page();
        const std::string_view requested = frontEnd.requested();
        const bool moving = frontEnd.Leaving != 0 || !requested.empty();
        if (m_Page && !apt::sameName(page, m_Layout->Page))
        {
            close();
        }
        if (m_Page)
        {
            if (moving)
            {
                // Out of the page once it has shown; until then, the game page reloads for
                // it.
                if (m_Entered || (!requested.empty() && !apt::sameName(requested, m_Layout->Page)))
                {
                    close();
                }
                return;
            }
            m_Entered = true;
            // A page of one row has nowhere to move: the movie would play the selector out
            // and back in to the same row.
            if ((input == layout::MenuInput::Up || input == layout::MenuInput::Down) && m_Catalog.pages()[*m_Page].Rows.size() < 2)
            {
                frontEnd.Input = layout::MenuInput::None;
            }
            if (!m_List.update(m_Script, m_Texts, m_Catalog.pages()[*m_Page], *m_Layout, m_Selector, input))
            {
                // Back to the game page as it was.
                const std::string_view gamePage = m_Layout->Page;
                close();
                frontEnd.open(gamePage);
            }
            return;
        }
        const OptionLayout* const shown = OptionLayout::find(page);
        if (!shown || moving)
        {
            return;
        }
        if (const std::optional<std::size_t> pressed = m_Root.update(m_Script, m_Texts, m_Catalog, *shown, input))
        {
            open(*pressed, *shown);
        }
    }
}
