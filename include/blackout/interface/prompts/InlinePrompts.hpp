#pragma once

#include <blackout/Export.hpp>

#include <blackout/input/controls/GamepadLayout.hpp>

#include <blackout/GPointer.hpp>

#include <brunner/Input.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace blackout::i18n
{
    class Catalog;
    class GameText;
}

namespace blackout::input
{
    class Controls;
}

namespace blackout::interface
{
    class PromptAtlas;

    // The buttons the game's text names as it asks for one, shown as bound: the front end's
    // hints, "PRESS X :", and the pickups' prompts on the HUD, as the key bound or the
    // controller's button, as artwork where the atlas has it. The game's own prompts are
    // made again as the bindings or the device in use change.
    class BLACKOUT_API InlinePrompts
    {
    public:
        InlinePrompts(const PromptAtlas& atlas, input::Controls& controls, const i18n::Catalog& catalog) noexcept :
            m_Atlas(atlas),
            m_Controls(controls),
            m_Catalog(catalog)
        {
        }

        InlinePrompts(const InlinePrompts&) = delete;
        InlinePrompts& operator=(const InlinePrompts&) = delete;

        // Rewrites the hints through text, which must not use them past the prompts: false
        // where they were bound already, or the game's code is not as expected.
        bool bind(i18n::GameText& text);

        // Writes the pickups' prompts where the bindings or the device in use changed. On
        // the title's thread, each front-end update.
        void update();

    private:
        // What the prompts are written for.
        struct BLACKOUT_API Bindings
        {
            bool Keyboard = false;
            brunner::ControllerFamily Family = brunner::ControllerFamily::Generic;
            std::uint64_t KeyboardRevision = 0;
            input::GamepadLayout Pad;

            bool operator==(const Bindings& other) const noexcept;
        };

        struct ButtonText
        {
            std::string Label;
            // Whether Label is the atlas's character, not a name.
            bool Glyph = false;
        };

        Bindings bindings(bool keyboard) const;
        ButtonText button(std::int32_t action, const Bindings& bindings) const;
        std::string_view hintButton(std::uint32_t id) const;
        std::string hintText(std::string_view original, std::string_view button) const;

        const PromptAtlas& m_Atlas;
        input::Controls& m_Controls;
        const i18n::Catalog& m_Catalog;
        std::optional<Bindings> m_Last;
        // The pickups' prompts, a slot each, in the game's memory, kept for the process.
        GPointer<char> m_Storage;
        std::array<GPointer<const char>, 4> m_Original = {};
    };
}
