#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// A movie's own data, as the front end keeps its containers loaded (Loading.bin and the
// rest): its characters, their timelines and their artwork, which Apt plays its clips
// from. Read-only, in title memory. The container's load makes its tables' offsets
// pointers and registers its textures; Apt's data holds offsets from its start until Apt
// loads the movie into a level, which makes them pointers, binds its shapes' geometry and
// maps their textures, and undoes it all as it releases the movie (0xFC610). MovieData
// reads either. The layouts are BLACK's (USA default.xbe).
namespace foundry::apt
{
    enum class CharacterType : std::uint32_t
    {
        Shape = 1,
        Text = 2,
        Font = 3,
        Sprite = 5,
        Sound = 6,
        Image = 7,
        Movie = 9,
    };

    struct MovieCharacter;

    // What every character starts with: its type and the movie it is of.
    struct CharacterHeader
    {
        CharacterType Type;
        GPointer<const MovieCharacter> Movie;
    };

    static_assert(sizeof(CharacterHeader) == 8);

    struct Vertex
    {
        float X, Y;
    };

    // A mesh's vertices: triangles, three vertices each, or lines.
    struct Triangles
    {
        // In Kind.
        static constexpr std::uint16_t TriangleList = 0;
        // Hairlines, two vertices each, as the rulers in the common movie.
        static constexpr std::uint16_t Lines = 2;

        GPointer<const Vertex> Vertices;
        std::uint16_t Count;
        std::uint16_t Kind;
    };

    static_assert(sizeof(Triangles) == 8);

    // A textured mesh's triangles, then how its vertices map onto its texture.
    struct TexturedTriangles
    {
        Triangles Corners;
        // From the shape's space to its image's, 0 to 1 across and down it; once Apt has
        // loaded the movie, to its texture page's.
        Matrix Mapping;
        // The page's Direct3D header once Apt has loaded the movie, else 0.
        bjit::Address Texture;
        // The image, in the container's images.
        std::uint32_t Image;
    };

    static_assert(offsetof(TexturedTriangles, Mapping) == 0x08 && offsetof(TexturedTriangles, Texture) == 0x20);

    // A part of a shape in one fill.
    struct Mesh
    {
        static constexpr std::uint32_t SolidFill = 0;
        static constexpr std::uint32_t TexturedFill = 1;

        // ARGB, 0x80 for full.
        std::uint32_t Colour;
        std::uint32_t Fill;
        // TexturedTriangles where Fill is TexturedFill.
        GPointer<const Triangles> Corners;

        GPointer<const TexturedTriangles> textured() const noexcept
        {
            return Fill == TexturedFill ? GPointer<const TexturedTriangles>(Corners.address()) : nullptr;
        }
    };

    static_assert(sizeof(Mesh) == 0x0C);

    // A shape's geometry, in the container's geometry table.
    struct Geometry
    {
        GPointer<const Mesh> Meshes;
        std::uint32_t Count;
    };

    struct ShapeCharacter
    {
        CharacterHeader Header;
        apt::Bounds Bounds;
        // The geometry once Apt has loaded the movie; else the character's index, which
        // keys it in the container's geometries.
        bjit::Address Shape;
    };

    static_assert(offsetof(ShapeCharacter, Shape) == 0x18);

    struct FontCharacter
    {
        CharacterHeader Header;
        GPointer<const char> Name;
    };

    // A text field: its text, or the variable it shows, in a font of the movie's.
    struct TextCharacter
    {
        // In Align.
        static constexpr std::uint32_t AlignLeft = 0;
        static constexpr std::uint32_t AlignRight = 1;
        static constexpr std::uint32_t AlignCentre = 2;

        CharacterHeader Header;
        apt::Bounds Bounds;
        // The font's character, by its index in the movie's.
        std::uint32_t Font;
        std::uint32_t Align;
        // ARGB.
        std::uint32_t Colour;
        float Size;
        Padding<4> Unknown28;
        // Whether its text takes more than one line, at its breaks, and breaks lines between
        // words to fit its width: nonzero where so.
        std::uint32_t Multiline;
        std::uint32_t WordWrap;
        GPointer<const char> Text;
        GPointer<const char> Variable;
    };

    static_assert(offsetof(TextCharacter, Size) == 0x24 && offsetof(TextCharacter, Variable) == 0x38);

    // A sound: the number Apt hands the game's StartSound, which plays the sound of that
    // number (black::FrontEnd::playSound).
    struct SoundCharacter
    {
        CharacterHeader Header;
        std::uint32_t Number;
    };

    // A character a movie takes from another: the file names the movie, as
    // "../FEAudio/FEAudio", and the name is the other's export.
    struct Import
    {
        GPointer<const char> File;
        GPointer<const char> Name;
        std::uint32_t Character;
        Padding<4> Unknown0C;
    };

    static_assert(sizeof(Import) == 0x10);

    // A character a movie lets others import by name.
    struct Export
    {
        GPointer<const char> Name;
        std::uint32_t Character;
    };

