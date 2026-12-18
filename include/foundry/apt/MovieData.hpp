#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>
#include <foundry/black/Container.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// @file
/// A movie's own data, as the front end keeps its containers loaded (Loading.bin and the rest): its characters,
/// their timelines and their artwork, which Apt plays its clips from. Read-only, in title memory. The container's
/// load makes its tables' offsets pointers and registers its textures; Apt's data holds offsets from its start
/// until Apt loads the movie into a level, which makes them pointers, binds its shapes' geometry and maps their
/// textures, and undoes it all as it releases the movie (0xFC610). MovieData reads either. The layouts are
/// BLACK's (USA default.xbe).

namespace foundry::apt
{
    /// Discriminator at the start of each entry in a movie's character table.
    enum class CharacterType : std::uint32_t
    {
        Shape = 1,  ///< Vector artwork drawn from the geometry table.
        Text = 2,   ///< Editable field with text or a variable binding.
        Font = 3,   ///< Named typeface used by text fields.
        Sprite = 5, ///< Nested timeline.
        Sound = 6,  ///< Numbered sound effect.
        Image = 7,  ///< Bitmap on a texture page.
        Movie = 9,  ///< Root timeline and character dictionary.
    };

    struct MovieCharacter;

    /// What every character starts with: its type and the movie it is of.
    struct CharacterHeader
    {
        CharacterType Type;                   ///< Selects the layout following this header.
        GPointer<const MovieCharacter> Movie; ///< Movie defining the character.
    };

    static_assert(sizeof(CharacterHeader) == 8);

    /// Point in the local coordinates of a shape.
    struct Vertex
    {
        float X, ///< Horizontal coordinate.
            Y;   ///< Vertical coordinate.
    };

    /// A mesh's vertices: triangles, three vertices each, or lines.
    struct Triangles
    {
        /// Three successive vertices define one triangle.
        static constexpr std::uint16_t TriangleList = 0;
        /// Hairlines, two vertices each, as the rulers in the common movie.
        static constexpr std::uint16_t Lines = 2;

        GPointer<const Vertex> Vertices; ///< Start of the mesh's point array.
        std::uint16_t Count;             ///< Number of vertices in the array.
        std::uint16_t Kind;              ///< Grouping of consecutive points into triangles or line segments.
    };

    static_assert(sizeof(Triangles) == 8);

    /// A textured mesh's triangles, then how its vertices map onto its texture.
    struct TexturedTriangles
    {
        Triangles Corners; ///< Vertex list shared with a solid mesh's representation.
        /// From the shape's space to its image's, 0 to 1 across and down it; once Apt has loaded the movie, to
        /// its texture page's.
        Matrix Mapping;
        /// The page's Direct3D header once Apt has loaded the movie, else 0.
        bjit::guest::Address Texture;
        /// The image, in the container's images.
        std::uint32_t Image;
    };

    static_assert(offsetof(TexturedTriangles, Mapping) == 0x08 && offsetof(TexturedTriangles, Texture) == 0x20);

    /// A part of a shape in one fill.
    struct Mesh
    {
        static constexpr std::uint32_t SolidFill = 0; ///< Draw with the mesh colour alone.
        /// Draw using the additional image mapping in TexturedTriangles.
        static constexpr std::uint32_t TexturedFill = 1;

        /// ARGB, 0x80 for full.
        std::uint32_t Colour;
        std::uint32_t Fill; ///< Determines how much data follows the common vertex list.
        /// TexturedTriangles where Fill is TexturedFill.
        GPointer<const Triangles> Corners;

        /// Checks the fill before interpreting the extended layout.
        ///
        /// @return The borrowed textured corners, or null for absent data or a solid fill.
        GPointer<const TexturedTriangles> GetTextured() const noexcept
        {
            return Fill == TexturedFill ? GPointer<const TexturedTriangles>(Corners.GetAddress()) : nullptr;
        }
    };

    static_assert(sizeof(Mesh) == 0x0C);

    /// A shape's geometry, in the container's geometry table.
    struct Geometry
    {
        GPointer<const Mesh> Meshes; ///< Parts rendered in order, one per fill.
        std::uint32_t Count;         ///< Number of entries in Meshes.
    };

    /// Definition of a drawable shape and its geometry reference.
    struct ShapeCharacter
    {
        CharacterHeader Header; ///< Type and owning movie for this character.
        apt::Bounds Bounds;     ///< Local extent of the shape.
        /// The geometry once Apt has loaded the movie; else the character's index, which keys it in the
        /// container's geometries.
        bjit::guest::Address Shape;
    };

