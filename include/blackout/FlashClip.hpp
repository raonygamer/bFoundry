#pragma once
#include <blackout/GPointer.hpp>
#include <blackout/NativeUI.hpp>
#include <blackout/Padding.hpp>

namespace blackout::movie
{
    // Flash sprite list and transform fields in the US executable.
    struct ClipName
    {
        blackout::Padding<8> Header;
        char Text[1];
    };

    struct TextFieldData
    {
        blackout::Padding<0x1c> BeforeVariable;
        blackout::GPointer<ClipName> Variable;
    };

    static_assert(offsetof(TextFieldData, Variable) == 0x1c);

    struct Clip;

    struct ChildList
    {
        blackout::GPointer<Clip> Head;
    };

    struct FrameCommand
    {
        std::uint32_t Type, Flags, Depth, Character;
        blackout::ClipTransform Transform;
    };

    struct TimelineFrame
    {
        std::uint32_t Count;
        blackout::GPointer<blackout::GPointer<FrameCommand>> Commands;
    };

    struct SpriteCharacter
    {
        blackout::Padding<8> Header;
        std::uint32_t Count;
        blackout::GPointer<TimelineFrame> Frames;
        blackout::Padding<0x24 - 0x10> BeforeDuration;
        std::uint32_t FrameMilliseconds;
    };

    struct SpriteData
    {
        blackout::Padding<0x0C> Unknown;
        blackout::GPointer<SpriteCharacter> Character;
        blackout::Padding<8> BeforeFrame;
        std::uint32_t Frame;
        std::uint32_t Flags;
        blackout::Padding<4> BeforeChildren;
        blackout::GPointer<ChildList> Children;
    };

    struct Clip
    {
        blackout::Padding<4> Unknown;
        std::uint32_t ValueFlags;
        blackout::GPointer<ClipName> Name;
        blackout::ClipTransform Transform;
        std::uint32_t Colours[8];
        blackout::GPointer<Clip> Parent;
        blackout::GPointer<SpriteData> Data;
        blackout::Padding<4> BeforeNext;
        blackout::GPointer<Clip> Next;
        std::uint32_t Depth;
        std::uint32_t Flags;
    };

    static_assert(offsetof(SpriteCharacter, FrameMilliseconds) == 0x24);
    static_assert(sizeof(TimelineFrame) == 8 && offsetof(FrameCommand, Transform) == 16);
    static_assert(offsetof(SpriteCharacter, Frames) == 12 && offsetof(SpriteData, Frame) == 0x18);
    static_assert(offsetof(Clip, ValueFlags) == 4 && offsetof(Clip, Transform) == 0x0C);
    static_assert(offsetof(Clip, Data) == 0x48 && offsetof(Clip, Next) == 0x50);
    static_assert(offsetof(Clip, Depth) == 0x54 && offsetof(Clip, Flags) == 0x58);
    static_assert(offsetof(Clip, Colours) == 0x24 && offsetof(SpriteData, Flags) == 0x1C);
    static_assert(offsetof(SpriteData, Children) == 0x24 && offsetof(ChildList, Head) == 0);
    inline constexpr unsigned SpriteType = 0x0D, TextFieldType = 0x0F, MovieType = 0x12, ShownFlag = 0x100000, PlayingFlag = 0x2000000;
    inline constexpr unsigned DefinedFlag = 0x10, TypeShift = 25, FirstClipType = 0x0C, NoData = 0xBAADF00D;
    using ClipHandle = blackout::GPointer<Clip>;

    inline unsigned clipType(ClipHandle clip)
    {
        return clip && (clip->ValueFlags & DefinedFlag) ? clip->ValueFlags >> TypeShift : 0;
    }

    inline blackout::GPointer<SpriteCharacter> character(ClipHandle clip)
    {
        return (clipType(clip) == SpriteType || clipType(clip) == MovieType) && clip->Data && clip->Data.address() != NoData ? clip->Data->Character : blackout::GPointer<SpriteCharacter>{};
    }

    inline ClipHandle firstChild(ClipHandle clip)
    {
        if (!character(clip) || !clip->Data->Children || !clip->Data->Children->Head)
            return {};
        return clip->Data->Children->Head->Next;
    }

    inline int depth(ClipHandle clip)
    {
        return static_cast<std::int32_t>(clip->Depth << 15) >> 15;
    }

    inline ClipHandle childAtDepth(ClipHandle clip, int targetDepth)
    {
        for (auto child = firstChild(clip); child; child = child->Next)
            if (depth(child) == targetDepth)
                return child;
        return {};
    }

    inline bool named(ClipHandle clip)
    {
        return clip->Name && *clip->Name->Text;
    }

    inline void showClip(ClipHandle clip, bool visible)
    {
        if (visible)
            clip->Flags |= ShownFlag;
        else
            clip->Flags &= ~ShownFlag;
    }
}
