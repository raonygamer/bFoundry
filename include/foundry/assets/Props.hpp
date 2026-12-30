#pragma once

#include <foundry/assets/Source.hpp>
#include <foundry/black/Streaming.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <vector>

namespace foundry
{
    class HookGroup;
}

namespace foundry::assets
{
    /// Places standalone props from another unit or a resident model dictionary.
    ///
    /// @note Prepare on the title thread at a loading boundary. All other calls
    ///       involving the world also belong on the title thread. Placement keeps
    ///       live models, materials, collision and damage state until their owning
    ///       unit leaves the world. A streaming handover can retain that unit.
    class FOUNDRY_API Props
    {
    public:
        using Matrix = decltype(black::PropPlacement::Matrix); ///< Local axes and origin in world space.

        /// Pins a selection of models for placement in the current mission.
        /// Dropping a ticket never calls into the title or removes a live object.
        class FOUNDRY_API Ticket
        {
        public:
            /// Starts without a selection.
            Ticket() noexcept;
            /// Releases the selection.
            ~Ticket();
            /// @param other Selection to take, left empty.
            Ticket(Ticket&& other) noexcept;
            /// @param other Selection to take, left empty unless assigning to itself.
            /// @return This owner.
            Ticket& operator=(Ticket&& other) noexcept;
            /// Each acquisition has a single owner.
            Ticket(const Ticket&) = delete;
            /// Each acquisition has a single owner.
            Ticket& operator=(const Ticket&) = delete;

            /// @return Whether the selection still belongs to an open mission.
            explicit operator bool() const noexcept;

            /// Gives up the selection, even off the title thread. The title thread
            /// reclaims unused storage once queued draws have finished reading it.
            void Release() noexcept;

        private:
            friend class Props;
            struct Pin;
            std::vector<std::shared_ptr<Pin>> pins; ///< Shared with overlapping requests for each model.
        };

        /// Starts without imported models or live placements.
        Props();
        /// Releases owned pages after the title stops.
        ~Props();
        /// Keeps the hooks on their original instance.
        Props(const Props&) = delete;
        /// Keeps the hooks on their original instance.
        Props& operator=(const Props&) = delete;

        /// Installs the construction and lifetime hooks.
        ///
        /// @param hooks Registrations to remove before this object is destroyed.
        void Install(HookGroup& hooks);

        /// Reclaims unused storage on the title thread without waiting for draws.
        void Frame();

        /// Keeps the models used by the given placement indices and their textures
        /// prepared until mission exit.
        /// Repeating a prepared selection does no file I/O or relocation.
        ///
        /// @param source One spatial unit on the disc. Its stage number is ignored.
        /// @param placements Zero-based indices in the unit file's placement array.
        /// @return False for an empty request, missing data, a model that depends
        ///         on its native unit's tables, or unavailable resources. Earlier
        ///         prepared models and live instances remain valid on failure.
        bool Prepare(Source source, std::span<const std::uint32_t> placements);

        /// Prepares models for the lifetime of a ticket. Overlapping selections
        /// share models. Each live object independently keeps its archive alive.
        ///
        /// @param source One spatial unit on the disc. Its stage number is ignored.
        /// @param placements Zero-based indices in the unit file's placement array.
        /// @return A ticket expiring at mission exit, or empty on failure as for Prepare.
        [[nodiscard]] Ticket Acquire(Source source, std::span<const std::uint32_t> placements);

        /// Instantiates a prepared model. No disc access occurs in this call.
        ///
        /// @param world Currently running world.
        /// @param unit One-based active or retained unit that owns the new object.
        /// @param source Spatial unit supplied to Prepare or Acquire.
        /// @param placement Zero-based source placement identifying the model.
        /// @param key Unique, nonzero instance key in the destination mission.
        /// @param matrix Destination orientation and translation.
        /// @return Borrowed live prop or null if the target, key, transform, resources
        ///         or physics admission are invalid. The pointer expires on removal,
        ///         unit release or mission exit.
        GPointer<black::UnitProp> Place(black::World& world, int unit, Source source, std::uint32_t placement, std::uint64_t key, const Matrix& matrix);

