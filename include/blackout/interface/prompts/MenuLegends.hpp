#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>

#include <blackout/GPointer.hpp>

#include <cstdint>
#include <string_view>

namespace blackout::input
{
    class ActiveDevice;
}

namespace blackout::interface
{
    class ControllerArtwork;
    class MenuArtwork;

    // The menus' footers, each a button's glyph and what it does, as the player plays: the
    // keyboard's key, or the controller's own button, in place of the console's. The
    // footer's button is told from its names: confirm, back, start or the pad's up and down.
    // On the title's thread, as the menus' movie draws.
    class BLACKOUT_API MenuLegends
    {
    public:
        explicit MenuLegends(MenuArtwork& artwork) noexcept :
            m_Artwork(artwork)
        {
        }

        // The controllers' names for their buttons, and which device the player uses; none
        // while there is no input, when the footers are left as they are. Before the title
        // runs, outliving the legends.
        void setInput(const ControllerArtwork* controllers, const input::ActiveDevice* device) noexcept
        {
            m_Controllers = controllers;
            m_Device = device;
        }

        // The button a footer's names say it is for, by the console's controller's order, or -1.
        static std::int32_t legend(std::string_view names) noexcept;

        // Places the glyphs of the footers under root, the menus' movie.
        void decorate(GPointer<apt::CIH> root);

    private:
        void place(GPointer<apt::CIH> root, bool keyboard, unsigned depth);
        std::int32_t action(GPointer<apt::CIH> group, GPointer<apt::CIH> text) const;

        MenuArtwork& m_Artwork;
        const ControllerArtwork* m_Controllers = nullptr;
        const input::ActiveDevice* m_Device = nullptr;
    };
}
