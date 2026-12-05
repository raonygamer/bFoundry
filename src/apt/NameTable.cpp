#include <blackout/apt/NameTable.hpp>

#include <blackout/GAllocator.hpp>

#include <cstddef>
#include <cstring>
#include <limits>

namespace blackout::apt
{
    namespace
    {
        // An EAStringC and its buffer in one block.
        struct InternedName
        {
            EAString Name;
            StringData Data;
        };

        static_assert(offsetof(InternedName, Data) == 4);

        // Far above any count Apt reaches, and as far from overflowing: Apt frees a buffer
        // only once its count drops to zero.
        constexpr std::uint16_t PinnedReferences = 0x4000;
    }

    NameTable::~NameTable()
    {
        for (const auto& [text, name] : m_Names)
        {
            GAllocator::free(name);
        }
    }

    GPointer<const EAString> NameTable::intern(std::string_view text)
    {
        if (const auto found = m_Names.find(text); found != m_Names.end())
        {
            return found->second;
        }
        if (text.size() > std::numeric_limits<std::uint16_t>::max())
        {
            return nullptr;
        }
        const auto length = static_cast<std::uint32_t>(text.size());
        const GPointer<InternedName> block = GAllocator::allocate(offsetof(InternedName, Data.Text) + length + 1).as<InternedName>();
        if (!block)
        {
            return nullptr;
        }
        block->Name.Data = GPointer<StringData>(block.address() + offsetof(InternedName, Data));
        block->Data.References = PinnedReferences;
        block->Data.Length = static_cast<std::uint16_t>(length);
        block->Data.Capacity = static_cast<std::uint16_t>(length);
        block->Data.Hash = 0;
        char* const characters = block->Data.Text;
        std::memcpy(characters, text.data(), length);
        characters[length] = '\0';
        const GPointer<const EAString> name = block.as<const EAString>();
        m_Names.emplace(text, name);
        return name;
    }

    GPointer<const char> NameTable::text(GPointer<const EAString> name) noexcept
    {
        return name && name->Data ? GPointer<const char>(name->Data.address() + offsetof(StringData, Text)) : nullptr;
    }
}
