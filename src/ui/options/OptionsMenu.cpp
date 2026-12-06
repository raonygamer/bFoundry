#include <blackout/ui/options/OptionsMenu.hpp>

#include <blackout/Runner.hpp>
#include <blackout/fixes/WorldLayout.hpp>
#include <blackout/i18n/Internationalization.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>
#include <blackout/ui/options/OptionLayout.hpp>
#include <blackout/ui/options/SharedPages.hpp>

#include <blackout/Logger.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace blackout::ui::options
{
    namespace
    {
        namespace layout = fixes::layout;

        // The title menu's setup pages the runtime's pages take over, and those pages.
        struct Takeover
        {
            const OptionLayout* Layout;
            std::string_view Page;
        };

        // The pause menu's pages, as the front end names them.
        constexpr std::string_view PausePrefix = "Pause";

        constexpr std::array<Takeover, 2> Takeovers = { { { &OptionLayout::Picture, pages::Display.ID }, { &OptionLayout::Sound, pages::Sound.ID } } };

        bool takesOver(const OptionLayout* shown) noexcept
        {
            return std::ranges::contains(Takeovers, shown, &Takeover::Layout);
        }

        // The rows page shows over layout's game page, the game's own among them.
        std::size_t rowCount(const OptionPage& page, const OptionLayout& layout) noexcept
        {
            const std::size_t stock = layout.KeepsStock ? layout.StockCount : page.StockFrom == &layout ? page.StockRows.size()
                                                                                                        : 0;
            return page.Rows.size() + stock;
        }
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
        m_Preview.close();
        // The rows stay placed as the page plays out; the next page shown resets them.
    }

    void OptionsMenu::layOut(const animation::MenuFrame& frame)
    {
        if (m_Scenes.active())
        {
            return;
        }
        m_List.follow();
        m_Root.follow();
        if (m_Page && m_Layout)
        {
            m_Preview.bind(frame, m_Layout->BackdropDepth, m_List.holder(), m_List.values());
        }
    }

    bool OptionsMenu::previews() const
    {
        // DISPLAY, GRAPHICS and the pages under them.
        const OptionPage* const display = m_Catalog.find(pages::Display.ID);
        const OptionPage* const graphics = m_Catalog.find(pages::Graphics.ID);
        const auto previewing = [display, graphics](const OptionPage* page)
        {
            return page && (page == display || page == graphics);
        };
        return previewing(m_Page) || std::ranges::any_of(m_Parents, [&previewing](const Parent& parent)
        {
            return previewing(parent.Page);
        });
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
        // The pause menu, once a page of it shows, until the game leaves its world.
        const layout::Game* const game = layout::Game::get();
        const std::string_view shown = frontEnd.page();
        m_Paused = !shown.empty() && game && !game->inFrontEnd() && (m_Paused || apt::sameName(shown.substr(0, PausePrefix.size()), PausePrefix));
        m_Preview.setWorldBehind(m_Paused);
        if (frontEnd.PageState != layout::FrontEnd::RunningPage || !MenuScript::root())
        {
            return;
        }
        const layout::MenuInput input = frontEnd.takesInput() ? frontEnd.Input : layout::MenuInput::None;
        if (m_Scenes.active())
        {
            const FullscreenScenes::Result result = m_Scenes.tick(frontEnd, m_Script, input);
            if (result == FullscreenScenes::Result::Consume)
            {
                frontEnd.Input = layout::MenuInput::None;
            }
            if (result != FullscreenScenes::Result::Pass)
            {
                return;
            }
        }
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
        for (const Takeover& takeover : Takeovers)
        {
            if (!apt::sameName(page, takeover.Layout->Page))
            {
                continue;
            }
            // The game's own page, given way to the runtime's, whose Back goes where the
            // page's own does: PICTURE SETUP's brightness row, or SOUND SETUP's rows
            // followed by the runtime's.
            OptionPage* const shown = m_Declined == takeover.Layout ? nullptr : m_Catalog.find(takeover.Page);
            if (shown && !shown->Rows.empty())
            {
                open(*shown, *takeover.Layout, OptionLayout::Title.Page, {}, std::exchange(m_TakeoverFocus, 0));
            }
            return;
        }
        m_Declined = nullptr;
        if (m_ReturnFocus && apt::sameName(page, m_BackPage))
        {
            returnFocus();
        }
        if (const OptionLayout* const shown = OptionLayout::find(page))
        {
            if (OptionPage* const pressed = m_Root.update(m_Script, m_Texts, m_Captions, m_Catalog, *shown, input))
            {
                if (pressed->Scene)
                {
                    // The entry's press loads the page again, for the scene.
                    m_Scenes.open(*pressed->Scene, *shown);
                    return;
                }
                if (pressed->Rows.empty())
                {
                    // A page listed without rows, as MOD SETTINGS without mods, does not open.
                    m_Script.playError();
                    frontEnd.Input = layout::MenuInput::None;
                    return;
                }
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
        // Asked for the page being opened as soon as it is chosen, so that the window stays
        // while one of its pages gives way to another.
        m_Preview.request(previews());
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
        if ((input == layout::MenuInput::Up || input == layout::MenuInput::Down) && rowCount(*m_Page, *m_Layout) < 2)
        {
            frontEnd.Input = layout::MenuInput::None;
        }
        const std::string_view backPage = m_Parents.empty() ? m_BackPage : m_Layout->Page;
        const OptionList::Result result = m_List.update(m_Script, m_Texts, m_Captions, *m_Page, *m_Layout, m_Selector, backPage, input);
        if (!result.Shown && takesOver(m_Layout) && m_Parents.empty())
        {
            // The game's page stays its own.
            const OptionLayout* const declined = m_Layout;
            close();
            m_Declined = declined;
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
        OptionPage* opened = result.Opened;
        if (m_FooterControls)
        {
            const OptionFooter::Outcome outcome = m_Footer.update(m_Script, m_Texts, m_Captions, *m_Page, result.Details, *m_FooterControls);
            if (outcome == OptionFooter::Outcome::Ran)
            {
                frontEnd.Input = layout::MenuInput::None;
                return;
            }
            if (outcome == OptionFooter::Outcome::Details)
            {
                // No row was pressed: the game page reloads for it here, as a link's press
                // reloads it.
                frontEnd.Input = layout::MenuInput::None;
                m_Script.playChange();
                frontEnd.open(m_Layout->Links ? m_Layout->Links->Page : m_Layout->Page);
                opened = result.Details;
            }
        }
        if (opened)
        {
            if (m_Page->Closed)
            {
                m_Page->Closed();
            }
            if (m_Layout->Links)
            {
                // Over the game page its links show over, whose Back returns here, to the
                // row.
                m_TakeoverFocus = m_List.focused();
                open(*opened, *m_Layout->Links, m_Layout->Page, {});
                return;
            }
            m_Parents.push_back({ m_Page, m_List.focused() });
            show(*opened, 0);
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
