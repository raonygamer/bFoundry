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

/// EA's Apt player, its ActionScript values, movie resources and live display list.
///
/// @note Apt's display list: the clips of the movies it plays, as BLACK's (USA default.xbe) lays them out. See
///       AptValue.hpp for where the names come from.
namespace foundry::apt
{
    /// AptMatrix: a clip's 2D transform, from its own space to its parent's.
    struct Matrix
    {
        float A, ///< Contribution of local X to parent X.
            B,   ///< Contribution of local X to parent Y.
            C,   ///< Contribution of local Y to parent X.
            D,   ///< Contribution of local Y to parent Y.
            X,   ///< Horizontal translation.
            Y;   ///< Vertical translation.
    };

    /// AptCXForm: a clip's colour transform.
    struct CXForm
    {
        std::uint32_t Words[8]; ///< Packed components of the colour multiplier and offset.
    };

    static_assert(sizeof(Matrix) == 0x18 && sizeof(CXForm) == 0x20);

    /// A clip's extent, in the space of the matrix it is measured through.
    struct Bounds
    {
        float Left = 0.f, ///< Minimum horizontal coordinate.
            Top = 0.f,    ///< Minimum vertical coordinate.
            Right = 0.f,  ///< Maximum horizontal coordinate.
            Bottom = 0.f; ///< Maximum vertical coordinate.

        /// Tests for a nonempty rectangle.
        ///
        /// @return True if both extents are positive.
        bool IsValid() const noexcept
        {
            return Right > Left && Bottom > Top;
        }
    };

    static_assert(sizeof(Bounds) == 0x10);

    /// Operation executed when a sprite enters a frame.
    ///
    /// @note One of the commands a frame of a sprite's timeline runs as it is reached: a PlaceObject places a
    ///       character at a depth, with a matrix where its flags say so; an action runs ActionScript. As the
    ///       menus' timelines hold them: the selector's frames place its parts at their odd depths with matrices
    ///       that match the parts as played.
    struct FrameCommand
    {
        static constexpr std::uint32_t ActionType = 1;      ///< Executes the frame's ActionScript.
        static constexpr std::uint32_t PlaceObjectType = 3; ///< Places or changes a character in the display list.
        /// In a PlaceObject's Flags: Transform is set.
        static constexpr std::uint32_t HasMatrix = 4;

        std::uint32_t Type;      ///< Discriminator identifying the command layout.
        std::uint32_t Flags;     ///< Apt eFlags controlling layout and updates.
        std::uint32_t Depth;     ///< Display list position affected by a placement.
        std::uint32_t Character; ///< Movie index of the character to place.
        Matrix Transform;        ///< Local transform supplied when HasMatrix is set.

        /// Checks that Transform belongs to this command.
        ///
        /// @return True only for a placement carrying a matrix.
        bool PlacesWithMatrix() const noexcept
        {
            return Type == PlaceObjectType && (Flags & HasMatrix) != 0;
        }
    };

    static_assert(offsetof(FrameCommand, Depth) == 0x08 && offsetof(FrameCommand, Transform) == 0x10);

    /// A frame of a sprite's timeline: the commands it runs.
    struct TimelineFrame
    {
        std::uint32_t Count;                                   ///< Number of commands executed on this frame.
        GPointer<const GPointer<const FrameCommand>> Commands; ///< Ordered pointers into the movie data.
    };

    static_assert(sizeof(TimelineFrame) == 8);

    /// AptCharacter, what a character instance plays: as far as a sprite's goes.
    struct Character
    {
        Padding<0x08> Unknown0; ///< Unmapped bytes before Count.
        /// A sprite's timeline: its frames.
        std::uint32_t Count;
        GPointer<const TimelineFrame> Frames; ///< Timeline entries in playback order.
        Padding<0x24 - 0x10> Unknown10;       ///< Unmapped bytes before FrameMilliseconds.
        /// The length of a frame of a sprite's timeline.
        std::uint32_t FrameMilliseconds;

        /// Visits matrix placements in timeline order, skipping null commands and stopping when @p visit returns
        /// false.
        ///
        /// @tparam Visitor Predicate accepting a zero-based frame number and a borrowed FrameCommand.
        /// @param limit Maximum number of frames to inspect, capped at Count.
        /// @param visit Callback invoked synchronously for each matching command.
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

    /// AptDisplayListState, as a sprite's: a sentinel clip, whose Next is the first child.
    struct DisplayListState
    {
        GPointer<CIH> Head; ///< Sentinel preceding the first child.
    };

