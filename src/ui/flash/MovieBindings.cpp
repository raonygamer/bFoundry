#include "MovieBindings.hpp"
#include "i18n/game/RetailText.hpp"
#include <blackout/FlashClip.hpp>
#include <cstdio>
#include <cstring>

namespace ui
{
    namespace
    {
        using namespace blackout;
        using namespace blackout::movie;

        struct TextField
        {
            TextFieldData Data;
            Padding<0x6c - sizeof(Data)> BeforeFlags;
            std::uint32_t Flags;
        };

        static_assert(offsetof(TextField, Flags) == 0x6c);

        struct StringTable
        {
            static constexpr GPointer<const std::uint32_t> Hash{ 0x2ac908 };
            static constexpr std::size_t Capacity = 256;

            static unsigned id(const char* name)
            {
                unsigned result = ~0u;
                for (; *name; ++name)
                    result = std::uint32_t(std::int32_t(result) >> 8) ^ Hash[(result ^ std::uint8_t(*name)) & 255];
                return result;
            }
        };
    }

    MovieScript& MovieBindings::script()
    {
        static MovieScript s_Script;
        return s_Script;
    }

    std::uint32_t MovieBindings::field(std::uint32_t address, const char* variable, unsigned depth)
    {
        unsigned remaining = 256;
        for (auto child = firstChild(ClipHandle(address)); child && remaining--; child = child->Next)
        {
            if (clipType(child) == TextFieldType && child->Data && child->Data.address() != NoData)
            {
                const auto name = GPointer<const TextField>(child->Data.address())->Data.Variable;
                if (!variable || (name && !std::strcmp(name->Text, variable)))
                    return child.address();
            }
            if (depth < 4)
                if (auto nested = field(child.address(), variable, depth + 1))
                    return nested;
        }
        return 0;
    }

    FlashText MovieBindings::bind(X86Context& cpu, unsigned address, const char* original, const char* name)
    {
        if (!name || name[0] != '$' || !name[1])
            return {};
        const ClipHandle clip(field(address, original));
        if (!clip)
            return {};
        auto buffer = localization::RetailText::instance().bindBuffer(StringTable::id(name + 1), name, StringTable::Capacity);
        if (!buffer || !script().setMemberString(cpu, clip.address(), "variable", name))
            return {};
        return { buffer.address(), clip->Data.address() };
    }

    void MovieBindings::write(FlashText binding, const char* text)
    {
        if (!binding || !text)
            return;
        const GPointer<char> current(binding.Buffer);
        if (!std::strncmp(current.resolve(), text, StringTable::Capacity - 1))
            return;
        std::snprintf(current.resolve(), StringTable::Capacity, "%s", text);
        auto& flags = GPointer<TextField>(binding.FieldData)->Flags;
        flags = (flags & ~1u) | 0x204;
    }
}
