#pragma once

#include <foundry/events/Event.hpp>

#include <cstdint>
#include <string_view>

/// Lifecycle notifications for scenes loaded into BLACK's front end.
namespace foundry::ui
{
    class PageScene;

    /// Notification from the game to a scene without any arguments.
    struct PageSignal final : events::EventOf<PageSignal>
    {
        static constexpr std::string_view Name = "foundry.page-scene.signal"; ///< Event bus key.

        PageScene* Scene = nullptr; ///< Recipient, borrowed during dispatch.
        std::string_view Method;    ///< Method name, borrowed during dispatch.
    };

    /// A pair of integer arguments sent by BLACK to a native page, before the original call.
    ///
    /// @note Observers borrow the scene and method only during dispatch. The game retains its arguments.
    struct PageIntegerCall final : events::EventOf<PageIntegerCall>
    {
        static constexpr std::string_view Name = "foundry.page-scene.integer-call"; ///< Event bus key.

        PageScene* Scene = nullptr; ///< Intended recipient.
        std::string_view Method;    ///< Game method name.
        std::int32_t First = 0;     ///< First integer in call order.
        std::int32_t Second = 0;    ///< Second integer in call order.
    };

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
