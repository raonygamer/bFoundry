#include <foundry/interface/prompts/InlinePrompts.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/i18n/Catalog.hpp>
#include <foundry/i18n/GameText.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/interface/artwork/PromptAtlas.hpp>

#include <foundry/GAllocator.hpp>

#include <algorithm>

namespace foundry::interface
{
    /// Game identifiers, slot capacities and fallback artwork for prompt substitutions.
    namespace
    {
        /// String IDs used to identify action prompts.
        ///
        /// @note The front end's hints, "PRESS ¹ :", one for each of the game's actions, by GamepadLayout's
        ///       order; the same IDs in each of the game's languages.
        constexpr std::array<std::uint32_t, input::GamepadLayout::Count> HintTextIDs = {
            0x53773143,
            0xCA7E60F9,
            0x371C9983,
            0x401BA915,
            0x1C8B6988,
            0xD7C11E04,
            0xDDC13733,
            0xBCBBFDF2,
            0xBB8906E1,
            0xCA47AFA2,
            0x53DFD8F1,
            0xD4A32971,
            0x0A88862F,
            0xDC57E320,
            0x8D194B52,
            0xB900C989,
        };
        /// The longest a hint the game lays out may be.
        constexpr std::size_t HintCapacity = 32;

        /// The pickups' prompts: the text the HUD shows for each of these actions' buttons.
        constexpr std::array<std::int32_t, 4> PickupActions = { 3, 0, 1, 2 };
        constexpr std::size_t SlotSize = 64; ///< Bytes reserved for each pickup prompt including its terminator.

        /// The atlas's glyph for keys it has no keycap of.
        constexpr std::string_view AnyKey = "K:KEY";
    }

    bool InlinePrompts::Bindings::operator==(const Bindings& other) const noexcept
    {
        if (Keyboard != other.Keyboard)
        {
            return false;
        }
        return Revision == other.Revision && (Keyboard || Family == other.Family);
    }

    InlinePrompts::Bindings InlinePrompts::GetBindings(bool keyboard) const
    {
        Bindings result;
        result.Keyboard = keyboard;
        if (keyboard)
        {
            result.Revision = controls.GetMapping().GetRevision();
        }
        else
        {
            result.Family = controls.GetArtwork().GetFamily();
            result.Revision = controls.GetBindings().GetRevision();
        }
        return result;
    }

    InlinePrompts::ButtonText InlinePrompts::Button(std::int32_t action, const Bindings& bindings) const
    {
        if (bindings.Keyboard)
        {
            const std::string key = controls.GetMapping().ButtonKey(action);
            if (key.empty())
            {
                return {};
            }
            if (key.contains(" + "))
                return { key, false };
            std::string_view glyph = atlas.Character("K:" + key);
            if (glyph.empty())
            {
                glyph = atlas.Character(AnyKey);
            }
            return glyph.empty() ? ButtonText{ key, false } : ButtonText{ std::string(glyph), true };
        }
        const auto buttons = controls.GetBindings().GetButtons(action);
        if (!std::has_single_bit(buttons))
            return { ControllerArtwork::Combination(bindings.Family, buttons), false };
        const ButtonPrompt prompt = ControllerArtwork::Resolve(bindings.Family, std::countr_zero(buttons));
        const std::string_view glyph = atlas.Character(prompt.Icon);
        return glyph.empty() ? ButtonText{ std::string(prompt.Label), false } : ButtonText{ std::string(glyph), true };
    }

    std::string_view InlinePrompts::HintButton(std::uint32_t id) const
    {
        const auto row = std::ranges::find(HintTextIDs, id);
        if (row == HintTextIDs.end())
        {
            return {};
        }
        const auto action = static_cast<std::size_t>(row - HintTextIDs.begin());
        // Each thread's, until it asks for the same hint again, once the game's text has
        // taken it.
        thread_local std::array<std::string, HintTextIDs.size()> Buttons;
        Buttons[action] = Button(static_cast<std::int32_t>(action), GetBindings(controls.GetDevice().IsKeyboardActive())).Label;
        return Buttons[action];
    }

    std::string InlinePrompts::HintText(std::string_view gameHint, std::string_view button) const
    {
        bool found = false;
        const std::string press = catalog.GetText({}, "foundry-i18n/press", {}, found);
        std::string result = found ? i18n::Message::Upper(press) : std::string("PRESS");
        result += ' ';
        result += button;
        result += " :";
        return result.size() < HintCapacity ? result : std::string(gameHint);
    }

    bool InlinePrompts::Bind(i18n::GameText& text)
    {
        if (!black::FrontEnd::RebuildText)
        {
            return false;
        }
        return text.BindSubstitution(HintTextIDs, i18n::GameText::Substitution{ .Argument = [this](std::uint32_t id)
        {
            return HintButton(id);
        },
                                                                                .Format = [this](std::string_view gameHint, std::string_view button)
        {
            return HintText(gameHint, button);
        } });
    }

    void InlinePrompts::Update()
    {
        const Bindings next = GetBindings(controls.GetDevice().IsKeyboardActive());
        if (last == next)
        {
            return;
        }
        auto& slots = *black::Pickups::Prompts;
        if (!storage)
        {
            storage = GAllocator::Allocate<char>(static_cast<std::uint32_t>(SlotSize * slots.size()));
            if (!storage)
            {
                return;
            }
            original = slots;
        }
        for (std::size_t index = 0; index < slots.size(); ++index)
        {
            const GPointer<char> target = storage + static_cast<std::ptrdiff_t>(index * SlotSize);
            // A slot the game has changed since is its own.
            if (slots[index] != original[index] && slots[index] != GPointer<const char>(target))
            {
                continue;
            }
            const ButtonText text = Button(PickupActions[index], next);
            if (text.Label.empty() || text.Label.size() + (text.Glyph ? 2 : 0) >= SlotSize)
            {
                slots[index] = original[index];
                continue;
            }
            // A glyph has a space either side, as the game's own have.
            std::string written = text.Glyph ? " " + text.Label + " " : text.Label;
            std::ranges::copy(written, target.Get());
            target[static_cast<std::ptrdiff_t>(written.size())] = '\0';
            slots[index] = target;
        }
        const bool refresh = last.has_value();
        last = next;
        if (refresh && apt::AnimationPool::IsReady() && apt::AnimationPool::GetCurrent())
        {
            black::FrontEnd::RebuildText();
        }
    }
}
