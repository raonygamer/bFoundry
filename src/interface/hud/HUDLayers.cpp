#include "HUDLayers.hpp"
#include "GameCanvas.hpp"
#include <algorithm>
#include <blackout/Context.hpp>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>
#include <optional>
#include <string>
#include <vector>

namespace presentation
{
    namespace
    {
        const blackout::ModAPI* s_API{};
        std::optional<blackout::ServiceRef<blackout::ServiceDirectory>> s_Directory;
        blackout::GuestFunction s_Present{};
        std::vector<std::string> s_Names;
        std::uint64_t s_Revision = UINT64_MAX;

        struct Scene
        {
            static constexpr unsigned Finish = 0x1762b0, BeforePresent = 0x20f8bf;
        };

        void finish(X86Context* cpu, std::uint8_t* base)
        {
            const auto caller = *blackout::GPointer<const unsigned>(cpu->esp);
            s_Present(cpu, base);
            if (caller != Scene::BeforePresent)
                return;
            const auto revision = (*s_Directory)->revision();
            if (revision != s_Revision)
            {
                s_Names.clear();
                (*s_Directory)->visit(blackout::HUDLayerPrefix, nullptr, [](void*, const char* name)
                {
                    s_Names.emplace_back(name);
                });
                std::ranges::sort(s_Names);
                s_Revision = revision;
            }
            auto& surface = GameCanvas::instance();

            struct Pass
            {
                GameCanvas& Surface;
                bool Began{};

                ~Pass()
                {
                    if (Began)
                        Surface.end();
                }
            } pass{ surface };

            for (const auto& name : s_Names)
            {
                blackout::ServiceRef<blackout::HUDLayer> layer(*s_API, name.c_str());
                if (!layer || !layer->visible())
                    continue;
                if (!pass.Began && !surface.begin())
                    break;
                pass.Began = true;
                layer->draw(surface.canvas());
            }
        }
    }

    bool HUDLayers::start(const blackout::ModAPI& api)
    {
        s_API = &api;
        return s_Directory.emplace(api, blackout::ServiceDirectoryService) && api.registerHook(Scene::Finish, finish, &s_Present);
    }

    void HUDLayers::stop()
    {
        GameCanvas::instance().release();
        s_Directory.reset();
        s_Names.clear();
        s_Revision = UINT64_MAX;
        s_API = nullptr;
    }
}
