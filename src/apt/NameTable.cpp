#include <foundry/apt/NameTable.hpp>

#include <foundry/GAllocator.hpp>

#include <cstddef>
#include <cstring>
#include <limits>

namespace foundry::apt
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
        for (const auto& [text, name] : names)
        {
            GAllocator::Free(name);
        }
    }

    GPointer<const EAString> NameTable::Intern(std::string_view text)
    {
        if (const auto found = names.find(text); found != names.end())
        {
            return found->second;
        }
        if (text.size() > std::numeric_limits<std::uint16_t>::max())
        {
            return nullptr;
        }
        const auto length = static_cast<std::uint32_t>(text.size());
        const GPointer<InternedName> block = GAllocator::Allocate(offsetof(InternedName, Data.Text) + length + 1).As<InternedName>();
        if (!block)
        {
            return nullptr;
        }
        block->Name.Data = GPointer<StringData>(block.GetAddress() + offsetof(InternedName, Data));
        block->Data.References = PinnedReferences;
        block->Data.Length = static_cast<std::uint16_t>(length);
        block->Data.Capacity = static_cast<std::uint16_t>(length);
        block->Data.Hash = 0;
        char* const characters = block->Data.Text;
        std::memcpy(characters, text.data(), length);
        characters[length] = '\0';
        const GPointer<const EAString> name = block.As<const EAString>();
        names.emplace(text, name);
        return name;
    }

    GPointer<const char> NameTable::Text(GPointer<const EAString> name) noexcept
    {
        return name && name->Data ? GPointer<const char>(name->Data.GetAddress() + offsetof(StringData, Text)) : nullptr;
    }
}
