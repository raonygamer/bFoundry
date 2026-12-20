#pragma once

#include <foundry/HookGroup.hpp>
#include <foundry/black/Streaming.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

namespace foundry::debug
{
    /// Adds props to a running level's units, and moves and takes away the units' own.
    ///
    /// A prop is named by its instance key, which no two of the disc's share. An added one belongs to a unit, whose
    /// models it can have, and leaves the world with it; a change to a unit's own prop lasts as long. Whoever made
    /// them makes them again each time the unit starts, around black::UnitSlot::Activate: moves before the game's own
    /// work, so that the props start where they go, and the rest after it.
    ///
    /// @note Runs on the title's thread.
    class FOUNDRY_API PropDirector
    {
    public:
        using Matrix = decltype(black::PropPlacement::Matrix); ///< Axes, then position, each with a zero last.

        /// Starts without props.
        PropDirector();
        /// Releases the storage of the props added.
        ~PropDirector();
        /// Keeps the hooks on their original instance.
        PropDirector(const PropDirector&) = delete;
        /// Keeps the hooks on their original instance.
        PropDirector& operator=(const PropDirector&) = delete;

        /// Hooks what the props' making and the units' end need.
        ///
        /// @param hooks Registrations to remove before destroying this.
        void Install(HookGroup& hooks);

        /// Releases what the last level's props used, once the level is gone.
        void Frame();

        /// Lists the models a unit can have more props of, in the order of their keys.
        ///
        /// @param slot A unit's slot.
        /// @return The models' ResourceKeys, empty unless the unit is resident.
        static std::vector<std::uint64_t> GetModels(const black::UnitSlot& slot);

        /// Finds a prop in the resident units, added or their own.
        ///
        /// @param key The prop's instance key.
        /// @return The prop, until its unit leaves, or null.
        black::UnitProp* Find(std::uint64_t key) const;

        /// Finds a unit's slot.
        ///
        /// @param unit The unit's number, from one.
        /// @return Its slot, or null unless it is resident.
        static black::UnitSlot* FindSlot(int unit);

        /// Adds a prop to an active unit.
        ///
        /// @param slot The unit's slot.
        /// @param key An instance key no prop has.
        /// @param model The model's ResourceKey, one of GetModels.
        /// @param matrix Where it stands.
        /// @return Whether it was added.
        bool Add(black::UnitSlot& slot, std::uint64_t key, std::uint64_t model, const Matrix& matrix);

        /// Moves a prop and puts it back together.
        ///
        /// @param key The prop's instance key.
        /// @param matrix Where it stands from now on, until its unit leaves.
        /// @return False for a key no prop has, a matrix with an unusable number, or without the storage.
        bool Move(std::uint64_t key, const Matrix& matrix);

        /// Takes a prop out of the world.
        ///
        /// @param key The prop's instance key.
        /// @return Whether it was in it. One of the unit's own comes back with Restore or the unit's next start.
        bool Remove(std::uint64_t key);

        /// Puts a unit's own prop back as the unit's file places it.
        ///
        /// @param key The prop's instance key.
        /// @return False for an added prop and for a key no prop has.
        bool Restore(std::uint64_t key);

        /// Puts a prop into the world at its placement, as the game does as its unit starts.
        ///
        /// @param prop A prop out of the world.
        static void Show(black::UnitProp& prop);

        /// Takes a prop out of the world, its decals included.
        ///
        /// @param prop A prop, left alone unless it is in the world.
        static void Hide(black::UnitProp& prop);

    private:
        struct Construction;
        struct Object;
        struct Change;

        /// @param slot A unit's slot.
        /// @param model The model's ResourceKey.
        /// @return The unit's model, or null unless it can have more props of it.
        static GPointer<black::PropModel> FindModel(const black::UnitSlot& slot, std::uint64_t model);

        /// @param slot The unit's slot.
        /// @param model The model's ResourceKey.
        /// @param shape Its model.
        /// @return A prop out of the world, one no longer used or a new one, or null without the storage.
        Object* Take(const black::UnitSlot& slot, std::uint64_t model, GPointer<black::PropModel> shape);

        /// @param slot A unit about to leave: its added props leave the world, and its own lose their changes.
        void Leave(const black::UnitSlot& slot);

        std::vector<std::unique_ptr<Object>> objects; ///< Props added to this level, kept for the next use.
        std::map<std::uint64_t, Object*> added;       ///< Those in use, by instance key.
        std::map<std::uint64_t, Change> changes;      ///< The units' own props moved, by instance key.
        bool installed = false;                       ///< Whether props can be added.
    };
}
