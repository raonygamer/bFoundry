#include <foundry/ui/screens/MovieStage.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/ContainerLayout.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <cstring>
#include <map>
#include <string>

namespace foundry::ui::screens
{
    using namespace scene;

    NodeID box(NodeTree& tree, NodeID parent, std::string_view name, Point size)
    {
        const NodeID made = tree.create(parent, name);
        Layout& layout = tree.editLayout(made);
        layout.Width = Length::fixed(size.X);
        layout.Height = Length::fixed(size.Y);
        return made;
    }

    NodeID placed(NodeTree& tree, NodeID parent, std::string_view name, Point corner, Point size, Point parentSize)
    {
        const NodeID made = box(tree, parent, name, size);
        tree.editLayout(made).Align = alignment(corner, size, parentSize);
        return made;
    }

    GameStringText::GameStringText(NodeID node, std::string_view name) noexcept :
        m_Node(node),
        m_ID(game::nameHash(name))
    {
    }

    GameStringText::GameStringText(NodeID node, std::uint32_t id) noexcept :
        m_Node(node),
        m_ID(id)
    {
    }

    void GameStringText::refresh(NodeTree& tree)
    {
        if (!black::StringTable::lookup || !black::StringTable::current)
        {
            return;
        }
        const bjit::Address table = *black::StringTable::current;
        const GPointer<const char> text = table != 0 ? black::StringTable::lookup(table, m_ID) : GPointer<const char>();
        if (m_Read && text.address() == m_Shown)
        {
            return;
        }
        Text* const shown = tree.edit<Text>(m_Node);
        if (!shown)
        {
            return;
        }
        m_Read = true;
        m_Shown = text.address();
        shown->Value = text ? std::string(text.get(), strnlen(text.get(), 256)) : std::string();
    }

    GPointer<const char> nativeParameters(fixes::layout::FrontEnd& frontEnd)
    {
        if (frontEnd.CallPending != 0)
        {
            return nullptr;
        }
        for (auto& parameter : frontEnd.Parameters)
        {
            parameter[0] = '0';
            parameter[1] = '\0';
        }
        return GPointer<const char>::of(frontEnd.Parameters[0].data());
    }

    scene::RulerBlueprint ruler(scene::RulerType type)
    {
        scene::RulerBlueprint made;
        made.Type = type;
        made.Tint = shaded(0xFFB7C2B0);
        return made;
    }

    bjit::Address texturePage(GPointer<const char> movie, std::uint32_t page)
    {
        fixes::layout::FrontEnd* const frontEnd = fixes::layout::FrontEnd::current();
        if (!frontEnd || !movie || !black::FrontEnd::findMovie)
        {
            return 0;
        }
        const GPointer<const fixes::layout::ContainerEntry> entry = black::FrontEnd::findMovie(movie, GPointer<fixes::layout::FrontEnd>::of(frontEnd));
        return entry && entry->Movie && page < entry->Movie->PageCount ? entry->Movie->Pages[page] : 0;
    }

    bjit::Address texturePage(std::string_view movie, std::uint32_t page)
    {
        // On the title's thread.
        static std::map<std::string, GPointer<char>, std::less<>> s_Names;
        auto found = s_Names.find(movie);
        if (found == s_Names.end())
        {
            const GPointer<char> copy = GAllocator::allocate<char>(static_cast<std::uint32_t>(movie.size() + 1));
            if (!copy)
            {
                return 0;
            }
            std::ranges::copy(movie, copy.get());
            copy[static_cast<std::ptrdiff_t>(movie.size())] = '\0';
            found = s_Names.emplace(std::string(movie), copy).first;
        }
        return texturePage(GPointer<const char>(found->second), page);
    }
}
