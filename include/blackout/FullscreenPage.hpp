#pragma once
#include <blackout/MenuFrame.hpp>
#include <blackout/MenuPage.hpp>
#include <string>

namespace blackout
{
    struct FullscreenMovie
    {
        const char *Page, *Holder, *SourceClip, *FirstButton, *Anchor;
        int BackdropDepth;
    };

    // Callbacks run on the frontend thread. The stage and its clips belong to the current movie.
    // The page owns its controls. The UI module owns the transition back to the originating Options page.
    struct FullscreenPage
    {
        bool (*Build)(const FullscreenMovie&, const MenuScript&);
        bool (*Input)(const MenuScript&);
        void (*Layout)(const MenuFrame&, MenuRowLayout&);
        int (*Legend)(std::uint32_t clip);

        static std::string serviceName(const char* screen)
        {
            return std::string(screen) + ".fullscreen";
        }
    };
}
