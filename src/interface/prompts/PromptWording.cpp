#include <blackout/interface/prompts/PromptWording.hpp>

#include <blackout/i18n/GameText.hpp>
#include <blackout/input/controls/ActiveDevice.hpp>
#include <blackout/interface/prompts/ControllerArtwork.hpp>

#include <array>
#include <string>
#include <string_view>

namespace blackout::interface
{
    namespace
    {
        // The strings about saving to the console's storage.
        constexpr std::array<std::uint32_t, 6> StorageText = { 0x19B4BC38, 0x2A936AE5, 0x8F04CF0E, 0x9A38BEB8, 0xCE4ACBAA, 0xFF23111D };
        // The strings that ask for START.
        constexpr std::array<std::uint32_t, 3> StartText = { 0x2FCCE936, 0x905E4EE0, 0x661A3A37 };
        // The strings with the confirm button's glyph, ².
        constexpr std::array<std::uint32_t, 5> ConfirmText = { 0x01BBE675, 0x44C20325, 0x51363FD2, 0x7F5886E4, 0xD3242A98 };
        // The string with the back button's glyph, ¹.
        constexpr std::array<std::uint32_t, 1> BackText = { 0x27F09FC9 };

        constexpr std::int32_t StartButton = 12;
        constexpr std::string_view EnterKey = "ENTER";
        constexpr std::string_view EscapeKey = "ESC";

        // Whole phrases before the console's bare name, which keeps their articles and
        // agreement, in English, French, German, Italian and Spanish.
        constexpr std::array<std::array<std::string_view, 2>, 16> ConsoleWords = { {
            { "XBOX CONSOLE", "PC" },
            { "XBOX HARD DISK", "HARD DISK" },
            { "la console Xbox", "le PC" },
            { "disque dur Xbox", "disque dur" },
            { "La Xbox", "Le PC" },
            { "DIE XBOX-KONSOLE", "DEN PC" },
            { "DIE XBOX-FESTPLATTE", "DIE FESTPLATTE" },
            { "DIE XBOX HAT", "DER PC HAT" },
            { "disco rigido di Xbox", "disco rigido" },
            { "spegnere Xbox", "spegnere il PC" },
            { "Xbox non", "Il PC non" },
            { "LA CONSOLA XBOX", "EL PC" },
            { "DISCO DE MEMORIA DE XBOX", "DISCO DE MEMORIA" },
            { "XBOX NO TIENE", "EL PC NO TIENE" },
            { "XBOX", "PC" },
            { "Xbox", "PC" },
        } };

        void replace(std::string& text, std::string_view from, std::string_view to)
        {
            for (std::size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size())
            {
                text.replace(at, from.size(), to);
            }
        }

        std::string storage(std::string_view source, std::string_view)
        {
            std::string result(source);
            for (const auto& [from, to] : ConsoleWords)
            {
                replace(result, from, to);
            }
            return result;
        }

        std::string startButton(std::string_view source, std::string_view button)
        {
            std::string result(source);
            replace(result, "start", button);
            replace(result, "START", button);
            return result;
        }

        // The game's font draws the controller's A as ² and its B as ¹.
        std::string keyboardButton(std::string_view source, std::string_view key)
        {
            std::string result(source);
            replace(result, key == EnterKey ? "\xC2\xB2" : "\xC2\xB9", key);
            return result;
        }
    }

    bool PromptWording::bind(i18n::GameText& text, const input::ActiveDevice& device, const ControllerArtwork& artwork)
    {
        using Rule = i18n::GameText::Substitution;
        const bool stored = text.bindSubstitution(StorageText, Rule{ .Argument = {}, .Format = storage });
        const bool started = text.bindSubstitution(StartText, Rule{ .Argument = [&device, &artwork](std::uint32_t)
        {
            return device.keyboardActive() ? EnterKey : artwork.physical(StartButton).Label;
        },
                                                                    .Format = startButton });
        const bool confirmed = text.bindSubstitution(ConfirmText, Rule{ .Argument = [&device](std::uint32_t)
        {
            return device.keyboardActive() ? EnterKey : std::string_view();
        },
                                                                        .Format = keyboardButton });
        const bool backed = text.bindSubstitution(BackText, Rule{ .Argument = [&device](std::uint32_t)
        {
            return device.keyboardActive() ? EscapeKey : std::string_view();
        },
                                                                  .Format = keyboardButton });
        return stored && started && confirmed && backed;
    }
}
