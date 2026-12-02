#include "FocusGraph.hpp"
#include <algorithm>

namespace ui
{
    FocusGraph::FocusGraph(const blackout::MovieInputFrame& frame, std::uint32_t focus, Links links)
    {
        if (!focus)
            return;
        static constexpr const char* s_Links[][4] = { { "buttonUp", "buttonDown", "buttonLeft", "buttonRight" }, { "upPoint", "downPoint", "leftPoint", "rightPoint" } };
        const auto& names = s_Links[links == Links::Values];
        using namespace blackout::menu;
        m_Nodes[m_Count++] = { focus, frame.members(focus), None };
        for (std::size_t i = 0; i < m_Count && m_Count < m_Nodes.size(); ++i)
        {
            auto& node = m_Nodes[i];
            for (unsigned d = 0; d < std::size(names) && m_Count < m_Nodes.size(); ++d)
            {
                auto object = frame.find(node.Members, names[d]);
                if (object && !find(object))
                    m_Nodes[m_Count++] = { object, frame.members(object), i ? node.Step : Command(Up + d) };
            }
        }
    }

    const FocusGraph::Node* FocusGraph::find(std::uint32_t object) const
    {
        auto list = nodes();
        auto it = std::ranges::find(list, object, &Node::Object);
        return it == list.end() ? nullptr : &*it;
    }
}
