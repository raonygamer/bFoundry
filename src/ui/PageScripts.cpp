#include <foundry/ui/PageScripts.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/TextBindings.hpp>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <format>

namespace foundry::ui
{
    namespace
    {
        using fixes::layout::ExternVariable;
        using fixes::layout::FrontEnd;

        FrontEnd* running() noexcept
        {
            FrontEnd* const frontEnd = FrontEnd::current();
            return frontEnd && frontEnd->Ready ? frontEnd : nullptr;
        }

        bool fits(std::string_view text) noexcept
        {
            return text.size() <= PageScripts::MaxLength && std::ranges::all_of(text, [](char character)
            {
                return static_cast<unsigned char>(character) < 0x80;
            });
        }

        // A parameter as the game's setter keeps it, at most MaxLength bytes, cut before a
        // character it would split: the game reads its parameters as UTF-8 (0xBFD30).
        std::string parameterOf(std::string_view text)
        {
            std::size_t length = std::min(text.size(), PageScripts::MaxLength);
            while (length > 0 && length < text.size() && (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80)
            {
                --length;
            }
            return std::string(text.substr(0, length));
        }

        // The most characters of a string read; the game's own reach 256 (0x11A542).
        constexpr std::size_t MaxStringLength = 1024;

        void appendUtf8(std::string& text, std::uint32_t code)
        {
            if (code < 0x80)
            {
                text += static_cast<char>(code);
            }
            else if (code < 0x800)
            {
                text += static_cast<char>(0xC0 | (code >> 6));
                text += static_cast<char>(0x80 | (code & 0x3F));
            }
            else if (code < 0x10000)
            {
                text += static_cast<char>(0xE0 | (code >> 12));
                text += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                text += static_cast<char>(0x80 | (code & 0x3F));
            }
            else
            {
                text += static_cast<char>(0xF0 | (code >> 18));
                text += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
                text += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                text += static_cast<char>(0x80 | (code & 0x3F));
            }
        }

        // Copies text into a game buffer of at least MaxLength + 1 characters, cut as the
        // game's setter cuts it.
        void store(char* buffer, std::string_view text) noexcept
        {
            const std::size_t length = std::min(text.size(), PageScripts::MaxLength);
            std::memcpy(buffer, text.data(), length);
            buffer[length] = '\0';
        }

        bool startsWith(std::string_view name, std::string_view prefix) noexcept
        {
            // As the game's _strnicmp (0xA32DA).
            return name.size() >= prefix.size() && std::ranges::equal(name.substr(0, prefix.size()), prefix, [](char a, char b)
            {
                return (a >= 'a' && a <= 'z' ? a - 32 : a) == (b >= 'a' && b <= 'z' ? b - 32 : b);
            });
        }
    }

    PageScripts::PageScripts(FrontEndUpdate& frontEnd, FrameEnd& frameEnd)
    {
        frontEnd.add("calls to the pages' natives", [this](FrontEnd& current)
        {
            run(current);
        });
        frameEnd.add("dropping calls once the front end goes", [this]
        {
            if (!m_Calls.empty() && !running())
            {
                m_Calls.clear();
            }
        });
    }

    bool PageScripts::available() const noexcept
    {
        return running() != nullptr;
    }

    std::string PageScripts::page() const
    {
        const FrontEnd* const frontEnd = running();
        return frontEnd ? std::string(frontEnd->page()) : std::string();
    }

    bool PageScripts::open(std::string_view page)
    {
        FrontEnd* const frontEnd = running();
        return frontEnd && fits(page) && frontEnd->open(page);
    }

    bool PageScripts::registered(std::string_view native) const
    {
        const FrontEnd* const frontEnd = running();
        if (!frontEnd || native.empty() || !fits(native))
        {
            return false;
        }
        const std::uint32_t hash = game::nameHash(native);
        return std::ranges::any_of(frontEnd->Natives, [hash](const fixes::layout::NativeEntry& entry)
        {
            return entry.Hash == hash && entry.Function;
        });
    }

    bool PageScripts::call(std::string_view native, std::initializer_list<std::string_view> parameters)
    {
        if (parameters.size() > FrontEnd::ParameterCount || !fits(native) || !registered(native))
        {
            return false;
        }
        Call call = { .Native = std::string(native) };
        std::ranges::transform(parameters, call.Parameters.begin(), parameterOf);
        m_Calls.push_back(std::move(call));
        return true;
    }

    void PageScripts::run(FrontEnd& frontEnd)
    {
        // One a frame: the update runs the call after the page's script has had its turn.
        if (m_Calls.empty() || frontEnd.CallPending != 0)
        {
            return;
        }
        const Call& call = m_Calls.front();
        store(frontEnd.FunctionName, call.Native);
        for (std::size_t index = 0; index < call.Parameters.size(); ++index)
        {
            store(frontEnd.Parameters[index].data(), call.Parameters[index]);
        }
        frontEnd.CallPending = 1;
        m_Calls.pop_front();
    }

