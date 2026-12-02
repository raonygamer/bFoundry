#pragma once
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

namespace subtitles
{
    // US XBE speech callbacks at 0x1537DF, 0x1533BA and 0x146EA0.
    struct SpeechEntry
    {
        blackout::Padding<8> Unknown;
    };

    struct SpeechBank
    {
        static constexpr blackout::GPointer<std::uint32_t> MissionBankSelection{ 0x2D0D78 };
        blackout::Padding<0x16> Unknown;
        std::uint16_t Count;
        blackout::GPointer<SpeechEntry> Entries;
    };

    struct SpeechSlot
    {
        blackout::Padding<4> Unknown;
        blackout::GPointer<SpeechEntry> Entry;
    };

    struct MissionSpeech
    {
        blackout::Padding<0x2C> Unknown;
        blackout::GPointer<SpeechSlot> Slot;
        blackout::Padding<0x1C> BeforeBank;
        blackout::GPointer<SpeechBank> Bank;
    };

    struct EnemySpeech
    {
        blackout::Padding<0x10> Unknown;
        blackout::GPointer<SpeechEntry> Entry;
        blackout::GPointer<SpeechBank> Bank;
    };

    struct StopVoiceFrame
    {
        std::uint32_t ReturnAddress;
        std::uint32_t Voice;
    };

    static_assert(sizeof(SpeechEntry) == 8 && offsetof(SpeechSlot, Entry) == 4);
    static_assert(offsetof(SpeechBank, Count) == 0x16 && offsetof(SpeechBank, Entries) == 0x18);
    static_assert(offsetof(MissionSpeech, Slot) == 0x2C && offsetof(MissionSpeech, Bank) == 0x4C);
    static_assert(offsetof(EnemySpeech, Entry) == 0x10 && offsetof(EnemySpeech, Bank) == 0x14);
    static_assert(offsetof(StopVoiceFrame, Voice) == 4);
}
