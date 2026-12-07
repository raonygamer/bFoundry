#include "MovieStage.hpp"

#include <foundry/black/Black.hpp>
#include <foundry/fixes/ContainerLayout.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/scene/NodeTree.hpp>

#include <cstring>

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

    std::string gameString(std::string_view name)
    {
        if (!black::StringTable::lookup || !black::StringTable::current)
        {
            return {};
        }
        const bjit::Address table = *black::StringTable::current;
        if (table == 0)
        {
            return {};
        }
        const GPointer<const char> text = black::StringTable::lookup(table, game::nameHash(name));
        return text ? std::string(text.get(), strnlen(text.get(), 256)) : std::string();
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
}
