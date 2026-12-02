#pragma once
#include <array>
#include <blackout/MenuNavigation.hpp>
#include <blackout/MovieInputPass.hpp>
#include <span>

namespace ui
{
    class FocusGraph
    {
    public:
        enum class Links
        {
            Buttons,
            Values
        };

        struct Node
        {
            std::uint32_t Object, Members;
            blackout::menu::Command Step;
        };

        FocusGraph(const blackout::MovieInputFrame& frame, std::uint32_t focus, Links links);

        std::span<const Node> nodes() const
        {
            return { m_Nodes.data(), m_Count };
        }

        const Node* find(std::uint32_t object) const;

    private:
        std::array<Node, 64> m_Nodes;
        std::size_t m_Count{};
    };
}
