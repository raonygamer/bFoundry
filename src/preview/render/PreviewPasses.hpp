#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/PreviewPass.hpp>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace preview
{
    // The preview passes other mods publish, run over a view once it is drawn. Used on the render thread only; no
    // service is held between frames.
    class PreviewPasses
    {
    public:
        explicit PreviewPasses(const blackout::ModAPI& api) :
            m_API(api)
        {
        }

        // runs each pass in the order of their names
        void record(const blackout::PreviewFrame& frame);

    private:
        const blackout::ModAPI& m_API;
        std::vector<std::string> m_Names;
        std::uint64_t m_Revision = UINT64_MAX;
    };
}
