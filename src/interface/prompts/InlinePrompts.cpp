#include <blackout/interface/prompts/InlinePrompts.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/Address.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/i18n/Catalog.hpp>
#include <blackout/i18n/GameText.hpp>
#include <blackout/i18n/Message.hpp>
#include <blackout/input/Controls.hpp>
#include <blackout/interface/artwork/PromptAtlas.hpp>

#include <blackout/GAllocator.hpp>
#include <blackout/GFunction.hpp>

#include <algorithm>
#include <span>

namespace blackout::interface
{
    namespace
    {
        // The front end's hints, "PRESS ¹ :", one for each of the game's actions, by
        // GamepadLayout's order; the same IDs in each of the game's languages.
        constexpr std::array<std::uint32_t, input::GamepadLayout::Count> HintText = {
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
        // The longest a hint the game lays out may be.
        constexpr std::size_t HintCapacity = 32;

        // The pickups' prompts: the text the HUD shows for each of these actions' buttons.
        constexpr std::array<std::int32_t, 4> PickupActions = { 3, 0, 1, 2 };
        constexpr game::Address PickupTable = { 0x002AB72C };
        constexpr std::size_t SlotSize = 16;

        // Makes the front end's text again, for the prompts to show: void (), on the player
        // at Player, while Ready is 1.
        constexpr game::CodeSite RebuildText = { 0x000ECA90, "A1 ? ? ? ? 85 C0 74 1C 8B 40 18 8B 08 56 8B 71 50" };
        constexpr game::Address FrontEndReady = { 0x002ED408 };
        constexpr game::Address FrontEndPlayer = { 0x002EC988 };

        // The atlas's glyph for keys it has no keycap of.
        constexpr std::string_view AnyKey = "K:KEY";
    }

    bool InlinePrompts::Bindings::operator==(const Bindings& other) const noexcept
    {
        if (Keyboard != other.Keyboard)
        {
            return false;
        }
        return Keyboard ? KeyboardRevision == other.KeyboardRevision : Family == other.Family && Pad.Keys == other.Pad.Keys;
    }

    InlinePrompts::Bindings InlinePrompts::bindings(bool keyboard) const
    {
        Bindings result;
        result.Keyboard = keyboard;
        if (keyboard)
        {
            result.KeyboardRevision = m_Controls.mapping().revision();
        }
        else
        {
            result.Family = m_Controls.artwork().family();
            result.Pad = m_Controls.bindings().layout();
        }
        return result;
    }

    InlinePrompts::ButtonText InlinePrompts::button(std::int32_t action, const Bindings& bindings) const
    {
        if (bindings.Keyboard)
        {
            const std::string key = m_Controls.mapping().buttonKey(action);
            if (key.empty())
            {
                return {};
            }
            std::string_view glyph = m_Atlas.character("K:" + key);
            if (glyph.empty())
            {
                glyph = m_Atlas.character(AnyKey);
            }
            return glyph.empty() ? ButtonText{ key, false } : ButtonText{ std::string(glyph), true };
        }
        const ButtonPrompt prompt = ControllerArtwork::resolve(bindings.Family, bindings.Pad.physical(action));
        const std::string_view glyph = m_Atlas.character(prompt.Icon);
        return glyph.empty() ? ButtonText{ std::string(prompt.Label), false } : ButtonText{ std::string(glyph), true };
    }

    std::string_view InlinePrompts::hintButton(std::uint32_t id) const
    {
        const auto row = std::ranges::find(HintText, id);
        if (row == HintText.end())
        {
            return {};
        }
        const auto action = static_cast<std::size_t>(row - HintText.begin());
        // Each thread's, until it asks for the same hint again, once the game's text has
        // taken it.
        thread_local std::array<std::string, HintText.size()> s_Buttons;
        s_Buttons[action] = button(static_cast<std::int32_t>(action), bindings(m_Controls.device().keyboardActive())).Label;
        return s_Buttons[action];
    }

    std::string InlinePrompts::hintText(std::string_view original, std::string_view button) const
    {
        bool found = false;
        const std::string press = m_Catalog.text({}, "blackout-i18n/press", {}, found);
        std::string result = found ? i18n::Message::upper(press) : std::string("PRESS");
        result += ' ';
        result += button;
        result += " :";
        return result.size() < HintCapacity ? result : std::string(original);
    }

    bool InlinePrompts::bind(i18n::GameText& text)
    {
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the pickups' prompts", std::span(&RebuildText, 1)))
        {
            return false;
        }
        return text.bindSubstitution(HintText, i18n::GameText::Substitution{ .Argument = [this](std::uint32_t id)
        {
            return hintButton(id);
        },
                                                                             .Format = [this](std::string_view original, std::string_view button)
        {
            return hintText(original, button);
        } });
    }

    void InlinePrompts::update()
    {
        const Bindings next = bindings(m_Controls.device().keyboardActive());
        if (m_Last == next)
        {
            return;
        }
        auto& slots = *GPointer<std::array<GPointer<const char>, PickupActions.size()>>(PickupTable);
        if (!m_Storage)
        {
            m_Storage = GAllocator::allocate<char>(static_cast<std::uint32_t>(SlotSize * slots.size()));
            if (!m_Storage)
            {
                return;
            }
            m_Original = slots;
        }
        for (std::size_t index = 0; index < slots.size(); ++index)
        {
            const GPointer<char> target = m_Storage + static_cast<std::ptrdiff_t>(index * SlotSize);
            // A slot the game has changed since is its own.
            if (slots[index] != m_Original[index] && slots[index] != GPointer<const char>(target))
            {
                continue;
            }
            const ButtonText text = button(PickupActions[index], next);
            if (text.Label.empty() || text.Label.size() + (text.Glyph ? 2 : 0) >= SlotSize)
            {
                slots[index] = m_Original[index];
                continue;
            }
            // A glyph has a space either side, as the game's own have.
            std::string written = text.Glyph ? " " + text.Label + " " : text.Label;
            std::ranges::copy(written, target.get());
            target[static_cast<std::ptrdiff_t>(written.size())] = '\0';
            slots[index] = target;
        }
        const bool refresh = m_Last.has_value();
        m_Last = next;
        if (refresh && *GPointer<const std::uint32_t>(FrontEndReady) == 1 && *GPointer<const std::uint32_t>(FrontEndPlayer) != 0)
        {
            GFunction<void()>(RebuildText.Address)();
        }
    }
}
