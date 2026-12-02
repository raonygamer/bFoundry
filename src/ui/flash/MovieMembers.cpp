#include "MovieMembers.hpp"
#include <blackout/FlashClip.hpp>
#include <blackout/GAllocator.hpp>
#include <blackout/GFunction.hpp>
#include <cstring>
#include <map>
#include <string>

namespace ui
{
    namespace
    {
        using namespace blackout;
        using namespace blackout::movie;
        using Text = GPointer<const char>;

        struct ScriptMethods
        {
            Padding<12> BeforeMembers;
            GFunction<std::uint32_t()> Members;
        };

        struct Member
        {
            GPointer<ClipName> Key;
            ClipHandle Value;
        };

        struct MemberTable
        {
            std::uint32_t Slots;
            GPointer<Member> Entries;
            std::uint32_t Class;
            static constexpr GPointer<ClipName> Deleted{ 0x2ac7ec };
        };

        struct Name
        {
            GPointer<ClipName> Handle;
            std::uint16_t References, Length, Capacity, Hash;
            char Text[1];
        };

        static_assert(offsetof(Name, Text) == 12 && sizeof(Member) == 8);
        std::map<std::string, GPointer<Name>, std::less<>> s_Names;

        GPointer<Name> intern(const char* text)
        {
            if (!text)
                return {};
            if (const auto it = s_Names.find(text); it != s_Names.end())
                return it->second;
            const auto length = std::strlen(text);
            if (length > UINT16_MAX)
                return {};
            const auto allocation = GAllocator::allocate(offsetof(Name, Text) + length + 1);
            const GPointer<Name> name(allocation.address());
            if (!name)
                return {};
            name->Handle = GPointer<ClipName>(name.address() + offsetof(Name, References));
            name->References = 0x4000;
            name->Length = name->Capacity = static_cast<std::uint16_t>(length);
            name->Hash = 0;
            std::memcpy(name->Text, text, length + 1);
            s_Names.emplace(text, name);
            return name;
        }

        struct Interpreter
        {
            static constexpr unsigned Current = 0x562c08;
            static constexpr GFunction<bool(unsigned, unsigned, unsigned, unsigned, unsigned)> Set{ 0x100db0 };
            static constexpr GFunction<void(Text, unsigned, unsigned, Text, Text)> Call{ 0x101420 };
        };
    }

    std::uint32_t MovieMembers::table(X86Context&, std::uint32_t object)
    {
        if (!clipType(ClipHandle(object)))
            return 0;
        const auto methods = *GPointer<GPointer<const ScriptMethods>>(object);
        return methods && methods->Members ? methods->Members.withRegisters({ { GuestRegister::ECX, object } }) : 0;
    }

    std::uint32_t MovieMembers::find(std::uint32_t address, const char* key)
    {
        const GPointer<const MemberTable> table(address);
        if (!key || !table || !table->Entries || table->Slots > 4096)
            return 0;
        for (unsigned i = 0; i < table->Slots; ++i)
        {
            const auto& entry = table->Entries[i];
            if (entry.Key && entry.Key != MemberTable::Deleted && !_stricmp(entry.Key->Text, key))
                return clipType(entry.Value) ? entry.Value.address() : 0;
        }
        return 0;
    }

    std::uint32_t MovieMembers::get(X86Context& cpu, std::uint32_t object, const char* key)
    {
        return find(table(cpu, object), key);
    }

    std::uint32_t MovieMembers::method(X86Context& cpu, std::uint32_t object, const char* key)
    {
        for (unsigned depth = 0; depth < 4; ++depth)
        {
            const GPointer<const MemberTable> entries(table(cpu, object));
            if (!entries || !entries->Class)
                break;
            object = entries->Class;
            if (auto result = get(cpu, object, key))
                return result;
        }
        return 0;
    }

    bool MovieMembers::set(X86Context&, std::uint32_t object, const char* key, std::uint32_t value)
    {
        const auto name = intern(key);
        return object && name && Interpreter::Set.withRegisters({ { GuestRegister::EAX, value }, { GuestRegister::EDX, name.address() }, { GuestRegister::ECX, 0 } }, Interpreter::Current, object, 1, 0, 1);
    }

    std::uint32_t MovieMembers::duplicate(X86Context& cpu, std::uint32_t parent, const char* path, const char* name, const char* depth)
    {
        const auto owner = literal(path), method = literal("duplicateMovieClip"), key = literal(name), layer = literal(depth);
        if (!owner || !method || !key || !layer)
            return 0;
        Interpreter::Call.withRegisters({ { GuestRegister::EAX, owner.address() } }, method, 0, 2, key, layer);
        const ClipHandle clip(get(cpu, parent, name));
        return clipType(clip) == SpriteType ? clip.address() : 0;
    }

    Text MovieMembers::literal(const char* value)
    {
        const auto name = intern(value);
        return name ? Text(name.address() + offsetof(Name, Text)) : Text{};
    }

    void MovieMembers::release()
    {
        for (const auto& [key, name] : s_Names)
            GAllocator::free(name);
        s_Names.clear();
    }
}
