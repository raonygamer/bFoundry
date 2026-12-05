#include <blackout/apt/AptCharacter.hpp>

#include <bjit/Memory.hpp>

namespace blackout::apt
{
    namespace
    {
        // Bounds the walks over a list in case the game's is broken.
        constexpr std::uint32_t MostChildren = 4096;
    }

    GPointer<SpriteInst> CIH::sprite() const noexcept
    {
        const ValueType kind = Value.type();
        if ((kind != ValueType::CharacterSpriteInst && kind != ValueType::CharacterAnimationInst) || Data == 0 || Data == NoData)
        {
            return nullptr;
        }
        return GPointer<SpriteInst>(Data);
    }

    GPointer<const Character> CIH::character() const noexcept
    {
        const GPointer<SpriteInst> data = sprite();
        return data ? GPointer<const Character>(data->Instance.Character) : nullptr;
    }

    bool CIH::playing() const noexcept
    {
        const GPointer<SpriteInst> data = sprite();
        return data && data->Instance.Character && (data->Bits & SpriteInst::PlayingFlag) != 0;
    }

    GPointer<TextInst> CIH::text() const noexcept
    {
        if (Value.type() != ValueType::CharacterTextInst || Data == 0 || Data == NoData)
        {
            return nullptr;
        }
        return GPointer<TextInst>(Data);
    }

    GPointer<CIH> CIH::firstChild() const noexcept
    {
        const GPointer<SpriteInst> data = sprite();
        if (!data || !data->Instance.Character || !data->Children || !data->Children->Head)
        {
            return nullptr;
        }
        return data->Children->Head->Next;
    }

    GPointer<CIH> CIH::childAtDepth(std::int32_t wanted) const noexcept
    {
        GPointer<CIH> child = firstChild();
        for (std::uint32_t count = 0; child && count < MostChildren; ++count, child = child->Next)
        {
            if (child->depth() == wanted)
            {
                return child->Value.isCharacter() ? child : nullptr;
            }
        }
        return nullptr;
    }

    GPointer<CIH> CIH::child(std::string_view wanted) const noexcept
    {
        GPointer<CIH> child = firstChild();
        for (std::uint32_t count = 0; child && count < MostChildren; ++count, child = child->Next)
        {
            if (child->Value.isCharacter() && sameName(child->name(), wanted))
            {
                return child;
            }
        }
        return nullptr;
    }

    GPointer<AnimationPool> AnimationPool::current() noexcept
    {
        return bjit::load<GPointer<AnimationPool>>(Current);
    }

    bool AnimationPool::ready() noexcept
    {
        return bjit::load<std::uint32_t>(Ready) == 1;
    }

    GPointer<CIH> AnimationPool::level(std::int32_t wanted) const noexcept
    {
        GPointer<CIH> movie = Levels ? *Levels : nullptr;
        for (std::uint32_t count = 0; movie && count < MostChildren; ++count, movie = movie->Next)
        {
            if (movie->depth() == wanted)
            {
                return movie->Value.type() == ValueType::CharacterAnimationInst ? movie : nullptr;
            }
        }
        return nullptr;
    }
}
