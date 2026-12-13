#pragma once

#include <cstdint>
#include <string_view>

namespace foundry::ui::scene
{
    /// Selects prompt artwork for the current keyboard or controller.
    ///
    /// @note Called on the title's thread. The scene stack records prompts again when GetState changes.
    class ButtonGlyphs
    {
    public:
        /// Looks up a controller glyph or its keyboard equivalent.
        ///
        /// @param button Button in console controller order.
        /// @param key Keyboard glyph name such as K:ENTER.
        /// @return PromptAtlas image index plus one, zero if unavailable.
        virtual std::uint32_t Glyph(std::int32_t button, std::string_view key) const = 0;
        /// Identifies the current set of glyphs.
        ///
        /// @return A revision that changes whenever the returned artwork changes.
        virtual std::uint64_t GetState() const = 0;

    protected:
        /// Allows a concrete prompt provider to supply glyphs.
        ButtonGlyphs() = default;
        /// Allows derived providers to copy the stateless interface.
        ButtonGlyphs(const ButtonGlyphs&) = default;
        /// Preserves the destination provider during derived assignment.
        ///
        /// @return The destination provider.
        ButtonGlyphs& operator=(const ButtonGlyphs&) = default;
        /// Leaves lifetime management to the concrete provider.
        ~ButtonGlyphs() = default;
    };
}
