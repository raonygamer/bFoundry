#pragma once

#include <foundry/Export.hpp>
#include <foundry/Mod.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace foundry::mods
{
    /// Service bindings for one activation. Only published tables reach direct dependents.
    class FOUNDRY_API ModSession
    {
    public:
        /// @param packageID Package ID or UUID.
        /// @param packageNamespace Namespace reserved by the loader.
        ModSession(std::string packageID, std::string packageNamespace);
        /// Release any remaining instance while its module is still resident.
        ~ModSession();
        ModSession(const ModSession&) = delete;
        ModSession& operator=(const ModSession&) = delete;

        /// Install a host service before startup. Its storage survives all module callbacks.
        /// @tparam T Service table.
        /// @param table Self-contained table or alias to state held by its owner.
        /// @param withdraw Optional callback to stop dispatch before instance destruction.
        template <class T>
        void Provide(std::shared_ptr<T> table, std::function<void()> withdraw = {})
        {
            if (withdrawn || callbacks || !table || !Add(available, ServiceOf<T>(), table.get()))
                throw std::logic_error("invalid or duplicate host service");
            owners.push_back({ std::move(table), std::move(withdraw) });
        }

        /// @param provider Started direct dependency that outlives this activation.
        void Import(const ModSession& provider);
        /// @param entry Library-local callbacks borrowed until Stop.
        /// @return True if every required contract resolved and activation succeeded.
        /// @note Call Stop even on failure, after withdrawing title hooks.
        bool Start(const ModModule& entry);
        /// @return True only on the thread inside this activation's synchronous startup callback.
        bool IsStarting() const noexcept;
        /// Stop subsystem dispatch while retaining callback storage for outstanding title hooks.
        void Withdraw() noexcept;
        /// Withdraw callbacks in reverse order, then destroy the library-local instance.
        void Stop() noexcept;

    private:
        /// Copy metadata, borrow the table until its owner stops.
        struct Binding
        {
            std::string Name;         ///< Qualified service name.
            foundry::Version Version; ///< Contract revision.
            std::uint32_t Size;       ///< Bytes available.
            const void* Table;        ///< Provider-owned storage.
        };

        /// One runtime-owned service with an optional teardown action.
        struct Owner
        {
            std::shared_ptr<void> State;    ///< Valid through OnUnload.
            std::function<void()> Withdraw; ///< Stops dispatch before OnUnload.
        };

        /// @param list Destination scope.
        /// @param contract Name, version and byte count.
        /// @param table Stable provider storage.
        /// @return False for a duplicate revision or malformed offer.
        static bool Add(std::vector<Binding>& list, const ServiceID& contract, const void* table);
        /// @param owner Activation performing the lookup.
        /// @param request Required name, version and prefix.
        /// @return Compatible table or null.
        static const void* Lookup(void* owner, const ServiceID* request) noexcept;
        /// @param owner Activation publishing a table.
        /// @param contract Description of the offered table.
        /// @param table Storage borrowed from the publishing instance.
        /// @return One if this activation accepted the offer.
        static std::uint32_t Publish(void* owner, const ServiceID* contract, const void* table) noexcept;

        std::string id;                       ///< Installed name.
        std::string space;                    ///< Manifest namespace.
        ModServices services;                 ///< Loader entry points with stable storage.
        std::vector<Binding> available;       ///< Host tables and direct dependency exports.
        std::vector<Binding> published;       ///< This activation's own exports.
        std::vector<Owner> owners;            ///< Runtime services owned through destruction.
        const ModModule* callbacks = nullptr; ///< Borrowed callback table.
        void* instance = nullptr;             ///< Opaque instance destroyed by its own library.
        bool withdrawn = false;               ///< Subsystem callbacks have already been detached.
        bool running = false;                 ///< Failed starts never expose tables.
    };
}
