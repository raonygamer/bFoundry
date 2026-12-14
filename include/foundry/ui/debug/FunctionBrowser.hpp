#pragma once

#include <foundry/debug/FunctionView.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <memory>
#include <optional>

namespace foundry::ui::scene
{
    class Painter;
}

namespace foundry::ui::debug
{
    /// The same linked code browser in a running scene and in the stopped inspector.
    class FOUNDRY_API FunctionBrowser
    {
    public:
        /// @param face Scene font or the direct painter's default.
        explicit FunctionBrowser(scene::TextFont face = {});

        /// @param size Local window extent.
        /// @param cursor Local pointer over this tool.
        /// @param click Primary button pressed.
        /// @param wheel Wheel movement over this tool.
        /// @param filter Name, address or signature.
        void Update(scene::Point size, std::optional<scene::Point> cursor, bool click, int wheel, std::string_view filter);

        /// @param painter Local draw list recorder.
        /// @param size Available body extent.
        void Draw(scene::Painter& painter, scene::Point size) const;

        /// Drops the search snapshot, disassembly and transient differences while hidden.
        void Suspend();

        /// @return Whether this popped a branch visit or a compact tab.
        bool Back();

        /// @return Selected guest address, or zero for an empty result.
        bjit::guest::Address Selected() const;

    private:
        using Address = bjit::guest::Address;                ///< Guest instruction address.
        using Action = foundry::debug::FunctionView::Action; ///< Cache operation.

        /// @param target Entry to visit.
        /// @param action Optional cache request.
        void Visit(Address target, Action action = Action::Inspect);
        /// @param row Instruction to link to the host view.
        void Select(std::size_t row);
        /// Rebuilds links after a change of block or comparison mode.
        void BuildOutput();
        /// Recomputes visible row indices after folding a long removal.
        void LayoutOutput();
        /// @return Active output address requiring a comparison, zero when hidden.
        std::uintptr_t ComparedHost() const;
        /// @param button Button index in the action strip.
        void Activate(std::size_t button);
        /// @param column List, guest or emitted instructions.
        /// @return Number of scrollable lines.
        std::size_t Count(std::size_t column) const;

        /// An output row, with offset zero for its guest header, followed by annotations and code.
        struct Output
        {
            std::size_t Guest;    ///< Index into the function's guest instructions.
            std::size_t Offset;   ///< Row within the group.
            std::size_t Fold = 0; ///< Number of removed instructions controlled by this row.
        };

        foundry::debug::BlockDiff changes;                    ///< Temporary edits for the selected block only.
        std::size_t expanded = 0;                             ///< Expanded removal offset of the active guest row.
        Address expandedGuest = 0;                            ///< Guest instruction owning that offset.
        Address restore = 0;                                  ///< Selection to restore on reopening the workspace.
        std::uintptr_t compared = 0;                          ///< Unique cached emission currently compared.
        bool diff = true;                                     ///< Include removed and added instructions.
        std::vector<Output> output;                           ///< Reverse links from the right column to the guest view.
        scene::TextFont font;                                 ///< Borrowed workspace face.
        std::unique_ptr<foundry::debug::FunctionIndex> index; ///< Searchable snapshot.
        std::unique_ptr<foundry::debug::FunctionView> view;   ///< Selected translation.
        std::vector<foundry::debug::FunctionEntry> matches;   ///< Filtered entries.
        std::vector<Address> history;                         ///< Followed visits.
        std::string query;                                    ///< Most recent filter.
        std::string status;                                   ///< Action result or diagnostic.
        std::size_t first[3] = {};                            ///< Independent scroll positions.
        std::size_t selected = 0;                             ///< Guest row.
        std::size_t owner = 0;                                ///< Row holding emitted instructions.
        Address entry = 0;                                    ///< Current visit.
        std::size_t tab = 0;                                  ///< Visible column in a narrow window.
        scene::Point pointer = {};                            ///< Local hover position.
        bool compact = false;                                 ///< One column at a time.
        bool original = false;                                ///< Prefer CallOriginal blocks.
        bool confirm = false;                                 ///< Invalidation armed for this entry.
    };
}