    /// Instance header shared by clips.
    ///
    /// @note AptCharacterInst: a clip's instance data. BLACK's has its character at 0x0C, where Castaway's has it
    ///       at 0x08.
    struct CharacterInst
    {
        Padding<0x0C> Unknown0;             ///< Unmapped bytes before Character.
        GPointer<apt::Character> Character; ///< Definition played by this instance.
        Padding<0x18 - 0x10> Unknown10;     ///< Unmapped bytes to the end of CharacterInst.
    };

    static_assert(sizeof(CharacterInst) == 0x18);

    /// AptCharacterSpriteInstBase: a sprite's or a movie's instance data.
    struct SpriteInst
    {
        /// In Bits: bIsPlaying, whether its timeline plays.
        static constexpr std::uint32_t PlayingFlag = 0x2000000;

        CharacterInst Instance; ///< Shared instance data preceding sprite state.
        std::uint32_t Frame;    ///< Position in this sprite's timeline.
        /// NObjectClipActions, then bJustLoaded, bIsPlaying and nIsCustomControl.
        std::uint32_t Bits;
        Padding<0x24 - 0x20> Unknown20; ///< Unmapped bytes before Children.
        /// DisplayList: its children.
        GPointer<DisplayListState> Children;
    };

    static_assert(offsetof(SpriteInst, Frame) == 0x18 && offsetof(SpriteInst, Bits) == 0x1C && offsetof(SpriteInst, Children) == 0x24);

    /// A text field's first line, as the field lays its text out: in the field's own space. The line's glyphs
    /// hang from its top, as Draw2D::text places them, at the font's scale times Size; Height is the layout's,
    /// shorter than the capitals of the menus' font.
    struct TextLine
    {
        float Left;                       ///< Horizontal start of the line in the field.
        float Top;                        ///< Vertical origin for drawing glyphs.
        float Width;                      ///< Horizontal extent of the laid-out text.
        float Height;                     ///< Layout height, which can be less than the glyph height.
        GPointer<const char16_t> Text;    ///< UTF-16 characters drawn on this line.
        GPointer<const black::Font> Face; ///< Game bitmap font selected for the line.
        Padding<0x8> Unknown18;           ///< Unmapped bytes before Size.
        float Size;                       ///< Multiplier applied to the font's scale.
    };

    static_assert(offsetof(TextLine, Face) == 0x14 && offsetof(TextLine, Size) == 0x20);

    /// A text field's layout of its text, as far as its first line goes.
    struct TextLayout
    {
        Padding<0x10> Unknown0;        ///< Unmapped bytes before Line.
        GPointer<const TextLine> Line; ///< First line produced by layout.
    };

    static_assert(offsetof(TextLayout, Line) == 0x10);

    /// AptCharacterTextInst: a text field's instance data.
    struct TextInst
    {
        CharacterInst Instance; ///< Shared instance data preceding field state.
        EAString TextValue;     ///< String held by the field itself.
        /// MVarValue: the variable the field shows.
        EAString VarValue;
        /// Its text, laid out, once it has been.
        GPointer<const TextLayout> Layout;
        Padding<0x6C - 0x24> Unknown24; ///< Unmapped bytes before Flags.
        /// Apt eFlags controlling layout and updates.
        std::uint32_t Flags;

        /// Marks the field for layout after a change of text.
        ///
        /// @note The front end clears bit 0 and sets 0x204 on a text update.
        void Relayout() noexcept
        {
            Flags = (Flags & ~0x1u) | 0x204u;
        }
    };

    static_assert(offsetof(TextInst, VarValue) == 0x1C && offsetof(TextInst, Layout) == 0x20 && offsetof(TextInst, Flags) == 0x6C);

    /// AptCIH, a character instance holder: a clip in the display list, a sprite, a text field or a movie, and an
    /// ActionScript object.
    struct FOUNDRY_API CIH
    {
        /// In Bits: mbIsVisible, whether the clip is drawn.
        static constexpr std::uint32_t VisibleFlag = 0x100000;
        /// Data of a clip that has none.
        static constexpr bjit::guest::Address NoData = 0xBAADF00D;

        apt::Value Value;     ///< ActionScript view of the clip.
        EAString MyName;      ///< Instance name used for script paths.
        apt::Matrix Matrix;   ///< Transform to the parent's coordinate space.
        apt::CXForm CXForm;   ///< Colour change applied when drawing the clip.
        GPointer<CIH> Parent; ///< Enclosing clip, if any.
        /// PData: its instance data, of the kind its type tells.
        bjit::guest::Address Data;
        GPointer<CIH> Prev; ///< Previous entry in the display list.
        GPointer<CIH> Next; ///< Following entry in the display list.
        /// NDepth in its low 17 bits, signed, then nCreatedOnFrame.
        std::uint32_t DepthBits;
        /// NZombieCounter, mbASChange, mbHasClass, mbIsZombie, mbIsVisible, mbInCtor.
        std::uint32_t StateBits;

