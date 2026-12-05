#include "ui/TextBindings.hpp"

#include "game/Address.hpp"

#include <blackout/GAllocator.hpp>
#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>

#include <algorithm>
#include <cstring>
#include <mutex>

namespace blackout::ui
{
    namespace
    {
        // The table the string IDs hash by, 256 words, which the game's hash of a name
        // (0xBF2A0, which the lookup by name at 0x1F3AC0 calls) reads at 0xBF2BD (USA
        // default.xbe).
        constexpr game::Address HashTable = { 0x002AC908 };
        // How deep a text field may sit in the clip searched: a row's text field is in a
        // sprite in the row.
        constexpr std::uint32_t MostDepth = 4;
        constexpr std::uint32_t MostChildren = 256;

        GPointer<apt::CIH> search(GPointer<apt::CIH> clip, std::string_view variable, std::uint32_t depth)
        {
            GPointer<apt::CIH> child = clip ? clip->firstChild() : nullptr;
            for (std::uint32_t count = 0; child && count < MostChildren; ++count, child = child->Next)
            {
                if (const GPointer<apt::TextInst> text = child->text(); text && (variable.empty() || text->VarValue.view() == variable))
                {
                    return child;
                }
                if (depth < MostDepth)
                {
                    if (const GPointer<apt::CIH> nested = search(child, variable, depth + 1))
                    {
                        return nested;
                    }
                }
            }
            return nullptr;
        }
    }

    bool TextBindings::hook(HookGroup& hooks, const GSymbolTable& symbols)
    {
        const GFunction<Lookup> lookup = symbols.function<Lookup>("StringTable::lookup");
        m_Hooked = hooks.hookFunction(lookup, [this](GOriginal<Lookup>& original, std::uint32_t id)
        {
            const GPointer<char> bound = buffer(id);
            return bound ? GPointer<const char>(bound) : original(id);
        }, bjit::CallingConvention::Stdcall);
        if (!m_Hooked)
        {
            Logger::warn("the menus' own text needs StringTable::lookup, which is not named");
        }
        return m_Hooked;
    }

    TextBindings::~TextBindings()
    {
        for (const auto& [id, text] : m_Buffers)
        {
            GAllocator::free(text);
        }
    }

    std::uint32_t TextBindings::stringID(std::string_view name) noexcept
    {
        const auto* table = bjit::toPointer<const std::uint32_t>(HashTable);
        std::uint32_t result = ~0u;
        for (const char character : name)
        {
            // As the game's: the character sign-extended (movsx), the shift arithmetic (sar).
            // Names are ASCII, so the index stays within the table.
            const auto index = (result & 0xFFu) ^ static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(character)));
            result = static_cast<std::uint32_t>(static_cast<std::int32_t>(result) >> 8) ^ table[index & 0xFFu];
        }
        return result;
    }

    GPointer<char> TextBindings::buffer(std::uint32_t id) const
    {
        std::shared_lock lock(m_Mutex);
        const auto found = m_Buffers.find(id);
        return found != m_Buffers.end() ? found->second : nullptr;
    }

    GPointer<apt::CIH> TextBindings::field(GPointer<apt::CIH> clip, std::string_view variable)
    {
        return search(clip, variable, 0);
    }

    TextBindings::Binding TextBindings::bind(apt::Script& script, GPointer<apt::CIH> clip, std::string_view original, std::string_view name)
    {
        if (!m_Hooked || name.size() < 2 || name.front() != '$')
        {
            return {};
        }
        const GPointer<apt::CIH> found = field(clip, original);
        if (!found)
        {
            return {};
        }
        const std::uint32_t id = stringID(name.substr(1));
        GPointer<char> text = buffer(id);
        if (!text)
        {
            text = GAllocator::allocate<char>(Capacity);
            if (!text)
            {
                return {};
            }
            *text = '\0';
            std::unique_lock lock(m_Mutex);
            m_Buffers.emplace(id, text);
        }
        if (found->text()->VarValue.view() != name && !script.setMember(found.as<apt::Value>(), "variable", name))
        {
            return {};
        }
        return { text, found->text() };
    }

    void TextBindings::write(Binding binding, std::string_view text)
    {
        if (!binding)
        {
            return;
        }
        text = text.substr(0, Capacity - 1);
        char* const current = binding.Buffer.get();
        if (std::string_view(current) == text)
        {
            return;
        }
        std::memcpy(current, text.data(), text.size());
        current[text.size()] = '\0';
        binding.Field->relayout();
    }
}
