#pragma once

#include <blackout/Export.hpp>

#include <blackout/ui/mods/BrowserView.hpp>
#include <blackout/ui/mods/ModCatalog.hpp>
#include <blackout/ui/options/FullscreenScenes.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace brunner
{
    class Presentation;
}

namespace blackout::i18n
{
    class Internationalization;
}

namespace blackout::mods
{
    class ModImports;
    class ModManager;
}

namespace blackout::ui::mods
{
    // The MODS page, a full-screen scene over the options page: the installed mods, each
    // turned on or off with T, or the controller's Y, or with a press on its commands; the
    // focused one's details; packages imported with I, or X, through the system's file
    // dialog; and, where a change waits for the next run, the game restarted with R, or
    // Black, each after a dialog. On the title's thread.
    class BLACKOUT_API ModBrowser final : public options::FullscreenScene
    {
    public:
        // manager and imports must outlive the browser; presentation restarts the game,
        // none where it cannot.
        ModBrowser(i18n::Internationalization& texts, blackout::mods::ModManager& manager, blackout::mods::ModImports& imports, brunner::Presentation* presentation);

        // The keys, buttons and glyphs of its commands, none where there are no controls;
        // before the title runs, outliving the browser.
        void setControls(options::SceneControls* controls) noexcept
        {
            m_Controls = controls;
        }

        bool build(const options::SceneMovie& movie, MenuScript& script) override;
        bool input(MenuScript& script, fixes::layout::MenuInput input) override;
        void layout(const animation::MenuFrame& frame, options::SceneRows& rows) override;

    private:
        enum class Dialog : std::uint8_t
        {
            None,
            Import,
            Restart
        };

        void refresh();
        void focus(std::size_t index);
        bool navigate(MenuScript& script, fixes::layout::MenuInput input, std::size_t slot, bool quick);
        bool confirm(MenuScript& script, fixes::layout::MenuInput input, GPointer<apt::Value> focused);
        void render();
        // Shows label in field, with button's glyph, or key's while the keyboard is used,
        // beside it where there is a label.
        void legend(BrowserView::Field field, std::string_view label, std::string_view key, std::int32_t button);
        bool restart();

        blackout::mods::ModManager& m_Manager;
        blackout::mods::ModImports& m_Imports;
        brunner::Presentation* m_Presentation;
        options::SceneControls* m_Controls = nullptr;
        BrowserView m_View;
        ModCatalog m_Catalog;
        Dialog m_Dialog = Dialog::None;
        // Whether the commands of the focused mod have the focus, not the list.
        bool m_Actions = false;
        bool m_Pending = false;
        bool m_Refresh = false;
        // Whether a confirm that closed a dialog is still to be let go.
        bool m_ConfirmRelease = false;
        // Toggle's, import's and restart's keys, held on the last frame.
        std::array<bool, 3> m_Held{};
        std::size_t m_Top = 0;
        std::size_t m_Index = 0;
        std::size_t m_ActionSlot = 0;
        std::size_t m_Scroll = 0;
        std::size_t m_PreviewPage = 0;
        std::uint64_t m_Revision = 0;
        std::vector<std::string> m_Lines;
        std::vector<std::string> m_Preview;
        std::string m_Message;
        // The fields whose glyphs show.
        std::vector<GPointer<apt::CIH>> m_Glyphs;
    };
}
