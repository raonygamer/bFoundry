#include <foundry/apt/Script.hpp>

#include <foundry/black/Black.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/Logger.hpp>

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <string>

namespace foundry::apt
{
    /// Limits on guest argument allocation and prototype lookup.
    namespace
    {
        /// Bounds the walk up an object's prototypes, in case the game's chain is broken.
        constexpr std::uint32_t MostPrototypes = 16;
        constexpr std::uint32_t LeastStage = 256; ///< Minimum guest argument buffer size in bytes.
    }

    Script::~Script()
    {
        GAllocator::Free(stage);
    }

    bool Script::Stage(std::span<const std::string_view> texts, std::span<Text> staged)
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
        if (bytes > stageCapacity)
        {
            const auto capacity = std::max(LeastStage, std::bit_ceil(static_cast<std::uint32_t>(bytes)));
            const GPointer<char> grown = stage ? GAllocator::Reallocate(stage, capacity) : GAllocator::Allocate<char>(capacity);
            if (!grown)
            {
                return false;
            }
            stage = grown;
            stageCapacity = capacity;
        }
        GPointer<char> next = stage;
        for (std::size_t index = 0; index < texts.size(); ++index)
        {
            char* const characters = next.Get();
            std::memcpy(characters, texts[index].data(), texts[index].size());
            characters[texts[index].size()] = '\0';
            staged[index] = next.As<const char>();
            next = next + static_cast<std::ptrdiff_t>(texts[index].size() + 1);
        }
        return true;
    }

    bool Script::SetVariable(std::string_view path, std::string_view text)
    {
        std::array<Text, 2> staged = {};
        if (!black::AptSetVariable || !Stage(std::array{ path, text }, staged))
        {
            return false;
        }
        // void AptSetVariable(const char* path, const char* text), cdecl (0x101790).
        black::AptSetVariable(staged[0], staged[1]);
        return true;
    }

    GPointer<Value> Script::Variable(std::string_view path)
    {
        const GPointer<const EAString> name = names.Intern(path);
        if (!ActionInterpreter::GetVariable || !black::AptGetAnimationAtLevel || !name)
        {
            return nullptr;
        }
        const GPointer<CIH> root = black::AptGetAnimationAtLevel(0);
        if (!root)
        {
            return nullptr;
        }
        // As the game reads a variable by its path at 0x101740: global, from the function's
        // scope, not as a member.
        const GPointer<ActionInterpreter> interpreter = black::gAptActionInterpreter.GetPointer();
        return ActionInterpreter::GetVariable(interpreter, root.As<Value>(), nullptr, name, 1, 1, 0);
    }

    bool Script::SetMember(GPointer<Value> object, std::string_view name, GPointer<Value> value)
    {
        const GPointer<const EAString> key = names.Intern(name);
        if (!ActionInterpreter::SetVariable || !object || !value || !key)
        {
            return false;
        }
        const GPointer<ActionInterpreter> interpreter = black::gAptActionInterpreter.GetPointer();
        return ActionInterpreter::SetVariable(value, key, interpreter, object, 1, 0, 1);
    }

    bool Script::ClearMember(GPointer<Value> object, std::string_view name)
    {
        const GPointer<const EAString> key = names.Intern(name);
        if (!ActionInterpreter::SetVariable || !object || !key)
        {
            return false;
        }
        const GPointer<ActionInterpreter> interpreter = black::gAptActionInterpreter.GetPointer();
        return ActionInterpreter::SetVariable(nullptr, key, interpreter, object, 1, 0, 1);
    }

    bool Script::SetMember(GPointer<Value> object, std::string_view name, std::string_view text)
    {
        const GPointer<String> string = NewString(text);
        return string && SetMember(object, name, string.As<Value>());
    }

    GPointer<String> Script::NewString(std::string_view text)
    {
        std::array<Text, 1> staged = {};
        if (!String::Create || !Stage(std::array{ text }, staged))
        {
            return nullptr;
        }
        return String::Create(staged[0]);
    }

    GPointer<CIH> Script::DuplicateClip(GPointer<CIH> parent, std::string_view target, std::string_view name, std::int32_t depth)
    {
        if (!parent || !Call(target, "duplicateMovieClip", name, std::to_string(depth)))
        {
            return nullptr;
        }
        const GPointer<CIH> copy = Member(parent.As<Value>(), name).As<CIH>();
        return copy && copy->Value.GetType() == ValueType::CharacterSpriteInst ? copy : nullptr;
    }

    GPointer<NativeHash> Script::Members(GPointer<Value> object)
    {
        if (!object || object->GetType() == ValueType::Undefined || !object->Methods || !object->Methods->GetNativeHash)
        {
            return nullptr;
        }
        return object->Methods->GetNativeHash(object);
    }

    GPointer<Value> Script::Member(GPointer<Value> object, std::string_view name)
    {
        for (std::uint32_t depth = 0; object && depth < MostPrototypes; ++depth)
        {
            const GPointer<NativeHash> table = Members(object);
            if (!table)
            {
                return nullptr;
            }
            if (const GPointer<Value> found = table->Find(name))
            {
                return found;
            }
            object = table->Proto;
        }
        return nullptr;
    }
}