    static_assert(offsetof(ShapeCharacter, Shape) == 0x18);

    /// Reference to a game font by its authored face name.
    struct FontCharacter
    {
        CharacterHeader Header;    ///< Type and owning movie for this character.
        GPointer<const char> Name; ///< Face name passed to the game's font lookup.
    };

    /// A text field: its text, or the variable it shows, in a font of the movie's.
    struct TextCharacter
    {
        /// Start lines at the field's left edge.
        static constexpr std::uint32_t AlignLeft = 0;
        static constexpr std::uint32_t AlignRight = 1;  ///< End lines at the field's right edge.
        static constexpr std::uint32_t AlignCentre = 2; ///< Centre each line within the field.

        CharacterHeader Header; ///< Type and owning movie for this character.
        apt::Bounds Bounds;     ///< Layout rectangle in field coordinates.
        /// The font's character, by its index in the movie's.
        std::uint32_t Font;
        std::uint32_t Align; ///< Horizontal alignment within Bounds.
        /// ARGB.
        std::uint32_t Colour;
        float Size;           ///< Authored font size.
        Padding<4> Unknown28; ///< Unmapped bytes before Multiline.
        /// Whether its text takes more than one line, at its breaks, and breaks lines between words to fit its
        /// width: nonzero where so.
        std::uint32_t Multiline;
        std::uint32_t WordWrap;        ///< Whether to break lines between words at the available width.
        GPointer<const char> Text;     ///< Initial contents of the field.
        GPointer<const char> Variable; ///< Variable supplying dynamic contents, if bound.
    };

    static_assert(offsetof(TextCharacter, Size) == 0x24 && offsetof(TextCharacter, Variable) == 0x38);

    /// A sound: the number Apt hands the game's StartSound, which plays the sound of that number
    /// (black::FrontEnd::PlaySound).
    struct SoundCharacter
    {
        CharacterHeader Header; ///< Type and owning movie for this character.
        std::uint32_t Number;   ///< Playback ID passed to the game's StartSound.
    };

    /// A character a movie takes from another: the file names the movie, as "../FEAudio/FEAudio", and the name is
    /// the other's export.
    struct Import
    {
        GPointer<const char> File; ///< Path whose final component names the source movie.
        GPointer<const char> Name; ///< Export name in that movie.
        std::uint32_t Character;   ///< Local index assigned to the import.
        Padding<4> UnknownC;       ///< Unmapped bytes to the end of Import.
    };

    static_assert(sizeof(Import) == 0x10);

    /// A character a movie lets others import by name.
    struct Export
    {
        GPointer<const char> Name; ///< Name visible to importing movies.
        std::uint32_t Character;   ///< Local index of the exported definition.
    };

    /// A sprite: its timeline.
    struct SpriteCharacter
    {
        CharacterHeader Header;               ///< Type and owning movie for this character.
        std::uint32_t FrameCount;             ///< Number of frames on this timeline.
        GPointer<const TimelineFrame> Frames; ///< First timeline entry, resolved through MovieData.
    };

    /// A movie: its timeline, its characters by index, its stage and its frame's length. Its pointers, as the
    /// sprites', the frames' and the texts', are read through MovieData.
    struct MovieCharacter
    {
        CharacterHeader Header;                                     ///< Type and owning movie for this character.
        std::uint32_t FrameCount;                                   ///< Number of frames on this timeline.
        GPointer<const TimelineFrame> Frames;                       ///< First timeline entry, resolved through MovieData.
        Padding<4> Unknown10;                                       ///< Unmapped bytes before CharacterCount.
        std::uint32_t CharacterCount;                               ///< Number of entries in the movie dictionary.
        GPointer<const GPointer<const CharacterHeader>> Characters; ///< Index of local and imported definitions.
        std::uint32_t Width;                                        ///< Horizontal span of the authored stage.
        std::uint32_t Height;                                       ///< Vertical span of the authored stage.
        std::uint32_t FrameMilliseconds;                            ///< Authored duration of one frame in milliseconds.
        std::uint32_t ImportCount;                                  ///< Number of references to other movies.
        GPointer<const Import> Imports;                             ///< Local indices and the exported names they reference.
        std::uint32_t ExportCount;                                  ///< Number of definitions published by name.
        GPointer<const Export> Exports;                             ///< Names available to importing movies.
    };

    static_assert(offsetof(MovieCharacter, Characters) == 0x18 && offsetof(MovieCharacter, FrameMilliseconds) == 0x24 && offsetof(MovieCharacter, Exports) == 0x34);

