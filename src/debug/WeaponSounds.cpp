#include <foundry/debug/WeaponSounds.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/ResourceKey.hpp>
#include <foundry/host/dsound/DirectSound.hpp>
#include <runner/Disc.hpp>

#include <algorithm>
#include <cstring>
#include <format>
#include <mutex>
#include <optional>
#include <string_view>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        using namespace black;

        /// First and last character type of the squad, whose weapons have voices of their own (0x13D530).
        constexpr std::int32_t FirstSquad = 0x1D;
        constexpr std::int32_t LastSquad = 0x1F;  ///< See FirstSquad.
        constexpr std::uint32_t FirstSpeaker = 8; ///< GunVoice::Speaker of FirstSquad, doubled for each after it.

        /// The start of a wave bank, an .awd file: RenderWare Audio's wave dictionary, at offsets into the file.
        struct BankHeader
        {
            std::uint32_t Magic;          ///< Format, BankMagic.
            Padding<0x8 - 0x4> Unknown4;  ///< Zero.
            std::uint32_t Data;           ///< Where the samples start.
            Padding<0x3C - 0xC> UnknownC; ///< Sizes, the bank's identity and its list of waves' head.
            std::uint32_t First;          ///< First BankLink.
        };

        static_assert(offsetof(BankHeader, Data) == 0x8 && offsetof(BankHeader, First) == 0x3C);

        constexpr std::uint32_t BankMagic = 0x809; ///< Format of every .awd on the disc.
        constexpr std::uint32_t BankList = 0x38;   ///< Offset of the list's head, which its last link returns to.
        constexpr std::uint32_t BankPCM = 1;       ///< WaveFormat::Codec of PCM in a file, an index (0x7E4D0).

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
            std::uint32_t Codec;            ///< BankPCM for all of the weapons'.
            std::uint32_t Size;             ///< Bytes of samples.
            std::uint8_t Bits;              ///< Bits a sample.
            std::uint8_t Channels;          ///< Channels a frame.
            Padding<0x4C - 0x1E> Unknown1E; ///< The format it plays in, the same.
            std::uint32_t Samples;          ///< Offset of its samples from the bank's data.
            Padding<0x5C - 0x50> Unknown50; ///< Flags.
        };

        static_assert(offsetof(BankWave, Rate) == 0x10 && offsetof(BankWave, Channels) == 0x1D && offsetof(BankWave, Samples) == 0x4C && sizeof(BankWave) == sizeof(Wave));

        /// The start of a level's StLevel.bin, its GunVoices at offsets into the file and their voices at offsets from
        /// the entry.
        struct SoundTableFile
        {
            std::uint32_t Version; ///< Format of the file.
            std::uint32_t Weapons; ///< Offset of the entries.
            std::uint32_t Count;   ///< How many there are.
        };

        /// @tparam T Trivially copyable record.
        /// @param bytes A file.
        /// @param offset Offset of the record.
        /// @return The record, or none past the file's end.
        template <typename T>
        std::optional<T> Read(std::span<const std::byte> bytes, std::size_t offset)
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

        /// @param voice A voice.
        /// @param visit Called with each name it plays by.
        template <typename Visitor>
        void ForEachName(const GunVoice& voice, Visitor&& visit)
        {
            for (std::size_t shot = 0; shot < std::min<std::size_t>(voice.ShotCount, voice.Shots.size()); ++shot)
            {
                visit(voice.Shots[shot]);
            }
            if (voice.HasBursts != 0)
            {
                visit(voice.Start);
                visit(voice.End);
            }
            visit(voice.Distant);
            visit(voice.Silenced);
        }

        /// @param weapon Requested weapon.
        /// @return A voice set on the retail discs. Three player weapons have
        ///         no third-person table, so borrow the corresponding AI family.
        std::uint64_t Source(std::uint64_t weapon) noexcept
        {
            if (weapon == *ResourceKey::Encode("BG1_GK1"))
                return *ResourceKey::Encode("BG1_PST");
            if (weapon == *ResourceKey::Encode("BG1_BNS"))
                return *ResourceKey::Encode("BG1_M16");
            if (weapon == *ResourceKey::Encode("BG1_GRL"))
                return *ResourceKey::Encode("BG1_RPG");
            return weapon;
        }

        /// @return Live table for this level. Never retain its addresses across loads.
        std::span<const GunVoices> Entries() noexcept
        {
            const World* const world = World::Current ? World::Get() : nullptr;
            const GunSoundTable* const table = world ? world->GunSounds.Get() : nullptr;
            if (!table || !table->Weapons)
                return {};
            return { table->Weapons.Get(), table->Count };
        }

        /// @param weapon Requested weapon.
        /// @return The local set if the mission has any voices for the weapon.
        const GunVoices* InLevel(std::uint64_t weapon) noexcept
        {
            const auto entries = Entries();
            const auto match = std::ranges::find(entries, weapon, &GunVoices::Weapon);
            return match != entries.end() && (match->CommonCount || match->SquadCount) ? &*match : nullptr;
        }
    }

    bool WeaponSounds::Install(HookGroup& hooks)
    {
        if (!GunSoundTable::Find || !SoundDictionary::Search || !Wave::Create || !GetHost().DirectSound)
        {
            Logger::Warn("equipment: gun sounds unsupported");
            return false;
        }
        // Neither search touches XMM, and their callers may know it.
        hooks.HookFunction(GunSoundTable::Find, [this](auto& original, GPointer<void> owner, std::uint32_t low, std::uint32_t high, std::int32_t type, std::int32_t shooter) -> GPointer<GunVoice>
        {
            const GPointer<GunVoice> found = original(owner, low, high, type, shooter);
            return found ? found : Voice((static_cast<std::uint64_t>(high) << 32) | low, type, shooter);
        }, bjit::guest::BindingTraits());
        hooks.HookFunction(SoundDictionary::Search, [this](auto& original, GPointer<SoundDictionary> dictionary, GPointer<const std::uint64_t> key, std::uint32_t random) -> GPointer<SoundSample>
        {
            const GPointer<SoundSample> found = original(dictionary, key, random);
            return found ? found : Sample(*key);
        }, bjit::guest::BindingTraits());
        installed = true;
        return true;
    }

    GPointer<GunVoice> WeaponSounds::Voice(std::uint64_t weapon, std::int32_t type, std::int32_t shooter) const
    {
        // The native lookup at 0x13D57E can fail for a gun carried only by
        // named squad members. Its samples work for other soldiers too.
        if (const auto* entry = InLevel(weapon); entry && entry->Squad && entry->SquadCount)
        {
            return entry->Squad + static_cast<std::ptrdiff_t>(static_cast<std::uint32_t>(shooter) % entry->SquadCount);
        }
        const std::shared_lock lock(guard);
        const auto found = arsenals.find(weapon);
        if (found == arsenals.end())
        {
            return nullptr;
        }
        const Arsenal& arsenal = found->second;
        if (type >= FirstSquad && type <= LastSquad)
        {
            const auto own = std::ranges::find_if(arsenal.Squad, [speaker = FirstSpeaker << (type - FirstSquad)](const GPointer<GunVoice>& voice)
            {
                return voice->Speaker == speaker;
            });
            if (own != arsenal.Squad.end())
            {
                return *own;
            }
        }
        // A weapon only the squad fires has no common voice: an enemy takes one of the squad's.
        const auto& voices = arsenal.Common.empty() ? arsenal.Squad : arsenal.Common;
        return voices[static_cast<std::uint32_t>(shooter) % voices.size()];
    }

    std::uint64_t WeaponSounds::GetWeapon(GPointer<const GunVoice> voice) const
    {
        if (!voice)
            return 0;
        const auto contains = [voice](GPointer<GunVoice> first, std::uint32_t count)
        {
            if (!first || voice.GetAddress() < first.GetAddress())
                return false;
            const auto offset = voice.GetAddress() - first.GetAddress();
            return offset % sizeof(GunVoice) == 0 && offset / sizeof(GunVoice) < count;
        };
        for (const auto& entry : Entries())
        {
            if (contains(entry.Common, entry.CommonCount) || contains(entry.Squad, entry.SquadCount))
                return entry.Weapon;
        }

        // An imported definition has a stable address of its own even when
        // several weapons share the same sample. Match by voice, not sample.
        const auto matches = [voice](GPointer<GunVoice> candidate)
        {
            return candidate.GetAddress() == voice.GetAddress();
        };
        const std::shared_lock lock(guard);
        for (const auto& [weapon, arsenal] : arsenals)
        {
            if (std::ranges::any_of(arsenal.Common, matches) || std::ranges::any_of(arsenal.Squad, matches))
                return weapon;
        }
        return 0;
    }

    GPointer<SoundSample> WeaponSounds::Sample(std::uint64_t key) const
    {
        const std::shared_lock lock(guard);
        const auto found = samples.find(key);
        return found != samples.end() ? found->second : nullptr;
    }

    bool WeaponSounds::Copy(std::span<const std::byte> level, std::uint64_t weapon, Arsenal& arsenal)
    {
        const auto table = Read<SoundTableFile>(level, 0);
        for (std::size_t index = 0; table && index < table->Count; ++index)
        {
            const std::size_t at = table->Weapons + index * sizeof(GunVoices);
            const auto entry = Read<GunVoices>(level, at);
            if (!entry)
            {
                return false;
            }
            if (entry->Weapon != weapon)
            {
                continue;
            }
            const auto copy = [&](GPointer<GunVoice> offset, std::uint32_t count, std::vector<GPointer<GunVoice>>& voices)
            {
                for (std::uint32_t number = 0; number < count; ++number)
                {
                    const auto voice = Read<GunVoice>(level, at + offset.GetAddress() + number * sizeof(GunVoice));
                    const GPointer<GunVoice> kept = voice ? GAllocator::Allocate<GunVoice>() : nullptr;
                    if (!kept)
                    {
                        return false;
                    }
                    *kept = *voice;
                    voices.push_back(kept);
                }
                return true;
            };
            return copy(entry->Common, entry->CommonCount, arsenal.Common) && copy(entry->Squad, entry->SquadCount, arsenal.Squad) && !(arsenal.Common.empty() && arsenal.Squad.empty());
        }
        return false;
    }

    bool WeaponSounds::Load(std::span<const std::byte> bank, const Arsenal& arsenal)
    {
        std::map<std::uint64_t, bool> wanted;
        for (const auto* const voices : { &arsenal.Common, &arsenal.Squad })
        {
            for (const GPointer<GunVoice>& voice : *voices)
            {
                ForEachName(*voice, [&](std::uint64_t name)
                {
                    if (name != 0)
                    {
                        wanted.try_emplace(name, samples.contains(name));
                    }
                });
            }
        }
        const SoundSystem* const speaker = SoundSystem::Get();
        const auto header = Read<BankHeader>(bank, 0);
        if (!speaker || !speaker->Device || !header || header->Magic != BankMagic)
        {
            return false;
        }
        const std::size_t limit = bank.size() / sizeof(BankLink);
        std::uint32_t at = header->First;
        for (std::size_t visited = 0; at != BankList && visited < limit; ++visited)
        {
            const auto link = Read<BankLink>(bank, at);
            const auto source = link ? Read<BankWave>(bank, link->Wave) : std::nullopt;
            if (!source || source->Name >= bank.size())
            {
                return false;
            }
            at = link->Next;
            const std::string_view rest(reinterpret_cast<const char*>(bank.data()) + source->Name, bank.size() - source->Name);
            const std::string_view name = rest.substr(0, std::min(rest.find('\0'), ResourceKey::Length));
            const auto key = ResourceKey::Encode(name);
            const auto found = key ? wanted.find(*key) : wanted.end();
            if (found == wanted.end() || found->second)
            {
                continue;
            }
            const std::size_t data = static_cast<std::size_t>(header->Data) + source->Samples;
            if (source->Codec != BankPCM || data > bank.size() || source->Size > bank.size() - data)
            {
                return false;
            }
            // The wave driver addresses this relative to the shared buffer. DirectSound
            // must know which additional sample ranges the driver may select.
            const GPointer<void> memory(GetHost().DirectSound->AllocateSampleBank(source->Size));
            const GPointer<WaveFormat> format = GAllocator::Allocate<WaveFormat>();
            const GPointer<Wave> wave = GAllocator::Allocate<Wave>();
            const GPointer<SoundSample> sample = GAllocator::Allocate<SoundSample>();
            if (!memory || !format || !wave || !sample)
            {
                return false;
            }
            std::memcpy(memory.Get(), bank.data() + data, source->Size);
            *format = {};
            format->Rate = source->Rate;
            format->Codec = WaveFormat::PCM.GetPointer();
            format->Size = source->Size;
            format->Bits = source->Bits;
            format->Channels = source->Channels;
            *wave = {};
            *sample = {};
            WavePlacement::Set(memory, source->Size);
            constexpr std::uint32_t Positional = 1;
            const bool made = static_cast<bool>(Wave::Create(speaker->Device, format, format, Positional, wave));
            GAllocator::Free(format);
            if (!made)
            {
                return false;
            }
            sample->Methods = SoundSample::Table.GetPointer();
            sample->Key = *key;
            sample->VariantCount = 1;
            sample->Data = wave;
            const std::unique_lock lock(guard);
            samples.emplace(*key, sample);
            found->second = true;
        }
        return std::ranges::all_of(wanted, &std::pair<const std::uint64_t, bool>::second);
    }

    bool WeaponSounds::Require(std::uint64_t weapon)
    {
        if (!installed || !Mission::Levels)
        {
            return false;
        }
        if (arsenals.contains(weapon) || InLevel(weapon))
        {
            return true;
        }
        const auto* const disc = GetRunner().Disc;
        if (!disc)
        {
            return false;
        }
        const auto source = Source(weapon);
        for (std::size_t index = 0; index < Mission::Count; ++index)
        {
            const auto level = Mission::Levels.Get()[index];
            Arsenal arsenal;
            if (!Copy(disc->ReadFile(std::format("levels/level_{:02}/stg_0001/StLevel.bin", level)), source, arsenal))
            {
                continue;
            }
            if (!Load(disc->ReadFile(std::format("levels/level_{:02}/stg_0001/AIWpns.awd", level)), arsenal))
            {
                Logger::Warn("equipment: gun sounds {} level {}: load failed", ResourceKey::Decode(weapon), level);
                return false;
            }
            Logger::Info("equipment: gun sounds {} from level {}, voices {}", ResourceKey::Decode(weapon), level, arsenal.Common.size() + arsenal.Squad.size());
            const std::unique_lock lock(guard);
            arsenals.emplace(weapon, std::move(arsenal));
            return true;
        }
        return false;
    }
}