        /// Extracts the signed nDepth value.
        ///
        /// @return The low 17 bits of DepthBits, sign extended.
        std::int32_t GetDepth() const noexcept
        {
            return static_cast<std::int32_t>(DepthBits << 15) >> 15;
        }

        /// Reads the instance name.
        ///
        /// @return A view of Apt storage until the name changes or the clip is released.
        std::string_view GetName() const noexcept
        {
            return MyName.GetView();
        }

        /// Tests this clip's visibility bit.
        ///
        /// @return True when visible locally, irrespective of ancestors.
        bool IsVisible() const noexcept
        {
            return (StateBits & VisibleFlag) != 0;
        }

        /// Changes only this clip's mbIsVisible flag.
        ///
        /// @param visible Whether Apt should draw the clip.
        void SetVisible(bool visible) noexcept
        {
            StateBits = visible ? StateBits | VisibleFlag : StateBits & ~VisibleFlag;
        }

        /// Resolves pData for a sprite or animation.
        ///
        /// @return The borrowed instance, or null for other types and missing or sentinel data.
        GPointer<SpriteInst> GetSprite() const noexcept;
        /// Follows a sprite or movie instance to its definition.
        ///
        /// @return The borrowed character, or null if the link is absent or this clip has no sprite.
        GPointer<const Character> GetCharacter() const noexcept;
        /// Checks the sprite's playback flag.
        ///
        /// @return True only for a sprite or movie with a character whose timeline is playing.
        bool IsPlaying() const noexcept;
        /// Resolves pData for an editable text field.
        ///
        /// @return The borrowed instance, or null for other types and missing or sentinel data.
        GPointer<TextInst> GetText() const noexcept;
        /// Skips the sentinel of a sprite's display list.
        ///
        /// @return The first child, or null for an empty, absent or incomplete list.
        GPointer<CIH> GetFirstChild() const noexcept;
        /// Searches up to 4096 entries in display order.
        ///
        /// @param depth Signed display depth, including any ActionScript depth bias.
        /// @return The character at the first matching depth, or null if absent or not a character.
        GPointer<CIH> ChildAtDepth(std::int32_t depth) const noexcept;
        /// Searches up to 4096 entries, ignoring case as ActionScript does.
        ///
        /// @param name Instance name under this clip.
        /// @return The first matching character, or null when absent.
        GPointer<CIH> Child(std::string_view name) const noexcept;

        /// Measures a clip in its parent's space.
        ///
        /// @note The bounds of the clip in ECX, as drawn in its parent's space, into the four floats at EAX:
        ///       left, top, right and bottom.
        static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Bounds>>, InRegister<bjit::guest::Register::ECX, GPointer<CIH>>)>::Resolved MeasureBounds;
    };

    static_assert(offsetof(CIH, MyName) == 0x08 && offsetof(CIH, Matrix) == 0x0C && offsetof(CIH, CXForm) == 0x24);
    static_assert(offsetof(CIH, Parent) == 0x44 && offsetof(CIH, Data) == 0x48 && offsetof(CIH, Next) == 0x50);
    static_assert(offsetof(CIH, DepthBits) == 0x54 && offsetof(CIH, StateBits) == 0x58);

    /// AptAnimationPoolData while the front end is running.
    ///
    /// @note AptAnimationPoolData: Apt's state, while the front end runs it, with the movies loaded in its
    ///       levels: the front end's menus in level 4 and the loading screen in level 5.
    struct FOUNDRY_API AnimationPool
    {
        static constexpr std::int32_t MenuLevel = 4;    ///< Depth occupied by the active menu.
        static constexpr std::int32_t LoadingLevel = 5; ///< Depth occupied by the loading screen.

        Padding<0x18> Unknown0; ///< Unmapped bytes before Levels.
        /// DisplayList: the levels' movies, the first where its state points.
        GPointer<const GPointer<CIH>> Levels;

        /// Reads the resolved gpPool cell.
        ///
        /// @return Apt's pool, or null while the front end has none.
        static GPointer<AnimationPool> GetCurrent() noexcept;
        /// Reads the resolved aptReady flag.
        ///
        /// @return True when the game reports its loaded movies ready to run.
        static bool IsReady() noexcept;
        /// Runs the actions queued in the pool's action queue.
        static GFunction<void(GPointer<AnimationPool>)>::Resolved RunActions;
        /// Searches up to 4096 entries of the movie list.
        ///
        /// @param level Apt level number.
        /// @return The animation at the first matching depth, or null if absent or of the wrong kind.
        GPointer<CIH> Level(std::int32_t level) const noexcept;
    };

    static_assert(offsetof(AnimationPool, Levels) == 0x18);
}
