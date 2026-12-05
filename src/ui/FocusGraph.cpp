#include <blackout/ui/FocusGraph.hpp>

#include <blackout/ui/MenuScript.hpp>

#include <algorithm>
#include <string_view>

namespace blackout::ui
{
    using fixes::layout::MenuInput;

    FocusGraph::FocusGraph(GPointer<apt::Value> focus, Links links)
    {
        if (!focus)
        {
            return;
        }
        constexpr std::string_view Names[2][4] = { { "buttonUp", "buttonDown", "buttonLeft", "buttonRight" }, { "upPoint", "downPoint", "leftPoint", "rightPoint" } };
        const auto& names = Names[links == Links::Values];
        m_Nodes[m_Count++] = { focus, MenuInput::None };
        for (std::size_t i = 0; i < m_Count && m_Count < m_Nodes.size(); i++)
        {
            const Node node = m_Nodes[i];
            for (std::size_t direction = 0; direction < std::size(names) && m_Count < m_Nodes.size(); direction++)
            {
                const GPointer<apt::Value> object = MenuScript::member(node.Object, names[direction]);
                if (object && !find(object))
                {
                    // A neighbour of the focus is reached by its own press; the rest by the
                    // press that leads to the node they were reached from.
                    m_Nodes[m_Count++] = { object, i != 0 ? node.Step : static_cast<MenuInput>(static_cast<std::uint32_t>(MenuInput::Up) + direction) };
                }
            }
        }
    }

    const FocusGraph::Node* FocusGraph::find(GPointer<apt::Value> object) const noexcept
    {
        const std::span<const Node> list = nodes();
        const auto found = std::ranges::find(list, object, &Node::Object);
        return found == list.end() ? nullptr : &*found;
    }
}
