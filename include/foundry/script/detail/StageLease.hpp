#pragma once

#include <foundry/Export.hpp>

#include <memory>

namespace black
{
    struct UnitSlot;
}

namespace foundry::script::detail
{
    struct Resident;

    /// Owns a live script after its arena number has returned to the disc loader.
    /// Destruction at runtime shutdown frees the storage without calling the title or mods.
    class FOUNDRY_API StageLease
    {
    public:
        /// Starts without a script.
        StageLease() = default;
        /// A script can only be retired once.
        StageLease(const StageLease&) = delete;
        /// The lease stays with its original unit.
        StageLease& operator=(const StageLease&) = delete;

        /// @param slot Active unit about to release its streaming bank.
        /// @return Whether the loader transferred this exact stage, including all edits.
        ///         Only the title thread can take or release a stage.
        bool Take(const black::UnitSlot& slot);

        /// Reports final deactivation and retirement after the last use of the script.
        void Release();

    private:
        std::shared_ptr<Resident> owner; ///< Detached from the arena's cache lifetime.
    };
}
