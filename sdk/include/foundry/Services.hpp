#pragma once

#include <foundry/Version.hpp>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace foundry
{
    /// Binary contract for a named service. Additions may extend a frozen prefix.
    struct ServiceID
    {
        const char* Name;         ///< Null-terminated namespace:name, valid for the module lifetime.
        foundry::Version Version; ///< Contract revision, independent of the loader ABI.
        std::uint32_t Size;       ///< Provided or required prefix in bytes.
    };

    /// @tparam T Service table with a constant Name and Version.
    /// @return Contract consumed by this SDK.
    template <class T>
    constexpr ServiceID ServiceOf() noexcept
    {
        static_assert(std::is_standard_layout_v<T> && std::is_trivially_copyable_v<T>);
        return { T::Name, T::Version, sizeof(T) };
    }

    /// Contracts the loader must resolve before constructing a module.
    /// @tparam Tables Required service types.
    template <class... Tables>
    inline constexpr std::array<ServiceID, sizeof...(Tables)> Require = { ServiceOf<Tables>()... };

    /// Per-instance service lookup. Resolve once at startup and retain tables through unload.
    struct ModServices
    {
        void* Owner;           ///< Opaque loader state.
        const char* ID;        ///< Installed ID or UUID.
        const char* Namespace; ///< Prefix for services published by this instance.
        /// Find an installed contract by name, revision and minimum size.
        const void* (*Lookup)(void*, const ServiceID*) noexcept;
        /// Lend a table to direct dependents during startup.
        std::uint32_t (*Register)(void*, const ServiceID*, const void*) noexcept;

        /// @tparam T Optional service type.
        /// @return Borrowed table or null when unavailable or incompatible.
        template <class T>
        const T* Find() const noexcept
        {
            constexpr auto Contract = ServiceOf<T>();
            return static_cast<const T*>(Lookup(Owner, &Contract));
        }

        /// @tparam T Required service type.
        /// @return Borrowed table. Throws in the caller if the contract is absent.
        template <class T>
        const T& Get() const
        {
            if (const auto* table = Find<T>())
                return *table;
            throw std::runtime_error(std::string("missing service ") + T::Name + " v" + T::Version.ToString());
        }

        /// @tparam T Contract implemented by the caller.
        /// @param table Table and callbacks valid until unload. Publish only during OnLoad.
        /// @return False for an invalid namespace, duplicate revision or closed registration.
        template <class T>
        bool Publish(T& table) const noexcept
        {
            constexpr auto Contract = ServiceOf<T>();
            return Register(Owner, &Contract, &table) != 0;
        }
    };

    /// UTF-8 logging scoped to the calling mod.
    struct Log
    {
        static constexpr const char* Name = "foundry:log";       ///< Qualified service name.
        static constexpr foundry::Version Version = { 1, 0, 0 }; ///< First logging contract.
        void* Owner;                                             ///< Opaque log destination.
        void (*Write)(void*, const char*) noexcept;              ///< Copies the null-terminated line before returning.

        /// @param message Null-terminated message without a source prefix.
        void Info(const char* message) const noexcept
        {
            Write(Owner, message);
        }
    };
}
