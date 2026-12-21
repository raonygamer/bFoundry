#pragma once

#include <foundry/Export.hpp>

#include <foundry/mods/ModDirectory.hpp>

#include <span>
#include <string>
#include <vector>

namespace foundry::mods
{
    class ModManager;
}

/// Installed mod listings and details for the MODS page.
namespace foundry::ui::mods
{
    /// Pages sharing the native card grid and detail view.
    enum class ModTab : std::uint8_t
    {
        Installed, ///< Available offline, including the bundled runtime.
        Browse,    ///< Public mod.io catalogue.
        Updates    ///< Newer versions from known profiles.
    };

    /// A mod as the MODS page lists it.
    struct ModListing
    {
        std::string UUID,                      ///< Unique manifest UUID.
            Name,                              ///< Display name.
            Status,                            ///< Current activation or loading state.
            Source,                            ///< Bundled or installed in the mod folder.
            Version,                           ///< Published version text.
            Author,                            ///< Creator credited by the manifest.
            ID,                                ///< Mod identifier used by the runtime.
            Description,                       ///< Manifest text for the details pane.
            Blocker;                           ///< Dependent preventing deactivation, empty if none.
        std::vector<std::string> Dependencies; ///< Dependency information shown below the description.
        bool Enabled = false;                  ///< Whether the manager has this entry enabled.
        bool AlwaysActive = false;             ///< Whether the manifest disallows disabling this mod.
        /// Whether turning it on or off waits for the next run.
        bool RequiresRestart = false;
        /// Whether it is the runtime, which loads the others.
        bool Runtime = false;

        std::uint64_t Profile = 0; ///< Service ID, zero on the installed page.
        bool Available = false;    ///< Online file is a new installation or upgrade.
        std::uint64_t Bytes = 0;   ///< Compressed network transfer size.

        std::shared_ptr<const foundry::mods::ModProfile> Details = {}; ///< Remote profile and active file, absent for local mods.

        /// Checks whether the player can change this entry.
        ///
        /// @return False for the runtime, an always-active mod or an entry blocked by a dependent.
        bool CanToggle() const noexcept
        {
            return !Profile && !Runtime && !AlwaysActive && Blocker.empty();
        }
    };

    /// One unwrapped paragraph of a listing, styled by its meaning even after line breaks.
    struct ModDetail
    {
        /// Distinguishes the heading, origin and warnings from ordinary information.
        enum class Kind
        {
            Body,    ///< Ordinary text or a blank line.
            Heading, ///< Display name.
            Source,  ///< Origin of the loaded package.
            Notice   ///< Restart or dependency restriction.
        };

        std::string Text;       ///< Paragraph in display order.
        Kind Role = Kind::Body; ///< Presentation role.
    };

    /// The runtime, first, then the installed mods, as the MODS page lists them and details the one focused.
    class FOUNDRY_API ModCatalog
    {
    public:
        /// Rebuilds the listing, placing the runtime before the installed mods.
        ///
        /// @param manager Source of manifests, activation state and dependencies.
        /// @param runtimeUpdate Installed version that takes effect on restart, if any.
        void Refresh(const foundry::mods::ModManager& manager, std::string_view runtimeUpdate = {});

        /// Joins a newly refreshed installed list to public files by trusted UUID.
        ///
        /// @param page Requested list.
        /// @param releases Published releases from the selected game.
        /// @param status Current connection or configuration message.
        void Select(ModTab page, std::span<const foundry::mods::ModRelease> releases, std::string status);

        /// @return Current browser page.
        ModTab GetTab() const noexcept
        {
            return tab;
        }

        /// @return Friendly explanation when the current page has no results.
        const std::string& GetMessage() const noexcept
        {
            return message;
        }

        /// Shares the latest snapshot.
        ///
        /// @return Ordered entries owned by the catalog and replaced on Refresh.
        const std::vector<ModListing>& GetEntries() const noexcept
        {
            return entries;
        }

        /// Formats revision history for the open profile.
        ///
        /// @param history Metadata retrieved on the worker.
        /// @param active File corresponding to the card.
        /// @return Paragraphs for the scrollable Files page.
        static std::vector<ModDetail> Files(const foundry::mods::ModHistory& history, std::uint64_t active);

        /// Describes the selected mod independently of the display width.
        ///
        /// @param index Zero-based position in the snapshot.
        /// @return Paragraphs including restart or dependency notices, empty for an invalid index.
        std::vector<ModDetail> Details(std::size_t index) const;

    private:
        ModTab tab = ModTab::Installed;  ///< Selected filter.
        std::string message;             ///< Error or empty state.
        std::vector<ModListing> entries; ///< Owned snapshot in display order.
    };
}
