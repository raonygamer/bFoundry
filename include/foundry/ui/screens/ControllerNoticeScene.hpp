#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/PageScene.hpp>

namespace foundry::ui::screens
{
    /// Published after BLACK inserts the controller number in its translated prompt.
    struct ControllerNoticeBuilding final : events::EventOf<ControllerNoticeBuilding>
    {
        static constexpr std::string_view Name = "foundry.controller-notice.building"; ///< Event bus key.

        std::string Message; ///< Editable message for this interruption.
    };

    /// Noninteractive reconnection prompt. BLACK retains control of the paused state.
    class FOUNDRY_API ControllerNoticeScene final : public PageScene
    {
    public:
        static constexpr std::string_view Movie = "ControllerDisconnected"; ///< Controller notice movie.

        /// Copies the message when BLACK makes the level visible.
        /// @return Overlay for this disconnect.
        static std::unique_ptr<PageScene> Make();

    private:
        /// Builds the outlined notice above the current game screen.
        /// @param message Formatted notice for this device.
        explicit ControllerNoticeScene(std::string message);
    };
}
