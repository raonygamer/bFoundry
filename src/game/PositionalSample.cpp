#include <foundry/game/PositionalSample.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/host/dsound/DirectSound.hpp>

#include <cstring>
#include <limits>

namespace foundry::game
{
    GPointer<black::SoundSample> CreatePositionalSample(const black::WaveBank::Entry& source)
    {
        using namespace black;
        const auto* speaker = SoundSystem::Get();
        const bool compressed = source.Encoding == WaveBank::Codec::ADPCM;
        if (!speaker || !speaker->Device || !GetHost().DirectSound || !Wave::Create || !SoundSample::Table ||
            !source.Key || !source.Rate || source.Channels != 1 || source.Data.empty() || source.Data.size() > std::numeric_limits<std::uint32_t>::max())
            return nullptr;
        if (compressed ? (source.Bits != 4 || source.Data.size() % 36 != 0) : (source.Encoding != WaveBank::Codec::PCM || (source.Bits != 8 && source.Bits != 16) || (source.Bits == 16 && source.Data.size() % 2 != 0)))
            return nullptr;
        const auto codec = compressed ? WaveFormat::ADPCM.GetPointer() : WaveFormat::PCM.GetPointer();
        if (!codec || !WavePlacement::Preset || !WavePlacement::Location || !WavePlacement::Size)
            return nullptr;
        const auto format = GAllocator::Allocate<WaveFormat>();
        const auto wave = GAllocator::Allocate<Wave>();
        const auto sample = GAllocator::Allocate<SoundSample>();
        const auto size = static_cast<std::uint32_t>(source.Data.size());
        // DirectSound resolves SetPlayRegion against the original driver bank
        // and additional ranges registered here. Do not consume the physical pool.
        const GPointer<void> memory(format && wave && sample ? GetHost().DirectSound->AllocateSampleBank(size) : 0);
        if (memory)
        {
            std::memcpy(memory.Get(), source.Data.data(), size);
            *format = {};
            format->Rate = source.Rate;
            format->Codec = codec;
            format->Size = size;
            format->Bits = source.Bits;
            format->Channels = source.Channels;
            *wave = {};
            *sample = {};
            WavePlacement::Set(memory, size);
            constexpr std::uint32_t Positional = 1;
            if (Wave::Create(speaker->Device, format, format, Positional, wave))
            {
                GAllocator::Free(format);
                sample->Methods = SoundSample::Table.GetPointer();
                sample->Key = source.Key;
                sample->VariantCount = 1;
                sample->Data = wave;
                return sample;
            }
            *WavePlacement::Preset.Get() = 0;
        }
        GAllocator::Free(format);
        GAllocator::Free(wave);
        GAllocator::Free(sample);
        return nullptr;
    }
}
