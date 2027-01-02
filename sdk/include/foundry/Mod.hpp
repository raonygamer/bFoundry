#pragma once

#include <foundry/Services.hpp>

#include <cstdint>
#include <exception>

/// Exports the module query function with C linkage for the platform loader.
#if defined(_WIN32)
#define FOUNDRY_EXPORT extern "C" __declspec(dllexport)
#else
#define FOUNDRY_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace foundry
{
    /// Loader contract in the manifest's api_version. Services have independent revisions.
    inline constexpr Version ModABIVersion = { 94, 0, 0 };

    /// Frozen entry points. All allocation, virtual dispatch and exception handling stay in the module.
    struct ModModule
    {
        foundry::Version Version;                                   ///< Loader ABI.
        std::uint32_t Size;                                         ///< Byte count including this prefix.
        const char* Namespace;                                      ///< Compiled namespace checked against the installed manifest.
        const ServiceID* Required;                                  ///< Required contracts, borrowed through module unload.
        std::uint32_t Count;                                        ///< Number of required contracts.
        void* (*Create)() noexcept;                                 ///< Construct a fresh instance after dependency checks.
        std::uint32_t (*Start)(void*, const ModServices*) noexcept; ///< Nonzero on success.
        void (*Stop)(void*) noexcept;                               ///< Release a created instance, including a failed start.

        /// @return True for a complete supported entry table.
        bool IsCompatible() const noexcept
        {
            return ModABIVersion.Supports(Version) && Size >= sizeof(ModModule) && Namespace && (!Count || Required) && Create && Start && Stop;
        }
    };

    /// Signature exported by each package library.
    using QueryMod = const ModModule* (*)(std::uint32_t) noexcept;

    inline constexpr const char* QueryModSymbol = "FoundryQueryMod"; ///< Platform export name.

    /// One instance per activation. Keep callback state and registrations on this object.
    class Mod
    {
    public:
        static constexpr auto Required = Require<>; ///< Override with the contracts needed before construction.

        /// @tparam T Concrete mod owned by this library.
        /// @param version Loader contract requested by the host.
        /// @param space Compiled package namespace.
        /// @return Library-local entry points or null for a different loader ABI.
        template <class T>
        static const ModModule* Query(Version version, const char* space) noexcept
        {
            static const ModModule Module = {
                ModABIVersion, sizeof(ModModule), space, T::Required.data(), T::Required.size(), Create<T>, Start, Stop
            };
            return version.Supports(ModABIVersion) ? &Module : nullptr;
        }

    protected:
        virtual ~Mod() = default;
        /// Resolve services and register callbacks. Throw to cancel activation.
        virtual void OnLoad() = 0;

        /// Flush persistent state after a successful activation. Members are destroyed even on failure.
        virtual void OnUnload() noexcept
        {
        }

        ModServices services = {}; ///< Valid from OnLoad through destruction.

    private:
        /// @tparam T Concrete module type.
        /// @return A library-owned instance, or null if construction failed.
        template <class T>
        static void* Create() noexcept
        {
            try
            {
                return static_cast<Mod*>(new T);
            }
            catch (...)
            {
                return nullptr;
            }
        }

        /// @param instance Opaque pointer returned by Create.
        /// @param bindings Host services for this activation.
        /// @return One on success. Keep the instance alive on failure for ordered teardown.
        static std::uint32_t Start(void* instance, const ModServices* bindings) noexcept
        {
            auto& mod = *static_cast<Mod*>(instance);
            mod.services = *bindings;
            try
            {
                mod.OnLoad();
                mod.active = true;
                return 1;
            }
            catch (const std::exception& error)
            {
                if (const auto* log = bindings->Find<Log>())
                    log->Info(error.what());
            }
            catch (...)
            {
            }
            return 0;
        }

        /// @param instance Library-owned object, after withdrawal of its callbacks.
        static void Stop(void* instance) noexcept
        {
            auto* mod = static_cast<Mod*>(instance);
            if (mod->active)
                mod->OnUnload();
            delete mod;
        }

        bool active = false; ///< Only successfully started instances receive OnUnload.
    };
}

/// Export one concrete mod per shared library. The package build supplies the namespace.
#define FOUNDRY_MOD(Type)                                                                               \
    FOUNDRY_EXPORT const ::foundry::ModModule* FoundryQueryMod(std::uint32_t version) noexcept          \
    {                                                                                                   \
        return ::foundry::Mod::Query<Type>(::foundry::Version::Unpack(version), FOUNDRY_MOD_NAMESPACE); \
    }
