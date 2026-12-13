#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptValue.hpp>
#include <foundry/black/FrontEnd.hpp>

#include <foundry/GPointer.hpp>

#include <array>
#include <span>

namespace foundry::ui
{
    /// What the menu's focus reaches from where it is, each with the press that first moves
    /// the focus towards it.
    ///
    /// Either its buttons, linked through buttonUp, buttonDown, buttonLeft and buttonRight, or
    /// a row's values, linked through upPoint, downPoint, leftPoint and rightPoint. Holds at
    /// most 64 nodes, found breadth first.
    class FOUNDRY_API FocusGraph
    {
    public:
        /// Which members link the nodes.
        enum class Links
        {
            Buttons, ///< A menu's buttons: buttonUp, buttonDown, buttonLeft, buttonRight.
            Values   ///< A row's values: upPoint, downPoint, leftPoint, rightPoint.
        };

        /// An object the focus reaches.
        struct Node
        {
            GPointer<apt::Value> Object;                    ///< The button or value.
            black::MenuInput Step = black::MenuInput::None; ///< The press that first moves the focus towards it; None for the focus.
        };

        /// Walks the links out from the focus.
        ///
        /// @param focus Where the focus is; null leaves the graph empty.
        /// @param links Which members link the nodes.
        FocusGraph(GPointer<apt::Value> focus, Links links);

        /// Lists what the focus reaches.
        ///
        /// @return The nodes, the focus first.
        std::span<const Node> GetNodes() const noexcept
        {
            return { nodes.data(), count };
        }

        /// Finds an object among the nodes.
        ///
        /// @param object The object to look for.
        /// @return Its node, or null where the focus does not reach it.
        const Node* Find(GPointer<apt::Value> object) const noexcept;

    private:
        std::array<Node, 64> nodes = {}; ///< The nodes found, the first count of them used.
        std::size_t count = 0;           ///< How many of nodes are used.
    };
}
