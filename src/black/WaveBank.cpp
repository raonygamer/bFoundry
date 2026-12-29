#include <foundry/black/WaveBank.hpp>

#include <foundry/Padding.hpp>
#include <foundry/black/FirstPersonFile.hpp>
#include <foundry/black/ResourceKey.hpp>
#include <foundry/black/Sound.hpp>

#include <algorithm>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace black
{
    namespace
    {
        using foundry::Padding;

        /// Fixed PCM header of the two RIFF sections in a retail first-person bundle.
        struct ReportHeader
        {
            std::array<char, 4> Magic;  ///< RIFF.
            std::uint32_t Size;         ///< Unpadded RIFF payload.
            std::array<char, 8> Format; ///< WAVE and fmt chunk identifier.
            std::uint32_t Length;       ///< Format chunk size.
            std::uint16_t Codec;        ///< PCM.
            std::uint16_t Channels;     ///< Channels per frame.
            std::uint32_t Rate;         ///< Samples per second.
            std::uint32_t ByteRate;     ///< Bytes per second.
            std::uint16_t Alignment;    ///< Bytes per frame.
            std::uint16_t Bits;         ///< Bits per sample.
            std::array<char, 4> Data;   ///< Data chunk identifier.
            std::uint32_t Bytes;        ///< PCM extent including the console's alignment.
        };

        static_assert(sizeof(ReportHeader) == 44 && offsetof(ReportHeader, Bytes) == 40);

        /// The start of a wave bank, an .awd file: RenderWare Audio's wave dictionary, at offsets into the file.
        struct BankHeader
        {
            std::uint32_t Magic;          ///< Format, BankMagic.
            Padding<0x8 - 0x4> Unknown4;  ///< Zero.
            std::uint32_t Data;           ///< Where the samples start.
            Padding<0x3C - 0xC> UnknownC; ///< Sizes, the bank's identity and the last link.
            std::uint32_t First;          ///< First BankLink.
        };

        static_assert(offsetof(BankHeader, Data) == 0x8 && offsetof(BankHeader, First) == 0x3C);

        constexpr std::uint32_t BankMagic = 0x809; ///< Format of every .awd on the disc.
        constexpr std::uint32_t BankList = 0x38;   ///< Offset of the list's head, which its last link returns to.

        /// One entry of a bank's list.
        struct BankLink
        {
            std::uint32_t Previous; ///< The link before it.
            std::uint32_t Next;     ///< The link after it.
            std::uint32_t Wave;     ///< Its BankWave.
        };

        /// A wave as a bank holds it: black::Wave with offsets for its name and samples.
        struct BankWave
        {
            Padding<0x4> Unknown0;          ///< Zero.
            std::uint32_t Name;             ///< Offset of its name.
            Padding<0x10 - 0x8> Unknown8;   ///< Driver, which the loader sets.
            std::uint32_t Rate;             ///< Samples a second.
            WaveBank::Codec Codec;          ///< Driver codec index (0x7E4D0).
            std::uint32_t Size;             ///< Bytes of samples.
            std::uint8_t Bits;              ///< Bits a sample.
            std::uint8_t Channels;          ///< Channels a frame.
            Padding<0x4C - 0x1E> Unknown1E; ///< The format it plays in, the same.
            std::uint32_t Samples;          ///< Offset of its samples from the bank's data.
            Padding<0x5C - 0x50> Unknown50; ///< Flags.
        };

        static_assert(offsetof(BankWave, Rate) == 0x10 && offsetof(BankWave, Channels) == 0x1D && offsetof(BankWave, Samples) == 0x4C && sizeof(BankWave) == sizeof(Wave));

        /// @tparam T Trivially copyable record.
        /// @param bytes A file.
        /// @param offset Offset of the record.
        /// @return The record, or none past the file's end.
        template <typename T>
        std::optional<T> Record(std::span<const std::byte> bytes, std::size_t offset)
        {
            static_assert(std::is_trivially_copyable_v<T>);
            if (offset > bytes.size() || sizeof(T) > bytes.size() - offset)
            {
                return std::nullopt;
            }
            T record;
            std::memcpy(&record, bytes.data() + offset, sizeof(T));
            return record;
        }
    }

    std::optional<WaveBank::Entry> WaveBank::ReadReport(std::span<const std::byte> file, std::uint64_t key) noexcept
    {
        const auto bundle = Record<FirstPersonFile>(file, 0);
        if (!key || !bundle || bundle->Count < 9 || bundle->Report < sizeof(FirstPersonFile) ||
            bundle->Alternate <= bundle->Report || bundle->SoundBank <= bundle->Alternate || bundle->SoundBank > file.size())
            return {};
        const auto section = file.subspan(bundle->Report, bundle->Alternate - bundle->Report);
        const auto header = Record<ReportHeader>(section, 0);
        if (!header || std::memcmp(header->Magic.data(), "RIFF", 4) || std::memcmp(header->Format.data(), "WAVEfmt ", 8) ||
            std::memcmp(header->Data.data(), "data", 4) || header->Length != 16 || header->Codec != 1 || header->Channels != 1 ||
            header->Bits != 16 || header->Alignment != 2 || !header->Rate || header->ByteRate != header->Rate * 2ull)
            return {};
        // The console pads the data chunk out to the next section. RIFF size
        // describes the shorter original recording, not the padded extent.
        if (!header->Bytes || header->Bytes % 2 || header->Bytes > section.size() - sizeof(ReportHeader) ||
            header->Size <= 36 || header->Size - 36 > header->Bytes)
            return {};
        return Entry{ key, header->Rate, Codec::PCM, 16, 1, section.subspan(sizeof(ReportHeader), header->Bytes) };
    }

    std::optional<std::vector<WaveBank::Entry>> WaveBank::Read(std::span<const std::byte> file, std::span<const std::byte> samples)
    {
        const auto header = Record<BankHeader>(file, 0);
        if (!header || header->Magic != BankMagic || header->Data < sizeof(BankHeader) || header->Data > file.size())
            return {};
        if (samples.empty())
            samples = file.subspan(header->Data);
        const auto dictionary = file.first(header->Data);
        std::vector<Entry> result;
        auto previous = BankList;
        auto at = header->First;
        for (std::size_t remaining = dictionary.size() / sizeof(BankLink); at != BankList; --remaining)
        {
            const auto link = Record<BankLink>(dictionary, at);
            if (!remaining || !link || link->Previous != previous)
                return {};
            const auto wave = Record<BankWave>(dictionary, link->Wave);
            if (!wave || wave->Name >= dictionary.size() || wave->Samples > samples.size() || wave->Size > samples.size() - wave->Samples)
                return {};
            const std::string_view rest(reinterpret_cast<const char*>(dictionary.data()) + wave->Name, dictionary.size() - wave->Name);
            const auto length = rest.find('\0');
            if (length == rest.npos)
                return {};
            if (const auto key = ResourceKey::Encode(rest.substr(0, std::min(length, ResourceKey::Length))))
                result.push_back({ *key, wave->Rate, wave->Codec, wave->Bits, wave->Channels, samples.subspan(wave->Samples, wave->Size) });
            previous = at;
            at = link->Next;
        }
        return result;
    }
}
