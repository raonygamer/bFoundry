#pragma once
#include "mods/services/SubtitleProvider.hpp"
#include <blackout/ModAPI.hpp>
#include <filesystem>

namespace subtitles
{
    struct Clip
    {
        std::string Speaker;
        std::vector<Cue> Cues;
    };

    class SubtitleLibrary
    {
    public:
        static constexpr unsigned SharedBank = 9;
        SubtitleLibrary(const blackout::ModAPI& api, const std::filesystem::path& directory);
        const Clip* find(unsigned bank, unsigned index) const;

    private:
        std::array<std::vector<Clip>, SharedBank + 1> m_Banks;
    };
}
