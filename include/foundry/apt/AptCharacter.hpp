#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptValue.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace black
{
    struct Font;
}

// Apt's display list: the clips of the movies it plays, as BLACK's (USA default.xbe) lays
// them out. See AptValue.hpp for where the names come from.
namespace foundry::apt
{
    // AptMatrix: a clip's 2D transform, from its own space to its parent's.
    struct Matrix
    {
        float A, B, C, D, X, Y;
    };

    // AptCXForm: a clip's colour transform.
    struct CXForm
    {
        std::uint32_t Words[8];
    };

    static_assert(sizeof(Matrix) == 0x18 && sizeof(CXForm) == 0x20);

    // A clip's extent, in the space of the matrix it is measured through.
    struct Bounds
    {
        float Left = 0.f, Top = 0.f, Right = 0.f, Bottom = 0.f;

        bool IsValid() const noexcept
        {
            return Right > Left && Bottom > Top;
        }
    };

    static_assert(sizeof(Bounds) == 0x10);

    // One of the commands a frame of a sprite's timeline runs as it is reached: a
    // PlaceObject places a character at a depth, with a matrix where its flags say so; an
    // action runs ActionScript. As the menus' timelines hold them: the selector's frames
    // place its parts at their odd depths with matrices that match the parts as played.
    struct FrameCommand
    {
        static constexpr std::uint32_t ActionType = 1;
        static constexpr std::uint32_t PlaceObjectType = 3;
        // In a PlaceObject's Flags: Transform is set.
        static constexpr std::uint32_t HasMatrix = 4;

        std::uint32_t Type;
        std::uint32_t Flags;
        std::uint32_t Depth;
        std::uint32_t Character;
        Matrix Transform;

        bool PlacesWithMatrix() const noexcept
        {
            return Type == PlaceObjectType && (Flags & HasMatrix) != 0;
        }
    };

    static_assert(offsetof(FrameCommand, Depth) == 0x08 && offsetof(FrameCommand, Transform) == 0x10);

    // A frame of a sprite's timeline: the commands it runs.
    struct TimelineFrame
    {
        std::uint32_t Count;
        GPointer<const GPointer<const FrameCommand>> Commands;
    };

    static_assert(sizeof(TimelineFrame) == 8);

    // AptCharacter, what a character instance plays: as far as a sprite's goes.
    struct Character
    {
        Padding<0x08> Unknown0;
        // A sprite's timeline: its frames.
        std::uint32_t Count;
        GPointer<const TimelineFrame> Frames;
        Padding<0x24 - 0x10> Unknown10;
        // The length of a frame of a sprite's timeline.
        std::uint32_t FrameMilliseconds;

        // Runs visit(frame, command) for each PlaceObject command with a matrix in the
        // first limit frames, in order, until it returns false.
        template <typename Visitor>
        void VisitPlacements(std::uint32_t limit, Visitor visit) const
        {
            for (std::uint32_t frame = 0; Frames && frame < Count && frame < limit; ++frame)
            {
                const TimelineFrame& commands = Frames[frame];
                for (std::uint32_t index = 0; commands.Commands && index < commands.Count; ++index)
                {
                    const GPointer<const FrameCommand> command = commands.Commands[index];
                    if (command && command->PlacesWithMatrix() && !visit(frame, *command))
                    {
                        return;
                    }
                }
            }
        }
    };

    static_assert(offsetof(Character, Count) == 0x08 && offsetof(Character, Frames) == 0x0C && offsetof(Character, FrameMilliseconds) == 0x24);

    struct CIH;

    // AptDisplayListState, as a sprite's: a sentinel clip, whose Next is the first child.
    struct DisplayListState
    {
        GPointer<CIH> Head;
    };

    // AptCharacterInst: a clip's instance data. BLACK's has its character at 0x0C, where
    // Castaway's has it at 0x08.
    struct CharacterInst
    {
        Padding<0x0C> Unknown0;
        GPointer<apt::Character> Character;
        Padding<0x18 - 0x10> Unknown10;
    };

    static_assert(sizeof(CharacterInst) == 0x18);

    // AptCharacterSpriteInstBase: a sprite's or a movie's instance data.
    struct SpriteInst
    {
        // In Bits: bIsPlaying, whether its timeline plays.
        static constexpr std::uint32_t PlayingFlag = 0x2000000;

        CharacterInst Instance;
        std::uint32_t Frame;
        // nObjectClipActions, then bJustLoaded, bIsPlaying and nIsCustomControl.
        std::uint32_t Bits;
        Padding<0x24 - 0x20> Unknown20;
        // displayList: its children.
        GPointer<DisplayListState> Children;
    };

    static_assert(offsetof(SpriteInst, Frame) == 0x18 && offsetof(SpriteInst, Bits) == 0x1C && offsetof(SpriteInst, Children) == 0x24);

    // A text field's first line, as the field lays its text out: in the field's own space.
    // The line's glyphs hang from its top, as Draw2D::text places them, at the font's scale
    // times Size; Height is the layout's, shorter than the capitals of the menus' font.
    struct TextLine
    {
        float Left;
        float Top;
        float Width;
        float Height;
        GPointer<const char16_t> Text;
        GPointer<const black::Font> Face;
        Padding<0x8> Unknown18;
        float Size;
    };