    ExternVariable* PageScripts::find(FrontEnd& frontEnd, std::string_view name) noexcept
    {
        // The table and the hashed part of the name, as GetExternVariable picks them.
        FrontEnd::VariableTable table = FrontEnd::VariableTable::Other;
        std::string_view hashed = name;
        if (startsWith(name, "HUD"))
        {
            table = FrontEnd::VariableTable::HUD;
            hashed = name.substr(3);
        }
        else if (startsWith(name, "FE"))
        {
            table = FrontEnd::VariableTable::FrontEnd;
        }
        if (!fits(name))
        {
            return nullptr;
        }
        const std::uint32_t hash = game::nameHash(hashed);
        auto& entries = frontEnd.Variables[static_cast<std::size_t>(table)].Entries;
        const auto found = std::ranges::find_if(entries, [hash](const ExternVariable& entry)
        {
            return entry.Hash == hash && entry.Value;
        });
        return found != entries.end() ? &*found : nullptr;
    }

    std::optional<std::string> PageScripts::gameString(std::string_view name)
    {
        if (!black::StringTable::lookup || !black::StringTable::current)
        {
            return std::nullopt;
        }
        const GPointer<const char> text = black::StringTable::lookup.withRegisters({ { bjit::Register::ECX, *black::StringTable::current } }, TextBindings::stringID(name));
        if (!text)
        {
            return std::nullopt;
        }
        return std::string(text.get(), strnlen(text.get(), MaxStringLength));
    }

    std::optional<std::string> PageScripts::string(std::string_view name)
    {
        // The game looks the name's hash up in the Strings table only (0x1185B6).
        FrontEnd* const frontEnd = running();
        if (!frontEnd)
        {
            return std::nullopt;
        }
        const std::uint32_t hash = game::nameHash(name);
        const auto& entries = frontEnd->Variables[static_cast<std::size_t>(FrontEnd::VariableTable::Strings)].Entries;
        const auto found = std::ranges::find_if(entries, [hash](const ExternVariable& entry)
        {
            return entry.Hash == hash && entry.Type == ExternVariable::Kind::WideText && entry.Value;
        });
        if (found == entries.end())
        {
            return std::nullopt;
        }
        const auto* const text = static_cast<const char16_t*>(found->Value.get());
        std::string made;
        for (std::size_t index = 0; index < MaxStringLength && text[index]; ++index)
        {
            std::uint32_t code = text[index];
            if (code >= 0xD800 && code < 0xDC00 && text[index + 1] >= 0xDC00 && text[index + 1] < 0xE000)
            {
                code = 0x10000 + ((code - 0xD800) << 10) + (text[++index] - 0xDC00);
            }
            appendUtf8(made, code);
        }
        return made;
    }

    std::optional<PageScripts::Value> PageScripts::variable(std::string_view name) const
    {
        FrontEnd* const frontEnd = running();
        const ExternVariable* const entry = frontEnd ? find(*frontEnd, name) : nullptr;
        if (!entry)
        {
            return std::nullopt;
        }
        void* const value = entry->Value.get();
        switch (entry->Type)
        {
        case ExternVariable::Kind::Integer:
            return Value(*static_cast<const std::int32_t*>(value));
        case ExternVariable::Kind::Float:
            return Value(*static_cast<const float*>(value));
        case ExternVariable::Kind::Text: {
            const auto* const text = static_cast<const char*>(value);
            return Value(std::string(text, strnlen(text, MaxLength + 1)));
        }
        default:
            return std::nullopt;
        }
    }

    bool PageScripts::setVariable(std::string_view name, const Value& value)
    {
        FrontEnd* const frontEnd = running();
        ExternVariable* const entry = frontEnd ? find(*frontEnd, name) : nullptr;
        if (!entry)
        {
            return false;
        }
        void* const target = entry->Value.get();
        const auto text = [&value]
        {
            if (const auto* number = std::get_if<std::int32_t>(&value))
            {
                return std::format("{}", *number);
            }
            if (const auto* number = std::get_if<float>(&value))
            {
                return std::format("{}", *number);
            }
            return std::get<std::string>(value);
        };
        switch (entry->Type)
        {
        case ExternVariable::Kind::Integer:
            if (const auto* number = std::get_if<float>(&value))
            {
                *static_cast<std::int32_t*>(target) = static_cast<std::int32_t>(*number);
            }
            else if (const auto* integer = std::get_if<std::int32_t>(&value))
            {
                *static_cast<std::int32_t*>(target) = *integer;
            }
            else
            {
                *static_cast<std::int32_t*>(target) = static_cast<std::int32_t>(std::strtol(std::get<std::string>(value).c_str(), nullptr, 10));
            }
            break;
        case ExternVariable::Kind::Float:
            if (const auto* number = std::get_if<float>(&value))
            {
                *static_cast<float*>(target) = *number;
            }
            else if (const auto* integer = std::get_if<std::int32_t>(&value))
            {
                *static_cast<float*>(target) = static_cast<float>(*integer);
            }
            else
            {
                *static_cast<float*>(target) = std::strtof(std::get<std::string>(value).c_str(), nullptr);
            }
            break;
        case ExternVariable::Kind::Text:
            store(static_cast<char*>(target), text());
            break;
        default:
            return false;
        }
        ++entry->Accesses;
        return true;
    }
}