    /// A movie's constant file, beside its Apt data: where the movie is in that data, and the values its scripts
    /// push by index. Its words point into it, as Apt's data's do: offsets until Apt loads the movie, then
    /// pointers.
    struct ConstantFile
    {
        /// A value: its type (MovieData's constant types) and the value or the word of its text.
        struct Item
        {
            std::uint32_t Type;  ///< Selects a scalar, string or constant pool reference.
            std::uint32_t Value; ///< Encoded scalar or word to resolve in the constant file.
        };

        Padding<0x14> Unknown0; ///< Unmapped bytes before Movie.
        /// The movie's offset in Apt's data.
        std::uint32_t Movie;
        std::uint32_t Count; ///< Number of script constants.
        /// The word of the values.
        bjit::guest::Address Items;
    };

    static_assert(sizeof(ConstantFile::Item) == 8 && offsetof(ConstantFile, Movie) == 0x14 && offsetof(ConstantFile, Items) == 0x1C);

    /// The commands a frame runs, in full, by their type.
    struct FrameCommandType
    {
        static constexpr std::uint32_t Action = 1;       ///< Executes bytecode for this frame.
        static constexpr std::uint32_t Label = 2;        ///< Labels a timeline position for a named jump.
        static constexpr std::uint32_t PlaceObject = 3;  ///< Places a character or modifies an existing display entry.
        static constexpr std::uint32_t RemoveObject = 4; ///< Clears a display list depth.
        static constexpr std::uint32_t StartSound = 6;   ///< Requests playback of a sound character.
    };

    /// A frame's script, ActionScript bytecode.
    struct FrameAction
    {
        std::uint32_t Type;           ///< FrameCommandType::Action discriminator.
        bjit::guest::Address Actions; ///< Bytecode address or offset relative to the movie's Apt data.
    };

    /// Starts a sound character.
    struct StartSound
    {
        std::uint32_t Type;      ///< FrameCommandType::StartSound discriminator.
        std::uint32_t Character; ///< Movie dictionary index of the sound.
    };

    /// Places a character at a depth, or changes what is there, as a SWF PlaceObject2.
    struct PlaceObject
    {
        /// Modifies the entry already at Depth.
        static constexpr std::uint32_t Move = 0x01;
        static constexpr std::uint32_t HasCharacter = 0x02; ///< Supplies a new character index.
        static constexpr std::uint32_t HasMatrix = 0x04;    ///< Supplies a local transform.
        static constexpr std::uint32_t HasColour = 0x08;    ///< Supplies a colour multiplier and offset.
        static constexpr std::uint32_t HasRatio = 0x10;     ///< Supplies an interpolation ratio.
        static constexpr std::uint32_t HasName = 0x20;      ///< Assigns a script-visible instance name.
        /// Starts a mask covering subsequent depths through the clip depth.
        static constexpr std::uint32_t HasClipDepth = 0x40;

        std::uint32_t Type;      ///< FrameCommandType::PlaceObject discriminator.
        std::uint32_t Flags;     ///< Selects which placement properties are specified.
        std::uint32_t Depth;     ///< Position in the display list to create or update.
        std::uint32_t Character; ///< Dictionary index supplied by HasCharacter.
        apt::Matrix Transform;   ///< Local-to-parent transform supplied by HasMatrix.
        /// ARGB, 0xFF for 1, then what is added after.
        std::uint32_t Multiply;
        std::uint32_t Add;         ///< Channel offsets applied after Multiply.
        float Ratio;               ///< Interpolation parameter for a morph shape.
        GPointer<const char> Name; ///< Instance name used in script paths.
    };

    static_assert(offsetof(PlaceObject, Transform) == 0x10 && offsetof(PlaceObject, Multiply) == 0x28 && offsetof(PlaceObject, Name) == 0x34);

    /// Command removing the character occupying a depth.
    struct RemoveObject
    {
        std::uint32_t Type;  ///< FrameCommandType::RemoveObject discriminator.
        std::uint32_t Depth; ///< Display list position to clear.
    };

    /// Named position in a timeline.
    struct FrameLabel
    {
        std::uint32_t Type;        ///< FrameCommandType::Label discriminator.
        GPointer<const char> Name; ///< Symbolic target for a jump.
    };

    /// A rectangle of a texture page, as an image of the container's.
    struct Image
    {
        float U,             ///< Normalized left edge.
            V,               ///< Normalized top edge.
            Width,           ///< Fraction of the page occupied horizontally.
            Height;          ///< Fraction of the page occupied vertically.
        std::uint32_t Page;  ///< Zero-based texture page index.
        std::uint32_t Index; ///< Image identifier within the container.
    };

