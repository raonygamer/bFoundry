#pragma once
#include <blackout/ModAPI.hpp>

namespace localization
{
    class RetailSpeech
    {
    public:
        static bool start(const blackout::ModAPI& api);

    private:
        static void bankPath(X86Context* cpu, std::uint8_t* base);
        static void streamPath(X86Context* cpu, std::uint8_t* base);
        static void checkLanguage(X86Context* cpu, std::uint8_t* base);
        static inline blackout::GuestFunction s_Bank{}, s_Stream{}, s_Check{};
    };
}
