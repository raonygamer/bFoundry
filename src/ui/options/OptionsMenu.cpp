#include <blackout/ui/options/OptionsMenu.hpp>

#include <blackout/Runner.hpp>
#include <blackout/i18n/Internationalization.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>
#include <blackout/ui/options/OptionLayout.hpp>
#include <blackout/ui/options/SharedPages.hpp>

#include <blackout/Logger.hpp>

#include <array>
#include <utility>

namespace blackout::ui::options
{
    namespace
    {
        namespace layout = fixes::layout;
    }

    OptionsMenu::OptionsMenu(const GSymbolTable& symbols, FrontEndUpdate& frontEnd, i18n::Internationalization& texts, OptionCatalog& catalog, const animation::SelectorLayout& selector) :
        m_Catalog(catalog),
        m_Selector(selector),
        m_Captions(texts.captions()),
        m_Texts(texts.gameText()),
        m_Script(symbols)
    {
        if (m_Catalog.empty() || !texts.gameText().hooked())
        {
            return;
        }
        frontEnd.add("the options menus", [this](layout::FrontEnd& page)
        {
            update(page);
        });
    }

    void OptionsMenu::open(OptionPage& page, const OptionLayout& layout, std::string_view backPage, std::string_view backButton, std::size_t focus)
    {
        m_Layout = &layout;
        m_Parents.clear();
        m_BackPage = backPage;
        m_BackButton = backButton;
        m_ReturnFocus = false;
        show(page, focus);
    }

    void OptionsMenu::show(OptionPage& page, std::size_t focus)
    {
        m_Page = &page;
        m_Entered = false;
        m_List.reset(focus);
        if (page.Opened)
        {
            page.Opened();
        }
    }

    void OptionsMenu::close()
    {
        if (m_Page && m_Page->Closed)
        {
            m_Page->Closed();
        }
        m_Page = nullptr;
        m_Layout = nullptr;
        m_Parents.clear();
        m_Entered = false;
        m_List.reset();
    }

    void OptionsMenu::returnFocus()
    {
        const GPointer<apt::CIH> root = MenuScript::root();
        GPointer<apt::Value> button = MenuScript::member(root, m_BackButton);
        if (!button)
        {
            const GPointer<apt::CIH> main = MenuScript::clip(root.as<apt::Value>(), "Main");
            button = MenuScript::member(MenuScript::clip(main.as<apt::Value>(), "TextAnim"), m_BackButton);
        }
        // Once the page has made it a button again.
        if (button && MenuScript::member(button, "buttonDown"))
        {
            m_Script.setFocus(button);
            m_ReturnFocus = false;
        }
    }

    void OptionsMenu::update(layout::FrontEnd& frontEnd)
    {
        if (frontEnd.PageState != layout::FrontEnd::RunningPage || !MenuScript::root())
        {
            return;
        }
        const layout::MenuInput input = frontEnd.takesInput() ? frontEnd.Input : layout::MenuInput::None;
        const std::string_view page = frontEnd.page();
        const bool moving = frontEnd.Leaving != 0 || !frontEnd.requested().empty();
        if (m_Page && !apt::sameName(page, m_Layout->Page))
        {
            // On the way to the page, from the one it was opened on, until it has shown.
            if (m_Entered || !apt::sameName(page, m_BackPage))
            {
                close();
            }
        }
        if (m_Page && apt::sameName(page, m_Layout->Page))
        {
            updatePage(frontEnd, input);
            return;
        }
        if (m_Page || moving)
        {
            return;
        }
        if (apt::sameName(page, OptionLayout::Picture.Page))
        {
            // The game's own page, its brightness row given way to the runtime's PICTURE
            // SETUP, whose Back goes where the page's own does.
            OptionPage* const picture = m_PictureDeclined ? nullptr : m_Catalog.find(pages::Display.ID);
            if (picture && !picture->Rows.empty())
            {
                open(*picture, OptionLayout::Picture, OptionLayout::Title.Page, {}, std::exchange(m_PictureFocus, 0));
            }
            return;
        }
        m_PictureDeclined = false;
        if (m_ReturnFocus && apt::sameName(page, m_BackPage))
        {
            returnFocus();
        }
        if (const OptionLayout* const shown = OptionLayout::find(page))
        {
            if (OptionPage* const pressed = m_Root.update(m_Script, m_Texts, m_Captions, m_Catalog, *shown, input))
            {
                open(*pressed, *shown, shown->Page, {});
            }
            return;
        }
        if (OptionPage* const setup = m_Catalog.controlSetup(); setup && apt::sameName(page, ControlSetup::Page))
        {
            if (const std::optional<std::size_t> pressed = m_Setup.update(m_Script, m_Texts, m_Captions, *setup, input))
            {
                if (OptionPage* const linked = setup->Rows[*pressed].linked())
                {
                    // The row's press goes to the title's options page, which the page shows
                    // over.
                    open(*linked, OptionLayout::Title, ControlSetup::Page, ControlSetup::buttonName(*pressed));
                }
            }
        }
    }