    // A sprite: its timeline.
    struct SpriteCharacter
    {
        CharacterHeader Header;
        std::uint32_t FrameCount;
        GPointer<const TimelineFrame> Frames;
    };

    // A movie: its timeline, its characters by index, its stage and its frame's length. Its
    // pointers, as the sprites', the frames' and the texts', are read through MovieData.
    struct MovieCharacter
    {
        CharacterHeader Header;
        std::uint32_t FrameCount;
        GPointer<const TimelineFrame> Frames;
        Padding<4> Unknown10;
        std::uint32_t CharacterCount;
        GPointer<const GPointer<const CharacterHeader>> Characters;
        std::uint32_t Width;
        std::uint32_t Height;
        std::uint32_t FrameMilliseconds;
        std::uint32_t ImportCount;
        GPointer<const Import> Imports;
        std::uint32_t ExportCount;
        GPointer<const Export> Exports;
    };

    static_assert(offsetof(MovieCharacter, Characters) == 0x18 && offsetof(MovieCharacter, FrameMilliseconds) == 0x24 && offsetof(MovieCharacter, Exports) == 0x34);

    // The commands a frame runs, in full, by their type.
    struct FrameCommandType
    {
        static constexpr std::uint32_t Action = 1;
        static constexpr std::uint32_t Label = 2;
        static constexpr std::uint32_t PlaceObject = 3;
        static constexpr std::uint32_t RemoveObject = 4;
        static constexpr std::uint32_t StartSound = 6;
    };

    // A frame's script, ActionScript bytecode.
    struct FrameAction
    {
        std::uint32_t Type;
        bjit::Address Actions;
    };

    // Starts a sound character.
    struct StartSound
    {
        std::uint32_t Type;
        std::uint32_t Character;
    };

    // Places a character at a depth, or changes what is there, as a SWF PlaceObject2.
    struct PlaceObject
    {
        // In Flags.
        static constexpr std::uint32_t Move = 0x01;
        static constexpr std::uint32_t HasCharacter = 0x02;
        static constexpr std::uint32_t HasMatrix = 0x04;
        static constexpr std::uint32_t HasColour = 0x08;
        static constexpr std::uint32_t HasRatio = 0x10;
        static constexpr std::uint32_t HasName = 0x20;
        static constexpr std::uint32_t HasClipDepth = 0x40;

        std::uint32_t Type;
        std::uint32_t Flags;
        std::uint32_t Depth;
        std::uint32_t Character;
        apt::Matrix Transform;
        // ARGB, 0xFF for 1, then what is added after.
        std::uint32_t Multiply;
        std::uint32_t Add;
        float Ratio;
        GPointer<const char> Name;
    };

    static_assert(offsetof(PlaceObject, Transform) == 0x10 && offsetof(PlaceObject, Multiply) == 0x28 && offsetof(PlaceObject, Name) == 0x34);

    struct RemoveObject
    {
        std::uint32_t Type;
        std::uint32_t Depth;
    };

    struct FrameLabel
    {
        std::uint32_t Type;
        GPointer<const char> Name;
    };

    // A rectangle of a texture page, as an image of the container's.
    struct Image
    {
        float U, V, Width, Height;
        std::uint32_t Page;
        std::uint32_t Index;
    };

    // A container's table of a movie's resources, by a 64-bit key.
    struct ResourceTable
    {
        struct Entry
        {
            std::uint64_t Key;
            bjit::Address Resource;
            Padding<4> Unknown0C;
        };

        Padding<8> Unknown0;
        std::uint32_t Count;
        GPointer<const Entry> Entries;

        bjit::Address find(std::uint64_t key) const noexcept
        {
            for (std::uint32_t index = 0; Entries && index < Count; ++index)
            {
                if (Entries[index].Key == key)
                {
                    return Entries[index].Resource;
                }
            }
            return 0;
        }
    };

    static_assert(sizeof(ResourceTable::Entry) == 0x10);

    // A movie in a container: its name and its data.
    struct ContainerEntry
    {
        // The data's header: the texture pages, Apt's data, its constants and the tables.
        struct Data
        {
            Padding<4> Unknown0;
            std::uint32_t PageCount;
            // The pages' Direct3D headers.
            GPointer<const bjit::Address> Pages;
            bjit::Address AptData;
            // "Apt constant file": the movie's offset in AptData at 0x14.
            bjit::Address Constants;
            // By the image's index.
            GPointer<const ResourceTable> Images;
            // By the base-40 code of the shape's index in decimal (geometryKey).
            GPointer<const ResourceTable> Geometries;
        };

        GPointer<const char> Name;
        GPointer<const Data> Movie;
    };

    // A container the front end has loaded, as Loading.bin.
    struct Container
    {
        static constexpr std::uint32_t Signature = 0x26307940;

        std::uint32_t Magic;
        Padding<4> Unknown4;
        std::uint32_t Count;
        GPointer<const GPointer<const ContainerEntry>> Entries;
    };

    // The key a shape's geometry has in its container, from the shape's index, as the
    // game's geometry callback (0x112B00) makes it: the index in decimal, coded in base 40
    // as the game's resource names are (0xC0C00).
    FOUNDRY_API std::uint64_t geometryKey(std::uint32_t index) noexcept;

