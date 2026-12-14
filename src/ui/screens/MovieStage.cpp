#include <foundry/ui/screens/MovieStage.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Container.hpp>
#include <foundry/black/FrontEnd.hpp>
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

    NodeID Box(NodeTree& tree, NodeID parent, std::string_view name, Point size)
    {
        const NodeID made = tree.Create(parent, name);
        Layout& layout = tree.EditLayout(made);
        layout.Width = Length::Fixed(size.X);
        layout.Height = Length::Fixed(size.Y);
        return made;
    }

    NodeID Placed(NodeTree& tree, NodeID parent, std::string_view name, Point corner, Point size, Point parentSize)
    {
        const NodeID made = Box(tree, parent, name, size);
        tree.EditLayout(made).Align = Alignment(corner, size, parentSize);
        return made;
    }

    GameStringText::GameStringText(NodeID textNode, std::string_view name) noexcept :
        node(textNode),
        id(GetID(name))
    {
    }

    GameStringText::GameStringText(NodeID textNode, std::uint32_t stringID) noexcept :
        node(textNode),
        id(stringID)
    {
    }

    std::uint32_t GameStringText::GetID(std::string_view name) noexcept
    {
        return game::NameHash(name.starts_with('$') ? name.substr(1) : name);
    }

    GPointer<const char> GameStringText::Lookup(std::uint32_t stringID)
    {
        if (!black::StringTable::Lookup || !black::StringTable::Current || !*black::StringTable::Current)
        {
            return nullptr;
        }
        return black::StringTable::Lookup(*black::StringTable::Current, stringID);
    }

    void GameStringText::Refresh(NodeTree& tree)
    {
        if (!black::StringTable::Lookup || !black::StringTable::Current)
        {
            return;
        }
        const auto text = Lookup(id);
        if (read && text.GetAddress() == shown)
        {
            return;
        }
        Text* const shownText = tree.Edit<Text>(node);
        if (!shownText)
        {
            return;
        }
        read = true;
        shown = text.GetAddress();
        shownText->Value = text ? std::string(text.Get(), strnlen(text.Get(), 256)) : std::string();
    }

    GPointer<const char> NativeParameters(black::FrontEnd& frontEnd)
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
        return GPointer<const char>::Of(frontEnd.Parameters[0].data());
    }

    scene::RulerBlueprint Ruler(scene::RulerType type)
    {
        scene::RulerBlueprint made;
        made.Type = type;
        made.Tint = ShadedFromARGB(0xFFB7C2B0);
        return made;
    }

    bjit::guest::Address TexturePage(GPointer<const char> movie, std::uint32_t page)
    {
        black::FrontEnd* const frontEnd = black::FrontEnd::Get();
        if (!frontEnd || !movie || !black::FrontEnd::FindMovie)
        {
            return 0;
        }
        const GPointer<const black::ContainerEntry> entry = black::FrontEnd::FindMovie(movie, GPointer<black::FrontEnd>::Of(frontEnd));
        return entry && entry->Movie && page < entry->Movie->PageCount ? entry->Movie->Pages[page].GetAddress() : 0;
    }

    bjit::guest::Address TexturePage(std::string_view movie, std::uint32_t page)
    {
        // On the title's thread.
        static std::map<std::string, GPointer<char>, std::less<>> Names;
        auto found = Names.find(movie);
        if (found == Names.end())
        {
            const GPointer<char> copy = GAllocator::Allocate<char>(static_cast<std::uint32_t>(movie.size() + 1));
            if (!copy)
            {
                return 0;
            }
            std::ranges::copy(movie, copy.Get());
            copy[static_cast<std::ptrdiff_t>(movie.size())] = '\0';
            found = Names.emplace(std::string(movie), copy).first;
        }
        return TexturePage(GPointer<const char>(found->second), page);
    }
}
