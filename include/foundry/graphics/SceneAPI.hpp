#pragma once

#include <foundry/Export.hpp>
#include <foundry/Identifier.hpp>
#include <foundry/Version.hpp>

#include <cstdint>
#include <span>

namespace foundry::mods
{
    class ModSession;
}

namespace foundry::graphics
{
    class Composition;
    class FilterProvider;
    class Producer;

    /// Native C++ producer and filter contract, including the layouts used by their callbacks.
    /// @note Register during OnLoad. Keep the objects alive until OnUnload or destruction.
    struct FOUNDRY_API SceneAPI
    {
        static constexpr const char* Name = "foundry:scene";                                                     ///< Scene registration service.
        static constexpr foundry::Version Version = { 1, 0, 0 };                                                 ///< Native callback revision.
        void* Owner;                                                                                             ///< Per-activation registration state.
        std::uint32_t (*AddProducer)(void*, Producer*, std::int32_t, const Identifier*, std::uint32_t) noexcept; ///< Register a view producer.
        std::uint32_t (*AddFilters)(void*, FilterProvider*, std::int32_t) noexcept;                              ///< Register a colour graph.

        /// @param producer Owner of the drawing callbacks.
        /// @param order Relative to BLACK at zero.
        /// @param views Empty selects the viewmodel.
        /// @return Whether the scene accepted the producer.
        bool Attach(Producer& producer, std::int32_t order = 0, std::span<const Identifier> views = {}) const noexcept
        {
            return views.size() <= UINT32_MAX && AddProducer(Owner, &producer, order, views.data(), static_cast<std::uint32_t>(views.size())) != 0;
        }

        /// @param filters Provider of the filter declarations and constants.
        /// @param order Tie breaker for sibling layers.
        /// @return Whether the scene accepted the filters.
        bool Attach(FilterProvider& filters, std::int32_t order = 0) const noexcept
        {
            return AddFilters(Owner, &filters, order) != 0;
        }

        /// @param session Activation to own the registrations.
        /// @param scene Composition shared with BLACK through shutdown.
        static void Install(mods::ModSession& session, Composition& scene);
    };
}