    /// Encodes a movie shape index as a container key.
    ///
    /// @param index Character number of the shape.
    /// @return The black::ResourceKey of its decimal spelling.
    /// @note The game's geometry callback at 0x112B00 uses the resource name encoding at 0xC0C00.
    FOUNDRY_API std::uint64_t GeometryKey(std::uint32_t index) noexcept;

    /// Read-only view of a movie in the front end's loaded containers.
    ///
    /// @note Use on the title thread while the container stays loaded. Apt converts offsets to pointers and back
    ///       on release at 0xFC610. Resolve either representation through this view.
    class FOUNDRY_API MovieData
    {
    public:
        /// A sprite's or the movie's timeline.
        struct Timeline
        {
            std::uint32_t Count = 0;         ///< Number of frames in the borrowed sequence.
            bjit::guest::Address Frames = 0; ///< Resolved guest address of its first TimelineFrame, zero when absent.
        };

        /// How a textured mesh's vertices map onto its page.
        struct Texturing
        {
            /// Guest address of the page's registered texture header, zero for missing artwork.
            bjit::guest::Address Texture = 0;
            Matrix Mapping = {}; ///< Shape coordinates to texture page coordinates.
        };

        /// Looks up a loaded movie by its final path component, ignoring case.
        ///
        /// @note As in FrontEnd::FindMovie (0x114280), the table at 0x2AC274 substitutes Xbox movies for CorePS2
        ///       and CommonPS2, including imports such as "../CorePS2/CorePS2".
        /// @param name Movie name such as "loading_screen" or its import path.
        /// @return A borrowed movie view, or no value for an absent front end, missing movie or invalid data
        ///         header.
        static std::optional<MovieData> Find(std::string_view name) noexcept;

        /// Locates the base for resolving movie offsets.
        ///
        /// @return The guest address of this container entry's Apt data.
        bjit::guest::Address GetAptData() const noexcept
        {
            return entry->AptData.GetAddress();
        }

        /// Reads the root definition without copying it.
        ///
        /// @return The root character, borrowed until the container is unloaded.
        const MovieCharacter& GetMovie() const noexcept
        {
            return *movie;
        }

        /// Resolves an entry in the movie's character dictionary.
        ///
        /// @param index Zero-based character number.
        /// @return The borrowed definition, or null for an absent entry or an index outside the dictionary.
        GPointer<const CharacterHeader> Character(std::uint32_t index) const noexcept;
        /// Resolves a movie or sprite's frame sequence.
        ///
        /// @param character Character definition in this movie.
        /// @return The frame count and resolved address, both zero for null or other character types.
        Timeline GetTimeline(GPointer<const CharacterHeader> character) const noexcept;

        /// Dispatches the frame's commands in order, skipping missing entries and ignoring frames outside the
        /// timeline.
        ///
        /// @tparam Visitor Callable receiving the command type and resolved guest address.
        /// @param timeline Timeline obtained from this movie.
        /// @param frame Zero-based frame index.
        /// @param visit Callback invoked synchronously for each command.
        template <typename Visitor>
        void Visit(const Timeline& timeline, std::uint32_t frame, Visitor visit) const
        {
            if (timeline.Frames == 0 || frame >= timeline.Count)
            {
                return;
            }
            const GPointer<const TimelineFrame> frames(timeline.Frames);
            const TimelineFrame& commands = frames[frame];
            const bjit::guest::Address list = Resolve(commands.Commands.GetAddress());
            for (std::uint32_t index = 0; list != 0 && index < commands.Count; ++index)
            {
                if (const bjit::guest::Address command = Resolve(GPointer<const bjit::guest::Address>(list)[index]))
                {
                    visit(*GPointer<const std::uint32_t>(command), command);
                }
            }
        }

        /// Where a character comes from another movie: that movie, by the name Apt gives it ("feaudio" for
        /// "../FEAudio/FEAudio"), and the name it exports it by.
        struct Imported
        {
            std::string_view Movie; ///< Final component of the import path borrowed from the movie.
            std::string_view Name;  ///< Export name borrowed from the movie.
        };

        /// One thing a frame's script does to a timeline: its own, or another clip's it names, as
        /// "ButtonSelector.gotoAndPlay(11)" or "_root.SNDClose.play()".
        struct ClipCall
        {
            /// Timeline operation recognized by ClipScript.
            enum class Method : std::uint8_t
            {
                Play, ///< Resume the target's timeline.
                Stop, ///< Hold the target at its current frame.
                /// Jump to Frame or Label and resume for gotoAndPlay or pause for gotoAndStop, as Plays
                /// specifies.
                GoTo,
            };

