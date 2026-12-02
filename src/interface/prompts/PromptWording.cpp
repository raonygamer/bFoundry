#include "PromptWording.hpp"
#include "i18n/game/RetailText.hpp"
#include <blackout/GamepadBindings.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/ServiceRef.hpp>
#include <optional>

namespace presentation
{
    namespace
    {
        std::optional<blackout::ServiceRef<blackout::PointerInput>> s_Pointer;
        std::optional<blackout::ServiceRef<blackout::GamepadHardware>> s_Pad;

        // MainUS and MainUK/Fr/Ge/It/Sp use the same retail string IDs.
        struct PromptIDs
        {
            static constexpr std::uint32_t Storage[]{ 0x19B4BC38, 0x2A936AE5, 0x8F04CF0E, 0x9A38BEB8, 0xCE4ACBAA, 0xFF23111D };
            static constexpr std::uint32_t Start[]{ 0x2FCCE936, 0x905E4EE0, 0x661A3A37 };
            static constexpr std::uint32_t Confirm[]{ 0x01BBE675, 0x44C20325, 0x51363FD2, 0x7F5886E4, 0xD3242A98 };
            static constexpr std::uint32_t Back[]{ 0x27F09FC9 };
        };

        void replace(std::string& text, std::string_view from, std::string_view to)
        {
            for (std::size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size())
                text.replace(at, from.size(), to);
        }

        // Replace complete phrases before the bare console name to retain articles and agreement.
        constexpr std::string_view s_ConsoleWords[][2] = {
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
        };

        std::string storage(std::string_view source, std::string_view)
        {
            std::string result(source);
            for (const auto& [from, to] : s_ConsoleWords)
                replace(result, from, to);
            return result;
        }

        std::string startButton(std::string_view source, std::string_view button)
        {
            std::string result(source);
            replace(result, "start", button);
            replace(result, "START", button);
            return result;
        }

        std::string keyboardButton(std::string_view source, std::string_view button)
        {
            std::string result(source);
            replace(result, button == "ENTER" ? "\xC2\xB2" : "\xC2\xB9", button);
            return result;
        }
    }

    bool PromptWording::start(const blackout::ModAPI& api)
    {
        if (!s_Pointer.emplace(api, blackout::PointerInputService) || !s_Pad.emplace(api, blackout::GamepadHardwareService))
            return false;
        using Rule = localization::RetailText::Substitution;
        static constexpr Rule s_Storage{ nullptr, storage };
        static constexpr Rule s_Start{ []() -> std::string_view
        {
            return (**s_Pointer).keyboardActive() ? "ENTER" : (**s_Pad).prompt(12).Label;
        }, startButton };
        static constexpr Rule s_Confirm{ []() -> std::string_view
        {
            return (**s_Pointer).keyboardActive() ? "ENTER" : "";
        }, keyboardButton };
        static constexpr Rule s_Back{ []() -> std::string_view
        {
            return (**s_Pointer).keyboardActive() ? "ESC" : "";
        }, keyboardButton };
        auto& text = localization::RetailText::instance();
        return text.bindSubstitution(PromptIDs::Storage, s_Storage) && text.bindSubstitution(PromptIDs::Start, s_Start) &&
               text.bindSubstitution(PromptIDs::Confirm, s_Confirm) && text.bindSubstitution(PromptIDs::Back, s_Back);
    }

    void PromptWording::stop()
    {
        s_Pointer.reset();
        s_Pad.reset();
    }
}
