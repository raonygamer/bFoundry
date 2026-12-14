#include <foundry/ui/options/NativeOption.hpp>

#include <foundry/game/NameHash.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>
#include <charconv>

namespace foundry::ui::options
{
    using black::FrontEnd;

    namespace
    {
        /// Reads a named group variable without retaining pointers past a group change.
        ///
        /// @param name Full variable name, with the FE prefix.
        /// @param table Table for script variables or displayed strings.
        /// @param type Required storage representation.
        /// @return Bound storage or null for an inactive or mismatched binding.
        GPointer<void> Variable(std::uint32_t name, FrontEnd::VariableTable table, black::ExternVariable::Kind type)
        {
            const auto* front = FrontEnd::Get();
            if (!front || !front->Ready)
            {
                return nullptr;
            }
            const auto& entries = front->Variables[static_cast<std::size_t>(table)].Entries;
            const auto found = std::ranges::find(entries, name, &black::ExternVariable::Hash);
            return found != entries.end() && found->Type == type ? found->Value : nullptr;
        }
    }

    NativeOption::NativeOption(std::string_view name) :
        hash(game::NameHash(name))
    {
    }

    bool NativeOption::Available() const
    {
        const auto* front = FrontEnd::Get();
        return front && front->Ready && !front->CallPending && Find(*front);
    }

    bool NativeOption::Call(int number, int step) const
    {
        auto* front = FrontEnd::Get();
        if (!front || !front->Ready)
        {
            return false;
        }
        const auto function = Find(*front);
        if (!function)
        {
            return false;
        }
        const auto arguments = screens::NativeParameters(*front);
        if (!arguments)
        {
            return false;
        }
        const std::array values = { number, step };
        for (std::size_t index = 0; index < values.size(); ++index)
        {
            auto& parameter = front->Parameters[index];
            const auto result = std::to_chars(parameter.data(), parameter.data() + parameter.size() - 1, values[index]);
            if (result.ec != std::errc())
            {
                return false;
            }
            *result.ptr = '\0';
        }
        function(arguments);
        return true;
    }

    bool NativeOption::Call(std::string_view argument) const
    {
        auto* front = FrontEnd::Get();
        if (!front || !front->Ready || argument.size() >= front->Parameters.front().size() || argument.contains('\0'))
        {
            return false;
        }
        const auto function = Find(*front);
        if (!function)
        {
            return false;
        }
        const auto arguments = screens::NativeParameters(*front);
        if (!arguments)
        {
            return false;
        }
        auto& first = front->Parameters.front();
        argument.copy(first.data(), argument.size());
        first[argument.size()] = '\0';
        function(arguments);
        return true;
    }

    bool NativeOption::Queue(std::string_view name)
    {
        return Queue(name, 0);
    }

    bool NativeOption::Queue(std::string_view name, int value)
    {
        auto* front = FrontEnd::Get();
        if (!front || !front->Ready || front->PageState != FrontEnd::RunningPage || name.empty() || name.size() >= sizeof(front->FunctionName) || name.contains('\0'))
        {
            return false;
        }
        if (!NativeOption(name).Find(*front) || !screens::NativeParameters(*front))
        {
            return false;
        }
        auto& first = front->Parameters.front();
        const auto result = std::to_chars(first.data(), first.data() + first.size() - 1, value);
        if (result.ec != std::errc())
        {
            return false;
        }
        *result.ptr = '\0';
        name.copy(front->FunctionName, name.size());
        front->FunctionName[name.size()] = '\0';
        front->CallPending = 1;
        return true;
    }

    GFunction<void(GPointer<const char>)> NativeOption::Find(const FrontEnd& front) const
    {
        const auto match = std::ranges::find(front.Natives, hash, &black::NativeEntry::Hash);
        if (match == front.Natives.end())
        {
            return nullptr;
        }
        return match->Function;
    }

    bool NativeOption::Queue(std::string_view name, std::string_view text)
    {
        auto* front = FrontEnd::Get();
        if (!front || text.size() >= front->Parameters.front().size() || text.contains('\0') || !Queue(name))
        {
            return false;
        }
        auto& first = front->Parameters.front();
        text.copy(first.data(), text.size());
        first[text.size()] = '\0';
        return true;
    }

    std::string NativeOption::String(std::uint32_t key)
    {
        const auto value = Variable(key, FrontEnd::VariableTable::Other, black::ExternVariable::Kind::Text).As<const char>();
        if (!value)
        {
            return {};
        }
        const std::string_view buffer(value.Get(), 32);
        return std::string(buffer.substr(0, buffer.find('\0')));
    }

    bool NativeOption::QueueSelection(std::string_view name, std::uint32_t key, std::int32_t value)
    {
        const auto selection = Variable(key, FrontEnd::VariableTable::FrontEnd, black::ExternVariable::Kind::Integer).As<std::int32_t>();
        if (!selection || !Queue(name))
        {
            return false;
        }
        *selection = value;
        return true;
    }

    GPointer<const std::int32_t> NativeOption::Integer(std::uint32_t key)
    {
        return Variable(key, FrontEnd::VariableTable::FrontEnd, black::ExternVariable::Kind::Integer).As<const std::int32_t>();
    }

    std::string NativeOption::Text(std::uint32_t key)
    {
        const auto text = Variable(key, FrontEnd::VariableTable::Strings, black::ExternVariable::Kind::WideText).As<const char16_t>();
        return text ? i18n::Message::Upper(i18n::Message::FromUTF16(text.Get())) : std::string();
    }
}