    // A movie in the containers the front end has loaded, read whether Apt has it loaded or
    // not. On the title's thread, while the front end runs.
    class FOUNDRY_API MovieData
    {
    public:
        // A sprite's or the movie's timeline.
        struct Timeline
        {
            std::uint32_t Count = 0;
            bjit::Address Frames = 0;
        };

        // How a textured mesh's vertices map onto its page.
        struct Texturing
        {
            bjit::Address Texture = 0;
            Matrix Mapping = {};
        };

        // The movie named name, as Apt names it ("loading_screen"), where the front end has
        // its container loaded. As the front end's findMovie (0x114280) does, a path is
        // taken by its last part, and the PS2's core and common movies stand for the Xbox's,
        // as the movies' imports name them ("../CorePS2/CorePS2").
        static std::optional<MovieData> find(std::string_view name) noexcept;

        bjit::Address aptData() const noexcept
        {
            return m_Entry->AptData;
        }

        const MovieCharacter& movie() const noexcept
        {
            return *m_Movie;
        }

        // Character index, or null.
        GPointer<const CharacterHeader> character(std::uint32_t index) const noexcept;
        // A sprite's or a movie's timeline: none for other characters.
        Timeline timeline(GPointer<const CharacterHeader> character) const noexcept;

        // Runs visit(type, command) for each command of frame of timeline.
        template <typename Visitor>
        void visit(const Timeline& timeline, std::uint32_t frame, Visitor visit) const
        {
            if (timeline.Frames == 0 || frame >= timeline.Count)
            {
                return;
            }
            const GPointer<const TimelineFrame> frames(timeline.Frames);
            const TimelineFrame& commands = frames[frame];
            const bjit::Address list = resolve(commands.Commands.address());
            for (std::uint32_t index = 0; list != 0 && index < commands.Count; ++index)
            {
                if (const bjit::Address command = resolve(GPointer<const bjit::Address>(list)[index]))
                {
                    visit(*GPointer<const std::uint32_t>(command), command);
                }
            }
        }

        // Where a character comes from another movie: that movie, by the name Apt gives it
        // ("feaudio" for "../FEAudio/FEAudio"), and the name it exports it by.
        struct Imported
        {
            std::string_view Movie;
            std::string_view Name;
        };

        // One thing a frame's script does to a timeline: its own, or another clip's it names,
        // as "ButtonSelector.gotoAndPlay(11)" or "_root.SNDClose.play()".
        struct ClipCall
        {
            enum class Method : std::uint8_t
            {
                Play,
                Stop,
                // gotoAndPlay or gotoAndStop, as Plays says: to Frame, or else to Label.
                GoTo,
            };

            // The clip's path from the one whose frame it is, by instance names joined with
            // dots; empty for that clip. "_root" and "_parent" are Flash's.
            std::string Target;
            Method Kind = Method::Play;
            bool Plays = false;
            // From 0.
            std::optional<std::uint32_t> Frame;
            std::string Label;
        };

        std::optional<Imported> imported(std::uint32_t character) const noexcept;
        // The movies it imports from, by the names Apt gives them, each once.
        std::vector<std::string_view> importedMovies() const;
        // The character the movie exports as name.
        std::optional<std::uint32_t> exported(std::string_view name) const noexcept;
        // What it exports, each name where it is in title memory.
        std::vector<Export> exports() const;
        // A frame's script, in order, read where all it does is play, stop and go to frames
        // of its own timeline or of the clips it names: none where it does anything else,
        // which the scene playing it does instead.
        std::optional<std::vector<ClipCall>> clipScript(const FrameAction& action) const;

        // A shape's geometry, or null.
        GPointer<const Geometry> geometry(std::uint32_t index, const ShapeCharacter& shape) const noexcept;
        // How a textured mesh maps onto its page: no texture where its image is not found.
        Texturing texturing(const TexturedTriangles& mesh) const noexcept;

        // The Direct3D header of the container's texture page index, which its load has
        // registered: 0 where it has no such page.
        bjit::Address page(std::uint32_t index) const noexcept
        {
            return m_Entry->Pages && index < m_Entry->PageCount ? m_Entry->Pages[index] : 0;
        }

        // Text the movie's data holds, as a field's or a label's, and where it is.
        std::string_view text(GPointer<const char> text) const noexcept;

        GPointer<const char> pointer(GPointer<const char> text) const noexcept
        {
            return GPointer<const char>(resolve(text.address()));
        }

    private:
        MovieData(const ContainerEntry::Data& entry, GPointer<const MovieCharacter> movie) noexcept :
            m_Entry(&entry),
            m_Movie(movie)
        {
        }

        // A word of Apt's data that points into it: an offset from its start until Apt loads
        // the movie, then a pointer.
        bjit::Address resolve(bjit::Address word) const noexcept
        {
            return word != 0 && word < m_Entry->AptData ? m_Entry->AptData + word : word;
        }

        const ContainerEntry::Data* m_Entry;
        GPointer<const MovieCharacter> m_Movie;
    };
}
