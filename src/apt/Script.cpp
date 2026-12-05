#include <blackout/apt/Script.hpp>

#include <blackout/GAllocator.hpp>
#include <blackout/Logger.hpp>

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <string>

namespace blackout::apt
{
    namespace
    {
        // Bounds the walk up an object's prototypes, in case the game's chain is broken.
        constexpr std::uint32_t MostPrototypes = 16;
        constexpr std::uint32_t LeastStage = 256;

        const GSymbol* functionSymbol(const GSymbolTable& symbols, std::string_view alias)
        {
            const GSymbol* const symbol = symbols.find(alias);
            if (!symbol || symbol->kind() != SymbolKind::Function)
            {
                Logger::warn("ActionScript calls need {}, which is not named", alias);
                return nullptr;
            }
            return symbol;
        }

        template <typename Signature>
        GFunction<Signature> function(const GSymbolTable& symbols, std::string_view alias)
        {
            const GSymbol* const symbol = functionSymbol(symbols, alias);
            return symbol ? symbol->function<Signature>() : nullptr;
        }
    }

    Script::Script(const GSymbolTable& symbols) :
        m_SetVariable(function<SetVariable>(symbols, "AptActionInterpreter::setVariable")),
        m_GetVariable(function<GetVariable>(symbols, "AptActionInterpreter::getVariable")),
        m_CallFunction(functionSymbol(symbols, "AptCallFunction")),
        m_CreateString(function<CreateString>(symbols, "AptString::Create")),
        m_SetVariableText(function<SetVariableText>(symbols, "AptSetVariable")),
        m_AnimationAtLevel(function<AnimationAtLevel>(symbols, "_AptGetAnimationAtLevel"))
    {
    }

    Script::~Script()
    {
        GAllocator::free(m_Stage);
    }

    bool Script::stage(std::span<const std::string_view> texts, std::span<Text> staged)
    {
        std::uint64_t bytes = 0;
        for (const std::string_view text : texts)
        {
            bytes += text.size() + 1;
        }
        if (bytes > std::numeric_limits<std::uint16_t>::max())
        {
            return false;
        }
        if (bytes > m_StageCapacity)
        {
            const auto capacity = std::max(LeastStage, std::bit_ceil(static_cast<std::uint32_t>(bytes)));
            const GPointer<char> grown = m_Stage ? GAllocator::reallocate(m_Stage, capacity) : GAllocator::allocate<char>(capacity);
            if (!grown)
            {
                return false;
            }
            m_Stage = grown;
            m_StageCapacity = capacity;
        }
        GPointer<char> next = m_Stage;
        for (std::size_t index = 0; index < texts.size(); ++index)
        {
            char* const characters = next.get();
            std::memcpy(characters, texts[index].data(), texts[index].size());
            characters[texts[index].size()] = '\0';
            staged[index] = next.as<const char>();
            next = next + static_cast<std::ptrdiff_t>(texts[index].size() + 1);
        }
        return true;
    }

    bool Script::setVariable(std::string_view path, std::string_view text)
    {
        std::array<Text, 2> staged = {};
        if (!m_SetVariableText || !stage(std::array{ path, text }, staged))
        {
            return false;
        }
        // void AptSetVariable(const char* path, const char* text), cdecl (0x101790).
        m_SetVariableText(staged[0], staged[1]);
        return true;
    }

    GPointer<Value> Script::variable(std::string_view path)
    {
        const GPointer<const EAString> name = m_Names.intern(path);
        if (!m_GetVariable || !m_AnimationAtLevel || !name)
        {
            return nullptr;
        }
        const GPointer<CIH> root = m_AnimationAtLevel.withRegisters({ { bjit::Register::EAX, 0 } });
        if (!root)
        {
            return nullptr;
        }
        // As the game reads a variable by its path at 0x101740: global, from the function's
        // scope, not as a member.
        const auto interpreter = static_cast<bjit::Address>(ActionInterpreter::Global);
        return m_GetVariable.withRegisters({ { bjit::Register::ECX, interpreter } }, root.as<Value>(), nullptr, name, 1, 1, 0);
    }

    bool Script::setMember(GPointer<Value> object, std::string_view name, GPointer<Value> value)
    {
        const GPointer<const EAString> key = m_Names.intern(name);
        if (!m_SetVariable || !object || !value || !key)
        {
            return false;
        }
        const GPointer<ActionInterpreter> interpreter(ActionInterpreter::Global);
        return m_SetVariable.withRegisters({ { bjit::Register::EAX, value.address() }, { bjit::Register::EDX, key.address() } }, interpreter, object, 1, 0, 1);
    }

    bool Script::clearMember(GPointer<Value> object, std::string_view name)
    {
        const GPointer<const EAString> key = m_Names.intern(name);
        if (!m_SetVariable || !object || !key)
        {
            return false;
        }
        const GPointer<ActionInterpreter> interpreter(ActionInterpreter::Global);
        return m_SetVariable.withRegisters({ { bjit::Register::EAX, 0 }, { bjit::Register::EDX, key.address() } }, interpreter, object, 1, 0, 1);
    }

    bool Script::setMember(GPointer<Value> object, std::string_view name, std::string_view text)
    {
        const GPointer<String> string = newString(text);
        return string && setMember(object, name, string.as<Value>());
    }

    GPointer<String> Script::newString(std::string_view text)
    {
        std::array<Text, 1> staged = {};
        if (!m_CreateString || !stage(std::array{ text }, staged))
        {
            return nullptr;
        }
        return m_CreateString(staged[0]);
    }

    GPointer<CIH> Script::duplicateClip(GPointer<CIH> parent, std::string_view target, std::string_view name, std::int32_t depth)
    {
        if (!parent || !call(target, "duplicateMovieClip", name, std::to_string(depth)))
        {
            return nullptr;
        }
        const GPointer<CIH> copy = member(parent.as<Value>(), name).as<CIH>();
        return copy && copy->Value.type() == ValueType::CharacterSpriteInst ? copy : nullptr;
    }

    GPointer<NativeHash> Script::members(GPointer<Value> object)
    {
        if (!object || object->type() == ValueType::Undefined || !object->Methods || !object->Methods->GetNativeHash)
        {
            return nullptr;
        }
        return object->Methods->GetNativeHash.withRegisters({ { bjit::Register::ECX, object.address() } });
    }

    GPointer<Value> Script::member(GPointer<Value> object, std::string_view name)
    {
        for (std::uint32_t depth = 0; object && depth < MostPrototypes; ++depth)
        {
            const GPointer<NativeHash> table = members(object);
            if (!table)
            {
                return nullptr;
            }
            if (const GPointer<Value> found = table->find(name))
            {
                return found;
            }
            object = table->Proto;
        }
        return nullptr;
    }
}
