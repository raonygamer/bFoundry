#pragma once

#include <foundry/events/Event.hpp>

#include <cstdint>
#include <string_view>

/// Lifecycle notifications for scenes loaded into BLACK's front end.
namespace foundry::ui
{
    class PageScene;

    /// Reports a scene ready for input or an overlay installed on its level.
    ///
    /// @note Delivered on the title thread after Prepare for pages. Overlays have no Prepare.
    ///       Borrow the scene only during dispatch. Use page navigation to request a transition.
    class PageSceneOpened final : public events::EventOf<PageSceneOpened>
    {
    public:
        static constexpr std::string_view Name = "foundry.page-scene.opened"; ///< Event bus key.

        /// Identifies a single visit, including a nested page in the same movie.
        ///
        /// @param movie Base movie name, case preserved.
        /// @param level Zero-based movie level.
        /// @param scene Live scene whose content is ready.
        PageSceneOpened(std::string_view movie, std::uint32_t level, PageScene& scene) noexcept :
            Movie(movie),
            Level(level),
            Scene(scene)
        {
        }

        const std::string_view Movie; ///< Name with the widescreen suffix removed.
        const std::uint32_t Level;    ///< Front end slot.
        PageScene& Scene;             ///< Scene to customize before the first input sample.
    };

    /// Reports a scene detached by the registry for navigation, replacement or teardown.
    ///
    /// @note The scene may still be animating out. Do not remove it or retain references after dispatch.
    class PageSceneLeaving final : public events::EventOf<PageSceneLeaving>
    {
    public:
        static constexpr std::string_view Name = "foundry.page-scene.leaving"; ///< Event bus key.

        /// Identifies the outgoing visit.
        ///
        /// @param movie Base name of the outgoing movie.
        /// @param level Zero-based movie level.
        /// @param scene Scene no longer accepting input.
        PageSceneLeaving(std::string_view movie, std::uint32_t level, const PageScene& scene) noexcept :
            Movie(movie),
            Level(level),
            Scene(scene)
        {
        }

        const std::string_view Movie; ///< Name in the front end's spelling.
        const std::uint32_t Level;    ///< Slot being vacated.
        const PageScene& Scene;       ///< Outgoing scene, borrowed for dispatch.
    };
}
