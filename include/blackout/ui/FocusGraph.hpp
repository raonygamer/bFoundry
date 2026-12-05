#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptValue.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>

#include <blackout/GPointer.hpp>

#include <array>
#include <span>

namespace blackout::ui
{
    // What the menu's focus reaches from where it is: its buttons, linked through buttonUp,
    // buttonDown, buttonLeft and buttonRight, or a row's values, linked through upPoint,
    // downPoint, leftPoint and rightPoint; each with the press that first moves the focus
    // towards it.
    class BLACKOUT_API FocusGraph
    {
    public:
        enum class Links
        {
            Buttons,
            Values
        };

        struct Node
        {
            GPointer<apt::Value> Object;
            fixes::layout::MenuInput Step = fixes::layout::MenuInput::None;
        };

        FocusGraph(GPointer<apt::Value> focus, Links links);

        // The focus first.
        std::span<const Node> nodes() const noexcept
        {
            return { m_Nodes.data(), m_Count };
        }

        const Node* find(GPointer<apt::Value> object) const noexcept;

    private:
        std::array<Node, 64> m_Nodes = {};
        std::size_t m_Count = 0;
    };
}
