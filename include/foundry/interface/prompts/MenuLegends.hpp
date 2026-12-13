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

    /// The menus' footers, each a button's glyph and what it does, as the player plays: the keyboard's key, or
    /// the controller's own button, in place of the console's. The footer's button is told from its names:
    /// confirm, back, start or the pad's up and down. On the title's thread, as the menus' movie draws.
    class FOUNDRY_API MenuLegends final : public ui::scene::ButtonGlyphs
    {
    public:
        /// Connects footer detection to a shared placement list.
        ///
        /// @param menuArtwork Artwork service borrowed for the lifetime of the legends.
        explicit MenuLegends(MenuArtwork& menuArtwork) noexcept :
            artwork(menuArtwork)
        {
        }

        /// Selects the sources of input-specific footer glyphs.
        ///
        /// @note Install before the title starts and retain the sources while decorating movies.
        /// @param controllerArtwork Controller label provider, or null to keep original prompts.
        /// @param activeDevice Active device query, or null to keep original prompts.
        void SetInput(const ControllerArtwork* controllerArtwork, const input::ActiveDevice* activeDevice) noexcept
        {
            controllers = controllerArtwork;
            device = activeDevice;
        }

        /// Infers a footer action from its clip and variable names, ignoring case.
        ///
        /// @param names Combined names of the footer and its text binding.
        /// @return Console button index, or -1 if the names give no recognized action.
        static std::int32_t Legend(std::string_view names) noexcept;

        /// Looks up the current device's footer symbol for a runtime scene.
        ///
        /// @param button Physical button in console order.
        /// @param key Keyboard artwork key such as "K:ENTER".
        /// @return One-based artwork number, or zero for missing input or artwork.
        std::uint32_t Glyph(std::int32_t button, std::string_view key) const override;
        /// Encodes the device choice and controller family for glyph invalidation.
        ///
        /// @return Family shifted left by one with keyboard use in bit zero, or zero without input.
        std::uint64_t GetState() const override;

        /// Registers or replaces a runtime footer command beside a live caption.
        ///
        /// @note Decoration forgets the registration if Apt has reused the clip for another instance.
        /// @param text Caption clip, ignored if null.
        /// @param button Physical controller button in console order.
        /// @param key Keyboard artwork key retained by the command.
        void Show(GPointer<apt::CIH> text, std::int32_t button, std::string key);
        /// Forgets any command registered at the supplied clip address.
        ///
        /// @param text Previously registered caption.
        void Hide(GPointer<apt::CIH> text);

        /// Rebuilds the visible menu's footer placements and hides originals only for successful replacements.
        ///
        /// @param root Menu movie, or null to clear placements.
        void Decorate(GPointer<apt::CIH> root);

    private:
        /// A command's clip, with what told it apart as it was shown: once its page has gone, Apt may make
        /// another clip where it was, which the command is not for.
        struct Command
        {
            GPointer<apt::CIH> Text;   ///< Caption address used to find the command.
            GPointer<apt::CIH> Parent; ///< Enclosing clip recorded at registration.
            bjit::guest::Address Data; ///< Original instance data address.
            std::string Name;          ///< Copy of the registered instance name.
            std::int32_t Button;       ///< Physical button to depict for a controller.
            std::string Key;           ///< Keyboard artwork key retained at registration.
            /// Whether this draw's glyph is placed, as a clip may be reached twice.
            bool Placed = false;

            /// Verifies the instance identity at a previously matched address.
            ///
            /// @param clip Live clip at the registered address.
            /// @return True if parent, data and name still match.
            bool ShowsAt(GPointer<apt::CIH> clip) const noexcept
            {
                return clip->Parent == Parent && clip->Data == Data && clip->GetName() == Name;
            }
        };

        /// Places a matching runtime command once per draw, dropping a reused address.
        ///
        /// @param clip Live clip to check.
        /// @param keyboard Use the keyboard label when true.
        /// @return True for a matching registered command, including one already placed.
        bool PlaceCommand(GPointer<apt::CIH> clip, bool keyboard);
        /// Searches a bounded number of clips for footer groups, switching visible glyphs only when artwork is
        /// available.
        ///
        /// @note The pad's arrows are unnamed children below Text. Other footers pair Button and Text.
        /// @param root Current display list owner.
        /// @param keyboard Whether to substitute keyboard glyphs.
        /// @param depth Further descents permitted below this list.
        void Place(GPointer<apt::CIH> root, bool keyboard, unsigned depth);
        /// Combines group and text variable names for footer identification.
        ///
        /// @param group Footer containing the named parts.
        /// @param text Text clip whose descendants may hold the bound name.
        /// @return Recognized console button index or -1.
        std::int32_t Action(GPointer<apt::CIH> group, GPointer<apt::CIH> text) const;

        MenuArtwork& artwork;                           ///< Shared registry of icons to capture.
        const ControllerArtwork* controllers = nullptr; ///< Optional borrowed source of controller artwork.
        const input::ActiveDevice* device = nullptr;    ///< Optional borrowed selector for keyboard prompts.
        std::vector<Command> commands;                  ///< Runtime-added footer captions retained across draws.
    };
}
