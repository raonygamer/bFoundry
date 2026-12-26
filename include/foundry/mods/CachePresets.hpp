#pragma once

#include <foundry/Export.hpp>

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace foundry::host::platform
{
    class Window;
}

namespace foundry::ui::options
{
    struct OptionPage;
    class OptionRow;
}

/// Shared services for generated mod data.
namespace foundry::mods
{
    /// Rules supplied by the owner of a flat, hash-addressed cache.
    struct CacheFormat
    {
        std::filesystem::path Root;                                                   ///< Contains one directory per recipe.
        std::filesystem::path Exports;                                                ///< Separate from the cache deletion scope.
        std::string Extension;                                                        ///< Lowercase suffix including its dot.
        std::uint64_t MaxBytes;                                                       ///< Extraction limit per file.
        std::function<bool(std::string_view)> Accepts;                                ///< Pure recipe name validator, callable from the worker.
        std::function<bool(const std::filesystem::path&, std::string_view)> Validate; ///< Checks staged files on the worker.
        std::function<bool()> Busy;                                                   ///< Whether generation or deletion owns the cache.
        std::function<std::string()> Current;                                         ///< Selected local recipe name.
        std::function<void(std::string_view)> Apply;                                  ///< Applies a selected preset and refreshes resident data on the title thread.
    };

    /// Transfers one generated cache recipe as a ZIP, preserving existing local files.
    /// @note Call from the title thread. Keep the referenced cache alive through destruction.
    class FOUNDRY_API CachePresets
    {
    public:
        /// @param rules Mod storage and settings callbacks.
        /// @param dialogWindow Borrowed window for file selection, null for a headless host.
        explicit CachePresets(CacheFormat rules, foundry::host::platform::Window* dialogWindow = nullptr);
        /// Cancels and joins any worker before returning.
        ~CachePresets();
        CachePresets(const CachePresets&) = delete;
        CachePresets& operator=(const CachePresets&) = delete;

        /// @param page Parent upscaler page, owned by the mod.
        /// @param order First of three consecutive priorities.
        void Attach(ui::options::OptionPage& page, int order);
        /// Keeps import and preset selection on the main page, with export under Advanced.
        /// @param page Parent upscaler page.
        /// @param order Priority of import, followed by the preset list and Advanced.
        /// @param advanced Link to the generator, disabled outside desktop Windows and Linux.
        void Attach(ui::options::OptionPage& page, int order, ui::options::OptionRow advanced);
        /// @param archive Source ZIP. Empty opens the system file picker.
        void Import(std::filesystem::path archive = {});
        /// Starts an export of the current recipe.
        void Export();
        /// Stops at a file boundary and removes incomplete staging data.
        void Stop();
        /// @return Whether the picker or worker owns the cache.
        bool IsBusy() const;
        /// @return Latest transfer result for the corresponding menu button.
        std::string GetStatus() const;

    private:
        /// @param page Destination for import and selection.
        /// @param order First transfer priority.
        /// @param output Destination for export, possibly the same page.
        void AddControls(ui::options::OptionPage& page, int order, ui::options::OptionPage& output);
        /// Private transfer state and callbacks.
        struct State;
        std::unique_ptr<State> state; ///< Owned backing store for the menu.
    };
}
