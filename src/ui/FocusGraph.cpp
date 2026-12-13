#include <foundry/ui/FocusGraph.hpp>

#include <foundry/ui/MenuScript.hpp>

#include <algorithm>
#include <string_view>

namespace foundry::ui
{
    /// Directional presses used to follow ActionScript links.
    using black::MenuInput;

    FocusGraph::FocusGraph(GPointer<apt::Value> focus, Links links)
    {
        if (!focus)
        {
            return;
        }
        constexpr std::string_view Names[2][4] = { { "buttonUp", "buttonDown", "buttonLeft", "buttonRight" }, { "upPoint", "downPoint", "leftPoint", "rightPoint" } };
        const auto& names = Names[links == Links::Values];
        nodes[count++] = { focus, MenuInput::None };
        for (std::size_t i = 0; i < count && count < nodes.size(); i++)
        {
            const Node node = nodes[i];
            for (std::size_t direction = 0; direction < std::size(names) && count < nodes.size(); direction++)
            {
                const GPointer<apt::Value> object = MenuScript::Member(node.Object, names[direction]);
                if (object && !Find(object))
                {
                    // A neighbour of the focus is reached by its own press; the rest by the
                    // press that leads to the node they were reached from.
                    nodes[count++] = { object, i != 0 ? node.Step : static_cast<MenuInput>(static_cast<std::uint32_t>(MenuInput::Up) + direction) };
                }
            }
        }
    }

    const FocusGraph::Node* FocusGraph::Find(GPointer<apt::Value> object) const noexcept
    {
        const std::span<const Node> list = GetNodes();
        const auto found = std::ranges::find(list, object, &Node::Object);
        return found == list.end() ? nullptr : &*found;
    }
}
