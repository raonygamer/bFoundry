#include "RetailSpeech.hpp"
#include "GameLanguage.hpp"
#include <blackout/Context.hpp>
#include <blackout/GPointer.hpp>

namespace localization
{
    namespace
    {
        // US executable used by both supported disc revisions.
        struct SpeechPath
        {
            static constexpr std::uint32_t Bank = 0x147B09, Stream = 0x154271;
            static constexpr blackout::GPointer<const blackout::GPointer<const char>> Suffixes{ 0x2AB3D4 };

            static std::uint32_t suffix(unsigned mission)
            {
                return Suffixes[GameLanguage::speechIndex(mission)].address();
            }
        };

        struct SpeechEligibility
        {
            static constexpr std::uint32_t CheckLanguage = 0x1407C1;
            static constexpr unsigned English = 1;
        };

    }

    bool RetailSpeech::start(const blackout::ModAPI& api)
    {
        return api.registerHook(SpeechPath::Bank, bankPath, &s_Bank) &&
               api.registerHook(SpeechPath::Stream, streamPath, &s_Stream) &&
               api.registerHook(SpeechEligibility::CheckLanguage, checkLanguage, &s_Check);
    }

    void RetailSpeech::bankPath(X86Context* cpu, std::uint8_t* base)
    {
        cpu->ecx = SpeechPath::suffix(cpu->edx);
        s_Bank(cpu, base);
    }

    void RetailSpeech::streamPath(X86Context* cpu, std::uint8_t* base)
    {
        cpu->ecx = SpeechPath::suffix(cpu->eax);
        s_Stream(cpu, base);
    }

    void RetailSpeech::checkLanguage(X86Context* cpu, std::uint8_t* base)
    {
        if (GameLanguage::usesLocalizedText())
            cpu->ecx = SpeechEligibility::English;
        s_Check(cpu, base);
    }
}
