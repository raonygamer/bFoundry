#pragma once

#include "game/Address.hpp"

#include <bjit/Memory.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>

// The Flash player BLACK's front end draws its menus with (USA default.xbe): its display
// list of clips and the values its ActionScript works on, as far as the runtime uses them.
namespace blackout::flash
{
    // What pointer points to, or null for a null pointer, whichever way title memory is
    // placed.
    template <typename T>
    T* pointee(bjit::Pointer32<T> pointer) noexcept
    {
        return pointer ? pointer.get() : nullptr;
    }

    // A clip's 2D transform, from its own space to its parent's.
    struct Transform
    {
        float A, B, C, D, X, Y;
    };

    // An interned string: a name or a script string's text, after an 8-byte header.
    struct Name
    {
        std::byte Header[8];
        char Text[1];
    };

    // The variable a text field shows.
    struct TextFieldData
    {
        std::byte Unknown0[0x1C];
        bjit::Pointer32<Name> Variable;
    };

    static_assert(offsetof(TextFieldData, Variable) == 0x1C);

    struct Clip;

    struct ChildList
    {
        // A sentinel, whose Next is the first child.
        bjit::Pointer32<Clip> Head;
    };

    // A sprite's character: its timeline.
    struct SpriteCharacter
    {
        std::byte Unknown0[0x24];
        // The length of a frame of its timeline.
        std::uint32_t FrameMilliseconds;
    };

    static_assert(offsetof(SpriteCharacter, FrameMilliseconds) == 0x24);

    // What a sprite or a movie plays.
    struct SpriteData
    {
        std::byte Unknown0[0x0C];
        bjit::Pointer32<SpriteCharacter> Character;
        std::byte Unknown10[0x18 - 0x10];
        std::uint32_t Frame;
        std::uint32_t Flags;
        std::byte Unknown20[0x24 - 0x20];
        bjit::Pointer32<ChildList> Children;
    };

    static_assert(offsetof(SpriteData, Frame) == 0x18 && offsetof(SpriteData, Flags) == 0x1C && offsetof(SpriteData, Children) == 0x24);

    // The kinds of clip, in a clip's ValueFlags from TypeShift up.
    enum class ClipType : std::uint32_t
    {
        None = 0,
        First = 0x0C,
        Sprite = 0x0D,
        TextField = 0x0F,
        Movie = 0x12,
    };

    // A clip in the display list: a sprite, a text field or a movie, and an ActionScript
    // object, whose script members the player keeps apart (see Script).
    struct Clip
    {
        static constexpr std::uint32_t DefinedFlag = 0x10;
        static constexpr std::uint32_t TypeShift = 25;
        // In Flags: whether the clip is drawn.
        static constexpr std::uint32_t ShownFlag = 0x100000;
        // In its SpriteData's Flags: whether its timeline plays.
        static constexpr std::uint32_t PlayingFlag = 0x2000000;
        // Data of a clip that has none.
        static constexpr bjit::Address NoData = 0xBAADF00D;

        // The object's script methods, whose fourth makes its member table (see Script).
        bjit::Pointer32<const bjit::Address> Methods;
        std::uint32_t ValueFlags;
        bjit::Pointer32<Name> InstanceName;
        flash::Transform Transform;
        std::uint32_t Colours[8];
        bjit::Pointer32<Clip> Parent;
        bjit::Address Data;
        std::byte Unknown4C[0x50 - 0x4C];
        bjit::Pointer32<Clip> Next;
        // In its low 17 bits, signed.
        std::uint32_t PackedDepth;
        std::uint32_t Flags;

        ClipType type() const noexcept
        {
            if (!(ValueFlags & DefinedFlag))
            {
                return ClipType::None;
            }
            const std::uint32_t type = ValueFlags >> TypeShift;
            return type >= static_cast<std::uint32_t>(ClipType::First) && type <= static_cast<std::uint32_t>(ClipType::Movie) ? static_cast<ClipType>(type) : ClipType::None;
        }

        std::int32_t depth() const noexcept
        {
            return static_cast<std::int32_t>(PackedDepth << 15) >> 15;
        }

        std::string_view name() const noexcept
        {
            return InstanceName ? std::string_view(InstanceName->Text) : std::string_view();
        }

        bool shown() const noexcept
        {
            return (Flags & ShownFlag) != 0;
        }

        void show(bool shown) noexcept
        {
            Flags = shown ? Flags | ShownFlag : Flags & ~ShownFlag;
        }

        // What a sprite or a movie plays, if it is one.
        SpriteData* sprite() const noexcept
        {
            const ClipType kind = type();
            if ((kind != ClipType::Sprite && kind != ClipType::Movie) || Data == 0 || Data == NoData)
            {
                return nullptr;
            }
            return bjit::toPointer<SpriteData>(Data);
        }

        // The first of a sprite's or a movie's children, if any.
        Clip* firstChild() const noexcept
        {
            const SpriteData* data = sprite();
            if (!data || !data->Character || !data->Children || !data->Children->Head)
            {
                return nullptr;
            }
            return pointee(data->Children->Head->Next);
        }

        Clip* childAtDepth(std::int32_t wanted) const noexcept;
        // The child named name, case ignored as ActionScript does.
        Clip* child(std::string_view name) const noexcept;
    };

    static_assert(offsetof(Clip, ValueFlags) == 0x04 && offsetof(Clip, Transform) == 0x0C && offsetof(Clip, Colours) == 0x24);
    static_assert(offsetof(Clip, Data) == 0x48 && offsetof(Clip, Next) == 0x50 && offsetof(Clip, PackedDepth) == 0x54 && offsetof(Clip, Flags) == 0x58);

    // A text field's clip data, with the flags that make it lay its text out again.
    struct TextField
    {
        TextFieldData Data;
        std::byte Unknown20[0x6C - sizeof(TextFieldData)];
        std::uint32_t Flags;
    };

    static_assert(offsetof(TextField, Flags) == 0x6C);

    // The front end's Flash player: the movies loaded in its levels, the front end's menus
    // in level 4 and the loading screen in level 5.
    struct Player
    {
        std::byte Unknown0[0x18];
        // A sentinel clip, whose Next is the first of the levels' movies.
        bjit::Pointer32<const bjit::Pointer32<Clip>> Levels;

        // The player, while the front end has one.
        static Player* current() noexcept;
        // Whether the player has loaded its movies and runs them.
        static bool ready() noexcept;
        // The movie in level, if one is loaded there.
        Clip* level(std::int32_t level) const noexcept;
    };

    static_assert(offsetof(Player, Levels) == 0x18);

    inline constexpr std::int32_t MenuLevel = 4;
    inline constexpr std::int32_t LoadingLevel = 5;

    inline constexpr game::Address CurrentPlayer{ 0x002EC988 };
    inline constexpr game::Address PlayerReady{ 0x002ED408 };
}
