#include "MovieScript.hpp"
#include "MovieMembers.hpp"
#include <algorithm>
#include <bit>
#include <blackout/FlashClip.hpp>
#include <blackout/GAllocator.hpp>
#include <blackout/GFunction.hpp>
#include <charconv>
#include <cstring>
#include <limits>

namespace ui
{
    namespace
    {
        // US Flash values returned by the retail member table. String lengths exclude the terminator.
        struct ScriptString
        {
            std::uint16_t References, Length, Capacity, Hash;
            char Text[1];
        };

        struct ScriptValue
        {
            enum class Type : unsigned
            {
                Undefined = 0,
                String = 1,
                Float = 6,
                Integer = 7
            };
            std::uint32_t VTable, Flags, Payload;

            Type type() const
            {
                return Flags & blackout::movie::DefinedFlag ? Type(Flags >> blackout::movie::TypeShift) : Type::Undefined;
            }
        };

        static_assert(offsetof(ScriptString, Text) == 8 && offsetof(ScriptValue, Payload) == 8);

        struct ScriptVM
        {
            using Text = blackout::GPointer<const char>;
            static constexpr blackout::GFunction<std::uint32_t(Text)> NewString{ 0xf5600 };
            static constexpr blackout::GFunction<void(Text, Text)> SetString{ 0x101790 };
            static constexpr blackout::GFunction<void(Text, std::uint32_t, std::uint32_t)> Call{ 0x101420 };
        };
    }

    std::string_view MovieScript::text(std::uint32_t address)
    {
        const blackout::GPointer<const ScriptValue> value(address);
        if (!value || value->type() != ScriptValue::Type::String)
            return {};
        const blackout::GPointer<const ScriptString> string(value->Payload);
        return string && string->Length <= string->Capacity ? std::string_view(string->Text, string->Length) : std::string_view{};
    }

    float MovieScript::number(std::uint32_t address)
    {
        const blackout::GPointer<const ScriptValue> value(address);
        if (value && value->type() == ScriptValue::Type::Integer)
            return static_cast<float>(std::bit_cast<std::int32_t>(value->Payload));
        return value && value->type() == ScriptValue::Type::Float ? std::bit_cast<float>(value->Payload) : 0.f;
    }

    std::optional<int> MovieScript::integer(std::uint32_t address)
    {
        const blackout::GPointer<const ScriptValue> value(address);
        if (!value)
            return {};
        if (value->type() == ScriptValue::Type::Integer)
            return std::bit_cast<std::int32_t>(value->Payload);
        if (value->type() == ScriptValue::Type::Float)
        {
            const double number = std::bit_cast<float>(value->Payload);
            if (number >= std::numeric_limits<int>::min() && number <= std::numeric_limits<int>::max())
                return static_cast<int>(number);
            return {};
        }
        const auto string = text(address);
        if (string.empty())
            return {};
        int result{};
        const auto end = string.data() + string.size();
        const auto parsed = std::from_chars(string.data(), end, result);
        if (parsed.ec != std::errc{} || parsed.ptr != end)
            return {};
        return result;
    }

    bool MovieScript::prepare(std::string_view first, std::string_view second)
    {
        constexpr auto maxLength = std::numeric_limits<std::uint16_t>::max();
        if (first.size() > maxLength || second.size() > maxLength)
            return false;
        const auto needed = first.size() + second.size() + 2;
        if (needed > m_Capacity)
        {
            const auto capacity = std::max<std::size_t>(64, needed);
            auto memory = m_First ? blackout::GAllocator::reallocate(m_First, capacity) : blackout::GAllocator::allocate<char>(capacity);
            if (!memory)
                return false;
            m_First = memory;
            m_Capacity = capacity;
        }
        m_Second = m_First + first.size() + 1;
        if (!first.empty())
            std::memcpy(m_First.resolve(), first.data(), first.size());
        m_First[first.size()] = 0;
        if (!second.empty())
            std::memcpy(m_Second.resolve(), second.data(), second.size());
        m_Second[second.size()] = 0;
        return true;
    }

    bool MovieScript::setString(std::string_view path, std::string_view value)
    {
        if (!prepare(path, value))
            return false;
        ScriptVM::SetString(m_First, m_Second);
        return true;
    }

    bool MovieScript::setMemberString(X86Context& cpu, std::uint32_t clip, const char* key, const char* value)
    {
        if (!clip || !value || !prepare(value, {}))
            return false;
        const auto string = ScriptVM::NewString(m_First);
        return string && MovieMembers::set(cpu, clip, key, string);
    }

    bool MovieScript::call(std::string_view path, std::string_view method)
    {
        if (!prepare(path, method))
            return false;
        ScriptVM::Call.withRegisters({ { blackout::GuestRegister::EAX, m_First.address() } }, m_Second, 0, 0);
        return true;
    }

    void MovieScript::release()
    {
        blackout::GAllocator::free(m_First);
        m_First = {};
        m_Second = {};
        m_Capacity = 0;
    }
}