    static_assert(offsetof(TextLine, Face) == 0x14 && offsetof(TextLine, Size) == 0x20);

    // A text field's layout of its text, as far as its first line goes.
    struct TextLayout
    {
        Padding<0x10> Unknown0;
        GPointer<const TextLine> Line;
    };

    static_assert(offsetof(TextLayout, Line) == 0x10);

    // AptCharacterTextInst: a text field's instance data.
    struct TextInst
    {
        CharacterInst Instance;
        EAString TextValue;
        // mVarValue: the variable the field shows.
        EAString VarValue;
        // Its text, laid out, once it has been.
        GPointer<const TextLayout> Layout;
        Padding<0x6C - 0x24> Unknown24;
        // eFlags.
        std::uint32_t Flags;

        // Makes the field lay its text out again, as the front end does once it changes the
        // text the field shows.
        void Relayout() noexcept
        {
            Flags = (Flags & ~0x1u) | 0x204u;
        }
    };

    static_assert(offsetof(TextInst, VarValue) == 0x1C && offsetof(TextInst, Layout) == 0x20 && offsetof(TextInst, Flags) == 0x6C);

    // AptCIH, a character instance holder: a clip in the display list, a sprite, a text field
    // or a movie, and an ActionScript object.
    struct FOUNDRY_API CIH
    {
        // In Bits: mbIsVisible, whether the clip is drawn.
        static constexpr std::uint32_t VisibleFlag = 0x100000;
        // Data of a clip that has none.
        static constexpr bjit::guest::Address NoData = 0xBAADF00D;

        apt::Value Value;
        EAString MyName;
        apt::Matrix Matrix;
        apt::CXForm CXForm;
        GPointer<CIH> Parent;
        // pData: its instance data, of the kind its type tells.
        bjit::guest::Address Data;
        GPointer<CIH> Prev;
        GPointer<CIH> Next;
        // nDepth in its low 17 bits, signed, then nCreatedOnFrame.
        std::uint32_t DepthBits;
        // nZombieCounter, mbASChange, mbHasClass, mbIsZombie, mbIsVisible, mbInCtor.
        std::uint32_t StateBits;

        std::int32_t GetDepth() const noexcept
        {
            return static_cast<std::int32_t>(DepthBits << 15) >> 15;
        }

        std::string_view GetName() const noexcept
        {
            return MyName.GetView();
        }

        bool IsVisible() const noexcept
        {
            return (StateBits & VisibleFlag) != 0;
        }

        void SetVisible(bool visible) noexcept
        {
            StateBits = visible ? StateBits | VisibleFlag : StateBits & ~VisibleFlag;
        }

        // A sprite's or a movie's instance data, if it is one.
        GPointer<SpriteInst> GetSprite() const noexcept;
        // What a sprite or a movie plays, if it is one.
        GPointer<const Character> GetCharacter() const noexcept;
        // Whether a sprite's or a movie's timeline plays.
        bool IsPlaying() const noexcept;
        // A text field's instance data, if it is one.
        GPointer<TextInst> GetText() const noexcept;
        // The first of a sprite's or a movie's children, if any.
        GPointer<CIH> GetFirstChild() const noexcept;
        GPointer<CIH> ChildAtDepth(std::int32_t depth) const noexcept;
        // The child named name, case ignored as ActionScript does.
        GPointer<CIH> Child(std::string_view name) const noexcept;

        // The bounds of the clip in ECX, as drawn in its parent's space, into the four
        // floats at EAX: left, top, right and bottom.
        static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Bounds>>, InRegister<bjit::guest::Register::ECX, GPointer<CIH>>)>::Resolved MeasureBounds;
    };

    static_assert(offsetof(CIH, MyName) == 0x08 && offsetof(CIH, Matrix) == 0x0C && offsetof(CIH, CXForm) == 0x24);
    static_assert(offsetof(CIH, Parent) == 0x44 && offsetof(CIH, Data) == 0x48 && offsetof(CIH, Next) == 0x50);
    static_assert(offsetof(CIH, DepthBits) == 0x54 && offsetof(CIH, StateBits) == 0x58);

    // AptAnimationPoolData: Apt's state, while the front end runs it, with the movies loaded
    // in its levels: the front end's menus in level 4 and the loading screen in level 5.
    struct FOUNDRY_API AnimationPool
    {
        static constexpr std::int32_t MenuLevel = 4;
        static constexpr std::int32_t LoadingLevel = 5;

        Padding<0x18> Unknown0;
        // displayList: the levels' movies, the first where its state points.
        GPointer<const GPointer<CIH>> Levels;

        // The pool, while the front end has one.
        static GPointer<AnimationPool> GetCurrent() noexcept;
        static bool IsReady() noexcept;
        // Runs the actions queued in the pool's action queue.
        static GFunction<void(GPointer<AnimationPool>)>::Resolved RunActions;
        // The movie in level, if one is loaded there.
        GPointer<CIH> Level(std::int32_t level) const noexcept;
    };

    static_assert(offsetof(AnimationPool, Levels) == 0x18);
}
