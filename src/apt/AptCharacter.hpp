#pragma once

#include "apt/AptValue.hpp"
#include "game/Address.hpp"

#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>

// Apt's display list: the clips of the movies it plays, as BLACK's (USA default.xbe) lays
// them out. See AptValue.hpp for where the names come from.
namespace blackout::apt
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

    // AptCharacter, what a character instance plays: as far as a sprite's goes.
    struct Character
    {
        Padding<0x24> Unknown0;
        // The length of a frame of a sprite's timeline.
        std::uint32_t FrameMilliseconds;
    };

    static_assert(offsetof(Character, FrameMilliseconds) == 0x24);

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

    // AptCharacterTextInst: a text field's instance data.
    struct TextInst
    {
        CharacterInst Instance;
        EAString TextValue;
        // mVarValue: the variable the field shows.
        EAString VarValue;
        Padding<0x6C - 0x20> Unknown20;
        // eFlags.
        std::uint32_t Flags;

        // Makes the field lay its text out again, as the front end does once it changes the
        // text the field shows.
        void relayout() noexcept
        {
            Flags = (Flags & ~0x1u) | 0x204u;
        }
    };

    static_assert(offsetof(TextInst, VarValue) == 0x1C && offsetof(TextInst, Flags) == 0x6C);

    // AptCIH, a character instance holder: a clip in the display list, a sprite, a text field
    // or a movie, and an ActionScript object.
    struct CIH
    {
        // In Bits: mbIsVisible, whether the clip is drawn.
        static constexpr std::uint32_t VisibleFlag = 0x100000;
        // Data of a clip that has none.
        static constexpr bjit::Address NoData = 0xBAADF00D;

        apt::Value Value;
        EAString MyName;
        apt::Matrix Matrix;
        apt::CXForm CXForm;
        GPointer<CIH> Parent;
        // pData: its instance data, of the kind its type tells.
        bjit::Address Data;
        GPointer<CIH> Prev;
        GPointer<CIH> Next;
        // nDepth in its low 17 bits, signed, then nCreatedOnFrame.
        std::uint32_t DepthBits;
        // nZombieCounter, mbASChange, mbHasClass, mbIsZombie, mbIsVisible, mbInCtor.
        std::uint32_t StateBits;

        std::int32_t depth() const noexcept
        {
            return static_cast<std::int32_t>(DepthBits << 15) >> 15;
        }

        std::string_view name() const noexcept
        {
            return MyName.view();
        }

        bool visible() const noexcept
        {
            return (StateBits & VisibleFlag) != 0;
        }

        void setVisible(bool visible) noexcept
        {
            StateBits = visible ? StateBits | VisibleFlag : StateBits & ~VisibleFlag;
        }

        // A sprite's or a movie's instance data, if it is one.
        GPointer<SpriteInst> sprite() const noexcept;
        // A text field's instance data, if it is one.
        GPointer<TextInst> text() const noexcept;
        // The first of a sprite's or a movie's children, if any.
        GPointer<CIH> firstChild() const noexcept;
        GPointer<CIH> childAtDepth(std::int32_t depth) const noexcept;
        // The child named name, case ignored as ActionScript does.
        GPointer<CIH> child(std::string_view name) const noexcept;
    };

    static_assert(offsetof(CIH, MyName) == 0x08 && offsetof(CIH, Matrix) == 0x0C && offsetof(CIH, CXForm) == 0x24);
    static_assert(offsetof(CIH, Parent) == 0x44 && offsetof(CIH, Data) == 0x48 && offsetof(CIH, Next) == 0x50);
    static_assert(offsetof(CIH, DepthBits) == 0x54 && offsetof(CIH, StateBits) == 0x58);

    // AptAnimationPoolData: Apt's state, while the front end runs it, with the movies loaded
    // in its levels: the front end's menus in level 4 and the loading screen in level 5.
    struct AnimationPool
    {
        static constexpr std::int32_t MenuLevel = 4;
        static constexpr std::int32_t LoadingLevel = 5;

        // gpPool, which _AptGetAnimationAtLevel reads at 0x0F3E23.
        static constexpr game::Address Current{ 0x002EC988 };
        // One once Apt has loaded its movies and runs them.
        static constexpr game::Address Ready{ 0x002ED408 };

        Padding<0x18> Unknown0;
        // displayList: the levels' movies, the first where its state points.
        GPointer<const GPointer<CIH>> Levels;

        // The pool, while the front end has one.
        static GPointer<AnimationPool> current() noexcept;
        static bool ready() noexcept;
        // The movie in level, if one is loaded there.
        GPointer<CIH> level(std::int32_t level) const noexcept;
    };

    static_assert(offsetof(AnimationPool, Levels) == 0x18);
}