            /// The clip's path from the one whose frame it is, by instance names joined with dots; empty for that
            /// clip. "_root" and "_parent" are Flash's.
            std::string Target;
            Method Kind = Method::Play; ///< Action to perform on Target.
            bool Plays = false;         ///< For GoTo, whether to resume playback at the destination.
            /// Zero-based numeric destination if the jump specifies a frame.
            std::optional<std::uint32_t> Frame;
            std::string Label; ///< Symbolic destination when a jump has no frame number.
        };

        /// Finds the external definition referenced by a local index.
        ///
        /// @param character Local character index.
        /// @return Names borrowed from the movie, or no value for an index with no import binding.
        std::optional<Imported> GetImported(std::uint32_t character) const noexcept;
        /// Collects distinct nonempty source movie names.
        ///
        /// @return Borrowed path components in order of first use.
        std::vector<std::string_view> GetImportedMovies() const;
        /// Searches the export names ignoring case.
        ///
        /// @param name Published character name.
        /// @return The local character index, or no value for an unknown name.
        std::optional<std::uint32_t> Exported(std::string_view name) const noexcept;
        /// Copies the export records with resolved name pointers.
        ///
        /// @return Entries in movie order, with names borrowed from the loaded container.
        std::vector<Export> GetExports() const;
        /// Decodes scripts made solely of timeline operations without running them.
        ///
        /// @note The reader stops after 64 operations and accepts at most four arguments per call. The scene
        ///       handles scripts outside this subset.
        /// @param action Frame action belonging to this movie.
        /// @return The ordered calls, or no value for missing bytecode, unsupported instructions, invalid
        ///         operands or an exceeded limit.
        std::optional<std::vector<ClipCall>> ClipScript(const FrameAction& action) const;

        /// Uses Apt's fixed-up geometry or looks up its container key.
        ///
        /// @param index Shape index in this movie.
        /// @param shape Corresponding shape definition.
        /// @return The borrowed geometry, or null if unavailable.
        GPointer<const Geometry> GetGeometry(std::uint32_t index, const ShapeCharacter& shape) const noexcept;
        /// Converts the shape's image mapping to page coordinates when Apt has yet to do so.
        ///
        /// @param mesh Textured mesh in this movie.
        /// @return Texture and mapping, with texture zero if the image or page is missing.
        Texturing GetTexturing(const TexturedTriangles& mesh) const noexcept;

        /// Looks up a page registered when the container was loaded.
        ///
        /// @param index Zero-based page number.
        /// @return Guest address of the Direct3D texture header, or zero for an absent or out-of-range page.
        bjit::guest::Address Page(std::uint32_t index) const noexcept
        {
            return entry->Pages && index < entry->PageCount ? entry->Pages[index].GetAddress() : 0;
        }

        /// Reads up to 256 bytes of movie text.
        ///
        /// @param text String offset or resolved guest pointer.
        /// @return A view borrowed from the container, empty for a null pointer.
        std::string_view Text(GPointer<const char> text) const noexcept;

        /// Locates the bytes of a string without copying them.
        ///
        /// @param text String field from this movie.
        /// @return Resolved pointer into the container, null for a zero offset.
        GPointer<const char> Pointer(GPointer<const char> text) const noexcept
        {
            return GPointer<const char>(Resolve(text.GetAddress()));
        }

    private:
        /// Borrows a container entry and its matching movie definition.
        ///
        /// @param entryData Header kept alive by the front end.
        /// @param movieCharacter Root character located through the constant file.
        MovieData(const black::ContainerEntry::Data& entryData, GPointer<const MovieCharacter> movieCharacter) noexcept :
            entry(&entryData),
            movie(movieCharacter)
        {
        }

        /// Interprets an Apt reference before or after relocation.
        ///
        /// @param word Guest address, relative offset or zero.
        /// @return The base plus a nonzero offset below the base, otherwise the original word.
        bjit::guest::Address Resolve(bjit::guest::Address word) const noexcept
        {
            const bjit::guest::Address base = entry->AptData.GetAddress();
            return word != 0 && word < base ? base + word : word;
        }

        const black::ContainerEntry::Data* entry; ///< Loaded container data backing all borrowed resources.
        GPointer<const MovieCharacter> movie;     ///< Root definition within the entry's Apt data.
    };
}
