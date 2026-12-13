#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/PackageImport.hpp>

#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

/// Host platform services available to runtime features.
namespace runner::platform
{
    class Window;
}

namespace foundry::mods
{
    class ModManager;

    /// Imports packages chosen in the system file dialog. A worker stages the files before the title installs
    /// them or asks for confirmation of replacements and packs.
    ///
    /// @note Use on the title thread. The dialog callback may run on any thread and outlive the importer.
    class FOUNDRY_API ModImports
    {
    public:
        /// Connects the package picker to the active catalog.
        ///
        /// @param modManager Mod manager that outlives the importer.
        /// @param dialogWindow Borrowed window, or null to disable the picker.
        ModImports(ModManager& modManager, runner::platform::Window* dialogWindow);
        /// Waits for active staging to finish and releases unaccepted packages.
        ~ModImports();
        /// Keeps one owner for pending dialogs and imports.
        ModImports(const ModImports&) = delete;
        /// Keeps one owner for pending dialogs and imports.
        ModImports& operator=(const ModImports&) = delete;

        /// Shows the file dialog, unless a package is being read or waits for the player.
        void Choose();

        /// Checks the worker without waiting and offers completed packages.
        ///
        /// @return A progress, success or failure message, an empty string to clear the status, or no value
        ///         without news.
        std::optional<std::string> Poll();

        /// Copies the changes awaiting a decision.
        ///
        /// @return Summary lines or an empty list if no package is pending.
        std::vector<std::string> GetPreview() const;

        /// Consumes the pending package, installing it only on acceptance.
        ///
        /// @param accept Whether to install the staged changes.
        /// @return Result or failure message, empty on rejection or without a pending package.
        std::string Finish(bool accept);

    private:
        /// What the dialog's callback, on any thread, shares with the imports, which may be gone by then.
        struct Shared
        {
            std::mutex Mutex;                                    ///< Guards dialog state and transfers between callback and title thread.
            std::future<std::unique_ptr<PackageImport>> Reading; ///< Background preparation result consumed by Poll.
            std::unique_ptr<PackageImport> Pending;              ///< Staged import retained for confirmation.
            std::string Message;                                 ///< One-shot progress message for Poll.
            bool Choosing = false;                               ///< Whether a file dialog is already open.
        };

        /// Installs a prepared package or retains it for review. Throws if another confirmation is pending.
        ///
        /// @param package Ownership of the completed staging session.
        /// @return Number installed or zero while awaiting confirmation.
        std::uint32_t Offer(std::unique_ptr<PackageImport> package);
        /// Installs against current preferences and refreshes discovery on change.
        ///
        /// @param package Prepared import being accepted.
        /// @return Number of packages selected or installed, propagating installation errors.
        std::uint32_t Commit(PackageImport& package);

        ModManager& manager;              ///< Provides the current package set and receives installation changes.
        runner::platform::Window* window; ///< Optional host for the system file dialog.
        /// State reached through a weak reference by late dialog callbacks.
        std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    };
}
