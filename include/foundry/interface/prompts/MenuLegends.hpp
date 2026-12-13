#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/ui/scene/ButtonGlyphs.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::input
{
    class ActiveDevice;
}

namespace foundry::interface
{
    class ControllerArtwork;
    class MenuArtwork;

    // The menus' footers, each a button's glyph and what it does, as the player plays: the
    // keyboard's key, or the controller's own button, in place of the console's. The
    // footer's button is told from its names: confirm, back, start or the pad's up and down.
    // On the title's thread, as the menus' movie draws.
    class FOUNDRY_API MenuLegends final : public ui::scene::ButtonGlyphs
    {
    public:
        explicit MenuLegends(MenuArtwork& menuArtwork) noexcept :
            artwork(menuArtwork)
        {
        }

        // The controllers' names for their buttons, and which device the player uses; none
        // while there is no input, when the footers are left as they are. Before the title
        // runs, outliving the legends.
        void SetInput(const ControllerArtwork* controllerArtwork, const input::ActiveDevice* activeDevice) noexcept
        {
            controllers = controllerArtwork;
            device = activeDevice;
        }

        // The button a footer's names say it is for, by the console's controller's order, or -1.
        static std::int32_t Legend(std::string_view names) noexcept;

        // The image of button's glyph, by the console's controller's order, or of key's, as
        // "K:ENTER", while the keyboard is used: the prompts' artwork's, 1 plus its index, or
        // 0 while there is no input. For the runtime's own scenes.
        std::uint32_t Glyph(std::int32_t button, std::string_view key) const override;
        // The device in use and the controller's family, which the glyphs follow.
        std::uint64_t GetState() const override;

        // Shows button's glyph, by the console's controller's order, or key's while the
        // keyboard is used, left of text, a clip the runtime added to a footer, until shown
        // again or hidden. Placed only while text is in the movie decorated, and forgotten once
        // another clip is where text was.
        void Show(GPointer<apt::CIH> text, std::int32_t button, std::string key);
        void Hide(GPointer<apt::CIH> text);

        // Places the glyphs of the footers under root, the menus' movie.
        void Decorate(GPointer<apt::CIH> root);

    private:
        // A command's clip, with what told it apart as it was shown: once its page has gone,
        // Apt may make another clip where it was, which the command is not for.
        struct Command
        {
            GPointer<apt::CIH> Text;
            GPointer<apt::CIH> Parent;
            bjit::guest::Address Data;
            std::string Name;
            std::int32_t Button;
            std::string Key;
            // Whether this draw's glyph is placed, as a clip may be reached twice.
            bool Placed = false;

            bool ShowsAt(GPointer<apt::CIH> clip) const noexcept
            {
                return clip->Parent == Parent && clip->Data == Data && clip->GetName() == Name;
            }
        };

        // Places clip's glyph, where it is a command's: whether it is.
        bool PlaceCommand(GPointer<apt::CIH> clip, bool keyboard);
        void Place(GPointer<apt::CIH> root, bool keyboard, unsigned depth);
        std::int32_t Action(GPointer<apt::CIH> group, GPointer<apt::CIH> text) const;

        MenuArtwork& artwork;
        const ControllerArtwork* controllers = nullptr;
        const input::ActiveDevice* device = nullptr;
        std::vector<Command> commands;
    };
}