    void OptionsMenu::updatePage(layout::FrontEnd& frontEnd, layout::MenuInput input)
    {
        const std::string_view requested = frontEnd.requested();
        if (frontEnd.Leaving != 0 || !requested.empty())
        {
            // Out of the page once it has shown; until then, the game page reloads for it.
            if (m_Entered || (!requested.empty() && !apt::sameName(requested, m_Layout->Page)))
            {
                close();
            }
            return;
        }
        m_Entered = true;
        // A page of one row has nowhere to move: the movie would play the selector out and
        // back in to the same row.
        if ((input == layout::MenuInput::Up || input == layout::MenuInput::Down) && m_Page->Rows.size() < 2)
        {
            frontEnd.Input = layout::MenuInput::None;
        }
        const std::string_view backPage = m_Parents.empty() ? m_BackPage : m_Layout->Page;
        const OptionList::Result result = m_List.update(m_Script, m_Texts, m_Captions, *m_Page, *m_Layout, m_Selector, backPage, input);
        if (!result.Shown && m_Layout == &OptionLayout::Picture && m_Parents.empty())
        {
            // The game's PICTURE SETUP stays its own.
            close();
            m_PictureDeclined = true;
            return;
        }
        if (!result.Shown)
        {
            // Back to the game page it was opened from.
            const std::string_view gamePage = m_BackPage;
            close();
            frontEnd.open(gamePage);
            return;
        }
        if (result.Taken)
        {
            frontEnd.Input = layout::MenuInput::None;
            return;
        }
        if (m_FooterControls && m_Footer.update(m_Script, m_Texts, m_Captions, *m_Page, *m_FooterControls))
        {
            frontEnd.Input = layout::MenuInput::None;
            return;
        }
        if (result.Opened)
        {
            if (m_Page->Closed)
            {
                m_Page->Closed();
            }
            if (m_Layout->Links)
            {
                // Over the game page its links show over, whose Back returns here, to the
                // row.
                m_PictureFocus = m_List.focused();
                open(*result.Opened, *m_Layout->Links, m_Layout->Page, {});
                return;
            }
            m_Parents.push_back({ m_Page, m_List.focused() });
            show(*result.Opened, 0);
            return;
        }
        if (input != layout::MenuInput::Back)
        {
            return;
        }
        if (m_Parents.empty())
        {
            // Out to the game page, whose button the page was opened from takes the focus.
            m_ReturnFocus = !m_BackButton.empty();
            return;
        }
        // The game page reloads, for the page this one was opened from.
        if (m_Page->Closed)
        {
            m_Page->Closed();
        }
        const Parent parent = m_Parents.back();
        m_Parents.pop_back();
        show(*parent.Page, parent.Focus);
    }
}
