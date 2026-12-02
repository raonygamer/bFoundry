#pragma once
#include "SpeechBank.hpp"
#include "SubtitleLibrary.hpp"
#include <blackout/RetailGameState.hpp>
#include <optional>

namespace subtitles
{
    class SubtitlePlayback
    {
    public:
        static SubtitlePlayback& instance();
        bool publish(const blackout::ModAPI& api, const char* directory);
        std::array<Caption, 2> current();

    private:
        struct Channel
        {
            std::uint32_t Voice{};
            blackout::GPointer<retail::World> World;
            unsigned Level{};
            float Start{};
            const Clip* ActiveClip{};
        };

        const SubtitleLibrary& library();
        void start(blackout::GPointer<SpeechBank> bank, blackout::GPointer<SpeechEntry> entry, std::uint32_t voice, bool shared);
        void mission(const X86Context& cpu);
        void enemy(const X86Context& cpu);
        void stop(std::uint32_t voice);
        std::array<Channel, 2> m_Channels{};
        const blackout::ModAPI* m_API{};
        std::filesystem::path m_Directory;
        std::optional<SubtitleLibrary> m_Library;
    };
}
