#pragma once
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/SceneSnapshot.hpp>

namespace ui
{
    struct MovieFrontend
    {
        retail::MenuRequest Page;
        blackout::Padding<0x390F - sizeof(retail::MenuRequest)> BeforeReady;
        std::uint8_t Ready;

        bool acceptsInput() const
        {
            return Ready && Page.InputEnabled && !Page.InputHeldOff && !Page.Leaving;
        }

        bool toStage(float& x, float& y) const;
    };

    static_assert(offsetof(MovieFrontend, Ready) == 0x390F);

    class MoviePageState
    {
    public:
        bool update(const MovieFrontend* page, const blackout::SceneSnapshot* snapshot);
        void release(const blackout::SceneSnapshot* snapshot);

    private:
        bool m_Paused{}, m_Held{};
    };
}
