#pragma once

#include <foundry/ui/screens/MovieStage.hpp>

#include <array>
#include <string>

namespace foundry::ui::controls
{
    /// Top-level sections in INPUT.
    enum class InputTab : unsigned
    {
        Keyboard,   ///< Desktop keys, mouse buttons and wheel.
        Controller, ///< Gamepad combinations.
        Touchpad,   ///< Extra actions assigned to gestures.
        Setup,      ///< Device, title and mod options.
        Count       ///< Number of tabs.
    };

    /// A binding or setting ready to draw in the current language.
    struct InputRow
    {
        std::string Label;       ///< Action, option or gesture.
        std::string Primary;     ///< Main assignment or setting.
        std::string Alternate;   ///< Secondary keyboard assignment.
        bool Enabled = true;     ///< Unavailable settings stay visible.
        bool TwoSlots = false;   ///< Can focus an alternate key.
        bool Adjustable = false; ///< Directional input changes this value.
    };

    /// Native menu projection of a scrollable list.
    struct InputPage
    {
        static constexpr std::size_t Capacity = 12; ///< Visible actions including the focused row.
        InputTab Tab = InputTab::Keyboard;          ///< Active section.
        std::string Heading;                        ///< Action column or current subpage.
        std::string Value;                          ///< Assignment column.
        std::string Hint;                           ///< Status line beneath the list.
        std::array<InputRow, Capacity> Rows;        ///< Current slice of the whole list.
        std::size_t First = 0;                      ///< First item shown.
        std::size_t Count = 0;                      ///< Number of items before slicing.
        std::size_t Selected = 0;                   ///< Focus in the whole list.
        bool Alternate = false;                     ///< Editing the right-hand keyboard slot.
        bool Split = false;                         ///< Show secondary column heading.
        bool Alert = false;                         ///< A capture or confirmation is in progress.
    };

    /// Command activated by a mouse press or a physical shortcut.
    enum class InputTarget : unsigned
    {
        None,      ///< No action.
        Row,       ///< List item.
        Alternate, ///< Secondary keyboard slot.
        Tab,       ///< Named tab.
        Previous,  ///< Tab to the left.
        Next,      ///< Tab to the right.
        Back,      ///< Cancel or leave.
        Select,    ///< Accept or edit.
        Clear,     ///< Clear or run the first page command.
        Reset      ///< Reset or run the second page command.
    };

    /// Retained fullscreen input table. The scene owns navigation and edits.
    class FOUNDRY_API InputView
    {
    public:
        /// @param nodes Screen's native tree.
        explicit InputView(scene::NodeTree& nodes);

        /// @param page Current table and status.
        void Show(const InputPage& page);

        /// @param index Slot in back, confirm, clear, reset order.
        /// @param key Artwork key including its K prefix.
        /// @param button Physical console button.
        /// @param label Localized action or empty to hide.
        void Prompt(std::size_t index, std::string key, int button, std::string label);

        /// Fits dynamic text when the output aspect or font changes.
        void Fit();

        /// @param position Canvas location.
        /// @param index Tab number or global action index.
        /// @return Most specific hit.
        InputTarget TargetAt(scene::Point position, std::size_t& index) const;

    private:
        /// Fixed nodes shared by the heading and action rows.
        struct Line
        {
            scene::NodeID Row;                   ///< Backdrop and hit target.
            scene::NodeID Label;                 ///< Caption.
            std::array<scene::NodeID, 2> Slots;  ///< Highlightable assignment fields.
            std::array<scene::NodeID, 2> Values; ///< Lettering in each assignment field.
        };

        /// @param parent Table or heading container.
        /// @return A new three-column row.
        Line BuildLine(scene::NodeID parent);

        /// @param node A text cell.
        /// @param size Preferred capital height.
        void FitText(scene::NodeID node, float size);

        scene::NodeTree& tree;                                                  ///< Scene-owned components.
        scene::NodeID title;                                                    ///< Screen heading.
        std::array<scene::NodeID, static_cast<unsigned>(InputTab::Count)> tabs; ///< Selectable section captions.
        std::array<scene::NodeID, 2> bumpers;                                   ///< Section shortcuts.
        scene::NodeID position;                                                 ///< Current action index and count.
        Line heading;                                                           ///< Column labels.
        std::array<Line, InputPage::Capacity> lines;                            ///< Reused when scrolling.
        scene::NodeID hint;                                                     ///< Capture feedback and section help.
        std::array<scene::NodeID, 4> prompts;                                   ///< Device-aware command legends.
        std::size_t first = 0;                                                  ///< Position of the top visible action.
        std::size_t visible = 0;                                                ///< Number of populated slots.
        bool changed = true;                                                    ///< Refit new text on the next layout pass.
        float width = 0.f;                                                      ///< Last table span.
    };
}