        /// @param slot Resident unit supplying its own model dictionary.
        /// @return Sorted keys of standalone models, empty when unavailable.
        static std::vector<std::uint64_t> GetModels(const black::UnitSlot& slot);

        /// @param key Instance key in the running mission.
        /// @return Added or original prop until its owner leaves, or null.
        black::UnitProp* Find(std::uint64_t key) const;

        /// @param unit One-based unit number.
        /// @return A regular streaming slot if resident, otherwise null.
        static black::UnitSlot* FindSlot(int unit);

        /// Adds another instance of an active slot's own model.
        ///
        /// @param slot Resident slot that owns the placement.
        /// @param key Unique, nonzero instance key.
        /// @param model Key returned by GetModels.
        /// @param matrix Destination orientation and translation.
        /// @return False for invalid input, a missing model or insufficient storage.
        bool Add(black::UnitSlot& slot, std::uint64_t key, std::uint64_t model, const Matrix& matrix);

        /// @param key Instance key of a live prop.
        /// @param matrix New placement, applied by the title's reset routine.
        /// @return Whether the prop was found and moved successfully.
        bool Move(std::uint64_t key, const Matrix& matrix);

        /// @param key Instance key of a live prop.
        /// @return Whether the prop was removed from the world.
        bool Remove(std::uint64_t key);

        /// @param key Key belonging to one of the unit's native props.
        /// @return Whether the original placement and damage state were restored.
        bool Restore(std::uint64_t key);

        /// Resets a prop and attaches its physics and spatial node.
        ///
        /// @param prop Detached object backed by live storage.
        /// @return Whether the prop was admitted without displacing another body.
        static bool Show(black::UnitProp& prop);

        /// @param prop Object to detach, left alone when already out of the world.
        static void Hide(black::UnitProp& prop);

    private:
        struct Batch;
        struct Pool;
        struct Object;
        struct Change;

        /// @param slot Slot supplying a native prop.
        /// @param model Model key.
        /// @return Standalone model in that dictionary, or null.
        static GPointer<black::PropModel> FindModel(const black::UnitSlot& slot, std::uint64_t model);

        /// @return Storage for additions and moves involving the world's own models.
        Pool& Native();

        /// @param source Imported spatial unit.
        /// @return Prepared batch, or null if none has been published.
        Batch* FindBatch(Source source) const noexcept;

        /// @param source Source spatial unit.
        /// @param placements Needed model indices.
        /// @return The batch holding all requested models, or null on failure.
        Batch* Load(Source source, std::span<const std::uint32_t> placements);

        /// @param pool Owner of the model and object storage.
        /// @param unit Destination unit.
        /// @param key Unique instance key.
        /// @param model Source model key.
        /// @param shape Corresponding standalone model.
        /// @param matrix New placement.
        /// @return Live instance or null on invalid input or failed admission.
        GPointer<black::UnitProp> Insert(Pool& pool, int unit, std::uint64_t key, std::uint64_t model, GPointer<black::PropModel> shape, const Matrix& matrix);

        /// @param unit Unit leaving the world, or zero for all units at mission exit.
        void Leave(int unit);

        /// Expires the world's tickets, retaining pages still visible to the GPU.
        void Close();
        /// Polls retiring archives and discards fully drained batches.
        void Collect();

        std::vector<std::unique_ptr<Batch>> batches; ///< Owned placements grouped by source dictionary.
        std::map<std::uint64_t, Object*> added;      ///< Live additions by destination key.
        std::map<std::uint64_t, Change> changes;     ///< Original props given new transforms.
        bool installed = false;                      ///< Whether title construction is available.
    };
}
