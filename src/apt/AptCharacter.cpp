#include <foundry/apt/AptCharacter.hpp>

#include <foundry/black/Black.hpp>

#include <bjit/guest/Memory.hpp>

namespace foundry::apt
{
    /// Traversal limit for linked clips and movie levels.
    namespace
    {
        /// Bounds the walks over a list in case the game's is broken.
        constexpr std::uint32_t MostChildren = 4096;
    }

    GPointer<SpriteInst> CIH::GetSprite() const noexcept
    {
        const ValueType kind = Value.GetType();
        if ((kind != ValueType::CharacterSpriteInst && kind != ValueType::CharacterAnimationInst) || Data == 0 || Data == NoData)
        {
            return nullptr;
        }
        return GPointer<SpriteInst>(Data);
    }

    GPointer<const Character> CIH::GetCharacter() const noexcept
    {
        const GPointer<SpriteInst> data = GetSprite();
        return data ? GPointer<const Character>(data->Instance.Character) : nullptr;
    }

    bool CIH::IsPlaying() const noexcept
    {
        const GPointer<SpriteInst> data = GetSprite();
        return data && data->Instance.Character && (data->Bits & SpriteInst::PlayingFlag) != 0;
    }

    GPointer<TextInst> CIH::GetText() const noexcept
    {
        if (Value.GetType() != ValueType::CharacterTextInst || Data == 0 || Data == NoData)
        {
            return nullptr;
        }
        return GPointer<TextInst>(Data);
    }

    GPointer<CIH> CIH::GetFirstChild() const noexcept
    {
        const GPointer<SpriteInst> data = GetSprite();
        if (!data || !data->Instance.Character || !data->Children || !data->Children->Head)
        {
            return nullptr;
        }
        return data->Children->Head->Next;
    }

    GPointer<CIH> CIH::ChildAtDepth(std::int32_t wanted) const noexcept
    {
        GPointer<CIH> child = GetFirstChild();
        for (std::uint32_t count = 0; child && count < MostChildren; ++count, child = child->Next)
        {
            if (child->GetDepth() == wanted)
            {
                return child->Value.IsCharacter() ? child : nullptr;
            }
        }
        return nullptr;
    }

    GPointer<CIH> CIH::Child(std::string_view wanted) const noexcept
    {
        GPointer<CIH> child = GetFirstChild();
        for (std::uint32_t count = 0; child && count < MostChildren; ++count, child = child->Next)
        {
            if (child->Value.IsCharacter() && SameName(child->GetName(), wanted))
            {
                return child;
            }
        }
        return nullptr;
    }

    GPointer<AnimationPool> AnimationPool::GetCurrent() noexcept
    {
        return *black::gpPool;
    }

    bool AnimationPool::IsReady() noexcept
    {
        return *black::aptReady == 1;
    }

    GPointer<CIH> AnimationPool::Level(std::int32_t wanted) const noexcept
    {
        GPointer<CIH> movie = Levels ? *Levels : nullptr;
        for (std::uint32_t count = 0; movie && count < MostChildren; ++count, movie = movie->Next)
        {
            if (movie->GetDepth() == wanted)
            {
                return movie->Value.GetType() == ValueType::CharacterAnimationInst ? movie : nullptr;
            }
        }
        return nullptr;
    }
}
