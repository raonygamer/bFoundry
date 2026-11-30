#pragma once
#include <blackout/GPointer.hpp>
#include <blackout/NativeUI.hpp>
#include <blackout/Padding.hpp>

namespace ui {
// Flash sprite list and transform fields in the US executable.
struct Clip;
struct ChildList { blackout::GPointer<Clip> Head; };
struct SpriteData {
    blackout::Padding<0x24> Unknown;
    blackout::GPointer<ChildList> Children;
};
struct Clip {
    blackout::Padding<4> Unknown;
    std::uint32_t ValueFlags;
    blackout::GPointer<char> Name;
    blackout::ClipTransform Transform;
    blackout::Padding<0x48 - 0x24> BeforeData;
    blackout::GPointer<SpriteData> Data;
    blackout::Padding<4> BeforeNext;
    blackout::GPointer<Clip> Next;
    std::uint32_t Depth;
    std::uint32_t Flags;
};
static_assert(offsetof(Clip, ValueFlags) == 4 && offsetof(Clip, Transform) == 0x0C);
static_assert(offsetof(Clip, Data) == 0x48 && offsetof(Clip, Next) == 0x50);
static_assert(offsetof(Clip, Depth) == 0x54 && offsetof(Clip, Flags) == 0x58);
static_assert(offsetof(SpriteData, Children) == 0x24 && offsetof(ChildList, Head) == 0);
}
