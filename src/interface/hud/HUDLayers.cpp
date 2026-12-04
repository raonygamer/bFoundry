#include "HUDLayers.hpp"
#include "GameCanvas.hpp"
#include <algorithm>
#include <blackout/Context.hpp>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace presentation
{
    namespace
    {
        const blackout::ModAPI* s_API{};
        std::optional<blackout::ServiceRef<blackout::ServiceDirectory>> s_Directory;
        blackout::GuestFunction s_Present{};
        std::uint64_t s_Revision = UINT64_MAX;
        // the game's HUD, and what stands over everything
        std::vector<std::string> s_Game, s_Over;
        bool s_Beneath{}; // the game's layers went under the menu this frame

        struct Scene
        {
            static constexpr unsigned Finish = 0x1762b0, BeforePresent = 0x20f8bf;
        };

        void gather(const char* prefix, std::vector<std::string>& names)
        {
            names.clear();
            (*s_Directory)->visit(prefix, &names, [](void* data, const char* name)
            {
                static_cast<std::vector<std::string>*>(data)->emplace_back(name);
            });
            std::ranges::sort(names);
        }

        void refresh()
        {
            const auto revision = (*s_Directory)->revision();
            if (revision == s_Revision)
                return;
            gather(blackout::HUDGamePrefix, s_Game);
            gather(blackout::HUDLayerPrefix, s_Over);
            s_Revision = revision;
        }

        // draws the layers that show on the canvas asked for at each, none while there is no canvas
        template <class Canvas>
        void draw(const std::vector<std::string>& names, Canvas&& canvas)
        {
            for (const auto& name : names)
            {
                blackout::ServiceRef<blackout::HUDLayer> layer(*s_API, name.c_str());
                if (!layer || !layer->visible())
                    continue;
                if (const blackout::HUDCanvas* surface = canvas())
                    layer->draw(*surface);
            }
        }

        void finish(X86Context* cpu, std::uint8_t* base)
        {
            const auto caller = *blackout::GPointer<const unsigned>(cpu->esp);
            s_Present(cpu, base);
            if (caller != Scene::BeforePresent)
                return;
            refresh();
            auto& surface = GameCanvas::instance();

            struct Pass
            {
                GameCanvas& Surface;
                std::optional<blackout::HUDCanvas> Canvas;

                const blackout::HUDCanvas* begin()
                {
                    if (!Canvas && Surface.begin())
                        Canvas = Surface.canvas();
                    return Canvas ? &*Canvas : nullptr;
                }

                ~Pass()
                {
                    if (Canvas)
                        Surface.end();
                }
            } pass{ surface };

            const auto open = [&pass]
            {
                return pass.begin();
            };
            if (!std::exchange(s_Beneath, false))
                draw(s_Game, open);
            draw(s_Over, open);
        }
    }

    void HUDLayers::drawBeneathMenu()
    {
        if (!s_Directory)
            return;
        refresh();
        GameCanvas::instance().drawInMovie([](const blackout::HUDCanvas& canvas)
        {
            draw(s_Game, [&canvas]
            {
                return &canvas;
            });
            s_Beneath = true;
        });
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
        s_Game.clear();
        s_Over.clear();
        s_Revision = UINT64_MAX;
        s_Beneath = false;
        s_API = nullptr;
    }
}
