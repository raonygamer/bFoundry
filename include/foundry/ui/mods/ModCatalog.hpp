#pragma once

#include <foundry/Export.hpp>

#include <string>
#include <vector>

namespace foundry::mods
{
    class ModManager;
}

/// Installed mod listings and details for the MODS page.
namespace foundry::ui::mods
{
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

        /// Checks whether the player can change this entry.
        ///
        /// @return False for the runtime, an always-active mod or an entry blocked by a dependent.
        bool CanToggle() const noexcept
        {
            return !Runtime && !AlwaysActive && Blocker.empty();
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
        void Refresh(const foundry::mods::ModManager& manager);

        /// Shares the latest snapshot.
        ///
        /// @return Ordered entries owned by the catalog and replaced on Refresh.
        const std::vector<ModListing>& GetEntries() const noexcept
        {
            return entries;
        }

        /// Describes the selected mod independently of the display width.
        ///
        /// @param index Zero-based position in the snapshot.
        /// @return Paragraphs including restart or dependency notices, empty for an invalid index.
        std::vector<ModDetail> Details(std::size_t index) const;

    private:
        std::vector<ModListing> entries; ///< Owned snapshot in display order.
    };
}
