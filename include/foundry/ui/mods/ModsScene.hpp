#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/mods/ModCatalog.hpp>
#include <foundry/ui/widgets/WidgetScene.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace runner
{
    class Presentation;
}

namespace foundry::i18n
{
    class Captions;
}

namespace foundry::mods
{
    class ModImports;
    class ModManager;
}

namespace foundry::ui::options
{
    class OptionControls;
}

namespace foundry::ui::mods
{
    // The MODS page, laid out over the options menu as Blackout Legacy laid it: the installed
    // mods, each turned on or off with T, or the controller's Y, or with a press on its
    // commands; the focused one's details beside the list; packages imported with I, or X,
    // through the system's file dialog; and, where a change waits for the next run, the game
    // restarted with R, or Black, each after a dialog. It fades in over the menu, which it
    // takes the input from, and Back fades it out. Built of the menus' parts (MenuRowView,
    // PromptGlyph, Selector). See docs/native-menus.md. On the title's thread.
    class FOUNDRY_API ModsScene : public widgets::WidgetScene
    {
    public:
        static constexpr std::size_t MaxRows = 8;
        static constexpr std::size_t DetailCount = 10;

        // captions, manager, imports, presentation and controls outlive the scene;
        // presentation restarts the game, none where it cannot; controls press and show the
        // commands, none where there are none; changed plays the menu's change sound.
        ModsScene(const i18n::Captions& captions, foundry::mods::ModManager& manager, foundry::mods::ModImports& imports, runner::Presentation* presentation, const options::OptionControls* controls, std::function<void()> changed);

    protected:
        void build(widgets::Widget& root) override;
        void step(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        enum class Dialog : std::uint8_t
        {
            None,
            Import,
            Restart
        };

        // The texts beside the list: its title, the details' lines, the commands' legends,
        // the lines for the player and the dialogs' buttons.
        enum Field : std::size_t
        {
            Title,
            // The first of DetailCount detail lines.
            Detail,
            Toggle = Detail + DetailCount,
            Confirm,
            Back,
            Select,
            Import,
            Warning,
            Message,
            Restart,
            Cancel,
            Accept,
            FieldCount
        };

        // What has the focus: the row at its slot, or a field that takes presses.
        enum class Focus : std::uint8_t
        {
            Row,
            Toggle,
            Cancel,
            Accept
        };

        // A press of the menus', from the scene's input.
        enum class Press : std::uint8_t
        {
            None,
            Up,
            Down,
            Left,
            Right,
            Confirm,
            Back
        };

        void refresh();
        void select(std::size_t index);
        bool navigate(Press press, bool quick);
        void confirm(Press press);
        bool restart();
        // Leaves, fading out.
        void leave();
        void moveFocus(Focus focus);
        void render();
        // Shows label in field, with button's glyph, or key's while the keyboard is used,
        // beside it where there is a label.
        void legend(Field field, std::string_view label, std::string_view key, std::int32_t button);
        void text(Field field, std::string_view value, bool localized = false);
        // Places the texts, the selector and the backdrop for the canvas's width.
        void place();
        widgets::Widget* focused() const noexcept;

        const i18n::Captions& m_Captions;
        foundry::mods::ModManager& m_Manager;
        foundry::mods::ModImports& m_Imports;
        runner::Presentation* m_Presentation;
        const options::OptionControls* m_Controls;
        std::function<void()> m_Changed;
        ModCatalog m_Catalog;

        widgets::Widget* m_Backdrop = nullptr;
        widgets::Widget* m_Stage = nullptr;
        widgets::Widget* m_Selector = nullptr;
        std::array<widgets::Widget*, MaxRows> m_Names{};
        std::array<widgets::Widget*, MaxRows> m_States{};
        std::array<widgets::Widget*, FieldCount> m_Fields{};
        widgets::Widget* m_Lit = nullptr;

        Dialog m_Dialog = Dialog::None;
        Focus m_Focus = Focus::Row;
        // Whether the commands of the focused mod have the focus, not the list.
        bool m_Actions = false;
        bool m_Pending = false;
        bool m_Refresh = false;
        bool m_Leaving = false;
        // Toggle's, import's and restart's keys, held on the last frame: a key held as the
        // page opens counts once let go.
        std::array<bool, 3> m_Held = { true, true, true };
        std::size_t m_Count = 1;
        std::size_t m_Top = 0;
        std::size_t m_Index = 0;
        std::size_t m_Scroll = 0;
        std::size_t m_PreviewPage = 0;
        std::uint64_t m_Revision = 0;
        std::vector<std::string> m_Lines;
        std::vector<std::string> m_Preview;
        std::string m_Message;
    };
}
