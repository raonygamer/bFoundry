#pragma once
#include "mods/services/SubtitleProvider.hpp"
#include <blackout/CaptionRenderer.hpp>
#include <blackout/ModAPI.hpp>

namespace subtitles
{
    class CaptionRenderer
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        static CaptionRenderer s_Instance;
        bool prepare();
        void draw(const blackout::CaptionCanvas& canvas) const;
        std::array<Caption, 2> m_Captions{};
    };
}
