#include <foundry/apt/MovieData.hpp>

#include <foundry/fixes/FrontEndLayout.hpp>

#include <cstring>

namespace foundry::apt
{
    namespace
    {
        // The game's resource names are coded 12 characters in base 40, each by its digit
        // (0xC0C00): "_" 39, letters 13 on, digits 3 on, "/" 2, "-" 1.
        constexpr std::uint32_t CodeLength = 12;
        constexpr std::uint64_t CodeBase = 40;
        constexpr std::uint64_t FirstDigit = 3;

        std::string_view view(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 256)) : std::string_view();
        }
    }

    std::uint64_t geometryKey(std::uint32_t index) noexcept
    {
        char digits[10];
        std::uint32_t count = 0;
        do
        {
            digits[count++] = static_cast<char>(index % 10);
            index /= 10;
        }
        while (index != 0 && count < std::size(digits));
        std::uint64_t key = 0;
        for (std::uint32_t position = 0; position < CodeLength; ++position)
        {
            key *= CodeBase;
            if (position < count)
            {
                key += FirstDigit + static_cast<std::uint64_t>(digits[count - 1 - position]);
            }
        }
        return key;
    }

    std::optional<MovieData> MovieData::find(std::string_view name) noexcept
    {
        const fixes::layout::FrontEnd* const frontEnd = fixes::layout::FrontEnd::current();
        if (!frontEnd)
        {
            return std::nullopt;
        }
        for (const GPointer<const Container> container : frontEnd->Containers)
        {
            if (!container || container->Magic != Container::Signature || !container->Entries)
            {
                continue;
            }
            for (std::uint32_t index = 0; index < container->Count; ++index)
            {
                const GPointer<const ContainerEntry> entry = container->Entries[index];
                if (!entry || !entry->Movie || !sameName(view(entry->Name.get()), name))
                {
                    continue;
                }
                const ContainerEntry::Data& data = *entry->Movie;
                if (data.AptData == 0 || data.Constants == 0)
                {
                    return std::nullopt;
                }
                // The constant file names the movie by its offset in Apt's data.
                const GPointer<const MovieCharacter> movie(data.AptData + *GPointer<const std::uint32_t>(data.Constants + 0x14));
                if (movie->Header.Type != CharacterType::Movie)
                {
                    return std::nullopt;
                }
                return MovieData(data, movie);
            }
        }
        return std::nullopt;
    }

    GPointer<const CharacterHeader> MovieData::character(std::uint32_t index) const noexcept
    {
        const bjit::Address characters = resolve(m_Movie->Characters.address());
        if (characters == 0 || index >= m_Movie->CharacterCount)
        {
            return nullptr;
        }
        return GPointer<const CharacterHeader>(resolve(GPointer<const bjit::Address>(characters)[index]));
    }

    MovieData::Timeline MovieData::timeline(GPointer<const CharacterHeader> character) const noexcept
    {
        if (!character)
        {
            return {};
        }
        if (character->Type == CharacterType::Sprite)
        {
            const SpriteCharacter& sprite = *GPointer<const SpriteCharacter>(character.address());
            return { sprite.FrameCount, resolve(sprite.Frames.address()) };
        }
        if (character->Type == CharacterType::Movie)
        {
            const MovieCharacter& movie = *GPointer<const MovieCharacter>(character.address());
            return { movie.FrameCount, resolve(movie.Frames.address()) };
        }
        return {};
    }

    GPointer<const Geometry> MovieData::geometry(std::uint32_t index, const ShapeCharacter& shape) const noexcept
    {
        if (shape.Shape >= m_Entry->AptData)
        {
            return GPointer<const Geometry>(shape.Shape);
        }
        return m_Entry->Geometries ? GPointer<const Geometry>(m_Entry->Geometries->find(geometryKey(index))) : nullptr;
    }

    MovieData::Texturing MovieData::texturing(const TexturedTriangles& mesh) const noexcept
    {
        if (mesh.Texture != 0)
        {
            return { mesh.Texture, mesh.Mapping };
        }
        // Not loaded by Apt: from the image's space to its rectangle of its page.
        const GPointer<const Image> image = m_Entry->Images ? GPointer<const Image>(m_Entry->Images->find(mesh.Image)) : nullptr;
        if (!image || image->Page >= m_Entry->PageCount || !m_Entry->Pages)
        {
            return {};
        }
        const Matrix& own = mesh.Mapping;
        return { m_Entry->Pages[image->Page], { image->Width * own.A, image->Height * own.B, image->Width * own.C, image->Height * own.D, image->U + image->Width * own.X, image->V + image->Height * own.Y } };
    }

    std::optional<MovieData::Imported> MovieData::imported(std::uint32_t character) const noexcept
    {
        const bjit::Address imports = resolve(m_Movie->Imports.address());
        for (std::uint32_t index = 0; imports != 0 && index < m_Movie->ImportCount; ++index)
        {
            const GPointer<const Import> entries(imports);
            const Import& entry = entries[index];
            if (entry.Character != character)
            {
                continue;
            }
            // "../FEAudio/FEAudio": the movie is the last part.
            std::string_view file = text(entry.File);
            if (const std::size_t slash = file.rfind('/'); slash != std::string_view::npos)
            {
                file.remove_prefix(slash + 1);
            }
            return Imported{ .Movie = file, .Name = text(entry.Name) };
        }
        return std::nullopt;
    }

    std::optional<std::uint32_t> MovieData::exported(std::string_view name) const noexcept
    {
        const bjit::Address exports = resolve(m_Movie->Exports.address());
        for (std::uint32_t index = 0; exports != 0 && index < m_Movie->ExportCount; ++index)
        {
            const GPointer<const Export> entries(exports);
            const Export& entry = entries[index];
            if (sameName(text(entry.Name), name))
            {
                return entry.Character;
            }
        }
        return std::nullopt;
    }

    std::optional<MovieData::TimelineScript> MovieData::timelineScript(const FrameAction& action) const noexcept
    {
        // ActionScript's opcodes, Apt's encoding: those from 0x80 have their operand at the
        // next 4-byte boundary.
        constexpr std::uint8_t End = 0x00;
        constexpr std::uint8_t Play = 0x06;
        constexpr std::uint8_t Stop = 0x07;
        constexpr std::uint8_t GotoFrame = 0x81;
        constexpr std::uint8_t GotoLabel = 0x8C;
        // Longer is not a timeline's script.
        constexpr std::uint32_t MostOperations = 8;

        bjit::Address at = resolve(action.Actions);
        if (at == 0)
        {
            return std::nullopt;
        }
        TimelineScript script;
        for (std::uint32_t count = 0; count < MostOperations; ++count)
        {
            const std::uint8_t operation = *GPointer<const std::uint8_t>(at++);
            const bjit::Address operand = (at + 3) & ~bjit::Address(3);
            switch (operation)
            {
            case End:
                return script;
            case Play:
                script.Plays = true;
                break;
            case Stop:
                script.Plays = false;
                break;
            case GotoFrame:
                // A goto stops there, unless a Play follows, as gotoAndPlay compiles to.
                script.Frame = *GPointer<const std::uint32_t>(operand);
                script.Label = {};
                script.Plays = false;
                at = operand + 4;
                break;
            case GotoLabel:
                script.Label = text(*GPointer<const GPointer<const char>>(operand));
                script.Frame.reset();
                script.Plays = false;
                at = operand + 4;
                break;
            default:
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::string_view MovieData::text(GPointer<const char> text) const noexcept
    {
        const bjit::Address address = resolve(text.address());
        return address != 0 ? view(GPointer<const char>(address).get()) : std::string_view();
    }
}
