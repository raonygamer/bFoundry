#pragma once

#include <foundry/Export.hpp>

#include <foundry/input/controls/GamepadLayout.hpp>

#include <foundry/GPointer.hpp>

#include <runner/Input.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace foundry::i18n
{
    class Catalog;
    class GameText;
}

namespace foundry::input
{
    class Controls;
}

namespace foundry::interface
{
    class PromptAtlas;

    // The buttons the game's text names as it asks for one, shown as bound: the front end's
    // hints, "PRESS X :", and the pickups' prompts on the HUD, as the key bound or the
    // controller's button, as artwork where the atlas has it. The game's own prompts are
    // made again as the bindings or the device in use change.
    class FOUNDRY_API InlinePrompts
    {
    public:
        InlinePrompts(const PromptAtlas& promptAtlas, input::Controls& playerControls, const i18n::Catalog& textCatalog) noexcept :
            atlas(promptAtlas),
            controls(playerControls),
            catalog(textCatalog)
        {
        }

        InlinePrompts(const InlinePrompts&) = delete;
        InlinePrompts& operator=(const InlinePrompts&) = delete;

        // Rewrites the hints through text, which must not use them past the prompts: false
        // where they were bound already, or the game's code is not as expected.
        bool Bind(i18n::GameText& text);

        // Writes the pickups' prompts where the bindings or the device in use changed. On
        // the title's thread, each front-end update.
        void Update();

    private:
        // What the prompts are written for.
        struct FOUNDRY_API Bindings
        {
            bool Keyboard = false;
            runner::ControllerFamily Family = runner::ControllerFamily::Generic;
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

        Bindings GetBindings(bool keyboard) const;
        ButtonText Button(std::int32_t action, const Bindings& bindings) const;
        std::string_view HintButton(std::uint32_t id) const;
        std::string HintText(std::string_view gameHint, std::string_view button) const;

        const PromptAtlas& atlas;
        input::Controls& controls;
        const i18n::Catalog& catalog;
        std::optional<Bindings> last;
        // The pickups' prompts, a slot each, in the game's memory, kept for the process.
        GPointer<char> storage;
        std::array<GPointer<const char>, 4> original = {};
    };
}
