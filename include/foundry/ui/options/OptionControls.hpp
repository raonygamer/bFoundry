#pragma once

#include <foundry/ui/options/OptionCatalog.hpp>

#include <cstdint>
#include <string_view>

namespace foundry::ui::options
{
    /// Maps option commands and full-screen pages such as MODS to input and artwork.
    ///
    /// @note Sample on the title's thread. Glyph IDs are PromptAtlas image indices plus one.
    class OptionControls
    {
    public:
        /// Checks the current command binding.
        ///
        /// @param command Footer command whose binding to inspect.
        /// @return True while its key or button is down.
        virtual bool Held(OptionCommand command) const = 0;
        /// Chooses artwork for the command's active device.
        ///
        /// @param command Footer command whose binding to inspect.
        /// @return One-based image ID, or zero when unavailable.
        virtual std::uint32_t Glyph(OptionCommand command) const = 0;

        /// Samples a specific key or controller button.
        ///
        /// @param key Physical key name from input::DesktopKeys.
        /// @param button Button in console controller order.
        /// @return True while either input is down.
        virtual bool Held(std::string_view key, std::int32_t button) const = 0;
        /// Chooses keyboard artwork while using the keyboard, otherwise controller artwork.
        ///
        /// @param button Button in console controller order.
        /// @param key Keyboard glyph name such as K:T.
        /// @return One-based image ID, or zero when unavailable.
        virtual std::uint32_t Glyph(std::int32_t button, std::string_view key) const = 0;

    protected:
        /// Leaves destruction to the concrete input provider.
        ~OptionControls() = default;
    };
}
