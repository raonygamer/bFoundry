#include "InlinePrompts.hpp"
#include "ControllerArtwork.hpp"
#include "i18n/catalog/Catalog.hpp"
#include "i18n/catalog/Message.hpp"
#include "i18n/game/RetailText.hpp"
#include "input/controls/Bindings.hpp"
#include "input/keyboard/KeyboardMapping.hpp"
#include <algorithm>
#include <array>
#include <blackout/GAllocator.hpp>
#include <blackout/GamepadPrompts.hpp>
#include <blackout/MovieSprites.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstring>
#include <optional>

namespace presentation
{
    namespace
    {
        // Retail frontend text expansion and pickup formatter in the normalized US image.
        struct HintText
        {
            static constexpr std::uint32_t IDs[]{ 0x53773143, 0xCA7E60F9, 0x371C9983, 0x401BA915, 0x1C8B6988, 0xD7C11E04, 0xDDC13733, 0xBCBBFDF2, 0xBB8906E1, 0xCA47AFA2, 0x53DFD8F1, 0xD4A32971, 0x0A88862F, 0xDC57E320, 0x8D194B52, 0xB900C989 };
            static constexpr std::size_t Capacity = 32;
        };

        using Slot = blackout::GPointer<const char>;

        struct PickupText
        {
            static constexpr int Buttons[]{ 3, 0, 1, 2 };
            using Slots = std::array<Slot, std::size(Buttons)>;
            static constexpr blackout::GPointer<Slots> Table{ 0x2AB72C };
        };

        struct FrontendText
        {
            static constexpr blackout::GPointer<const std::uint32_t> Ready{ 0x2ED408 };
            static constexpr blackout::GPointer<const std::uint32_t> Player{ 0x2EC988 };
            static constexpr std::uint32_t Rebuild = 0xECA90;
        };

        struct Bindings
        {
            bool Keyboard{};
            blackout::GamepadFamily Family{};
            std::uint64_t KeyboardRevision{};
            blackout::GamepadLayout Pad;

            bool operator==(const Bindings& other) const
            {
                return Keyboard == other.Keyboard && (Keyboard ? KeyboardRevision == other.KeyboardRevision : Family == other.Family && std::ranges::equal(Pad.Keys, other.Pad.Keys));
            }
        };

        struct ButtonText
        {
            std::string_view Label;
            bool IsGlyph{};
        };

        class PromptBindings
        {
        public:
            const blackout::ModAPI* API{};
            std::optional<blackout::ServiceRef<blackout::SpriteFont>> Font;
            std::optional<blackout::ServiceRef<blackout::PointerInput>> Pointer;
            std::optional<blackout::ServiceRef<blackout::ActiveGamepad>> Gamepad;

            Bindings bindings(bool keyboard) const
            {
                Bindings result{};
                result.Keyboard = keyboard;
                if (keyboard)
                    result.KeyboardRevision = input::KeyboardMapping::revision();
                else
                {
                    result.Family = (*Gamepad)->read().Family;
                    result.Pad = input::Bindings::layout();
                }
                return result;
            }

            ButtonText button(int action, const Bindings& bindings) const
            {
                if (bindings.Keyboard)
                {
                    const std::string_view key = input::KeyboardMapping::operations().buttonKey(action);
                    if (key.empty())
                        return {};
                    const auto* glyph = (*Font)->find(("K:" + std::string(key)).c_str());
                    if (!glyph)
                        glyph = (*Font)->find("K:KEY");
                    return glyph ? ButtonText{ glyph, true } : ButtonText{ key };
                }
                const auto prompt = ControllerArtwork::resolve(bindings.Family, bindings.Pad.physical(action));
                const auto* glyph = (*Font)->find(prompt.Icon);
                return glyph ? ButtonText{ glyph, true } : ButtonText{ prompt.Label };
            }

            void update(bool keyboard)
            {
                if (!Font || !*Font)
                    return;
                const auto next = bindings(keyboard);
                if (m_Last == next)
                    return;
                if (!m_Storage)
                {
                    m_Storage = blackout::GAllocator::allocate<char>(s_SlotSize * m_Original.size());
                    if (!m_Storage)
                        return;
                    m_Original = *PickupText::Table;
                }
                auto& slots = *PickupText::Table;
                for (std::size_t i = 0; i < slots.size(); ++i)
                {
                    const auto target = m_Storage + i * s_SlotSize;
                    if (slots[i] != m_Original[i] && slots[i] != Slot(target))
                        continue;
                    const auto text = button(PickupText::Buttons[i], next);
                    if (text.Label.empty() || text.Label.size() + (text.IsGlyph ? 2 : 0) >= s_SlotSize)
                    {
                        slots[i] = m_Original[i];
                        continue;
                    }
                    auto out = target.resolve();
                    if (text.IsGlyph)
                        *out++ = ' ';
                    out = std::copy(text.Label.begin(), text.Label.end(), out);
                    if (text.IsGlyph)
                        *out++ = ' ';
                    *out = '\0';
                    slots[i] = target;
                }
                const bool refresh = m_Last.has_value();
                m_Last = next;
                if (refresh && *FrontendText::Ready == 1 && *FrontendText::Player)
                {
                    blackout::GuestCallResult result{};
                    API->invokeGuest(FrontendText::Rebuild, nullptr, 0, &result);
                }
            }

            void stop()
            {
                if (m_Storage)
                {
                    auto& slots = *PickupText::Table;
                    for (std::size_t i = 0; i < slots.size(); ++i)
                        if (slots[i] == Slot(m_Storage + i * s_SlotSize))
                            slots[i] = m_Original[i];
                    blackout::GAllocator::free(m_Storage);
                    m_Storage = {};
                }
                m_Last.reset();
                Pointer.reset();
                Gamepad.reset();
                Font.reset();
                API = nullptr;
            }

        private:
            static constexpr std::size_t s_SlotSize = 16;
            std::optional<Bindings> m_Last;
            blackout::GPointer<char> m_Storage;
            PickupText::Slots m_Original{};
        };

        PromptBindings s_Prompts;

        std::string_view hintButton(std::uint32_t id)
        {
            const auto row = std::ranges::find(HintText::IDs, id);
            if (row == std::end(HintText::IDs))
                return {};
            return s_Prompts.button(static_cast<int>(row - HintText::IDs), s_Prompts.bindings((*s_Prompts.Pointer)->keyboardActive())).Label;
        }

        std::string hintText(std::string_view original, std::string_view button)
        {
            auto& catalog = localization::Catalog::instance();
            bool found{};
            const auto press = catalog.text(nullptr, "blackout-i18n/press", {}, found);
            std::string result = found ? localization::Message::upper(press, catalog.active()) : "PRESS";
            result += ' ';
            result += button;
            result += " :";
            return result.size() < HintText::Capacity ? result : std::string(original);
        }
    }

    bool InlinePrompts::start(const blackout::ModAPI& api)
    {
        s_Prompts.Font.emplace(api, blackout::SpriteFontService);
        if (!*s_Prompts.Font)
            return true;
        s_Prompts.API = &api;
        return s_Prompts.Pointer.emplace(api, blackout::PointerInputService) &&
               s_Prompts.Gamepad.emplace(api, blackout::ActiveGamepadService) &&
               localization::RetailText::instance().bindSubstitution(HintText::IDs, { hintButton, hintText });
    }

    void InlinePrompts::update(bool keyboard)
    {
        s_Prompts.update(keyboard);
    }

    void InlinePrompts::stop()
    {
        s_Prompts.stop();
    }
}
