#include <foundry/fixes/detail/ActorTables.hpp>

#include <algorithm>
#include <utility>

namespace foundry::fixes
{
    using namespace black;

    namespace
    {
        /// Reserves a slice of a checked contiguous guest allocation.
        ///
        /// @tparam T Array element.
        /// @param cursor Next free byte.
        /// @param entries Number of elements.
        /// @return First element.
        template <typename T>
        GPointer<T> Take(GPointer<std::byte>& cursor, std::uint32_t entries) noexcept
        {
            const auto first = cursor.As<T>();
            cursor = cursor + entries * sizeof(T);
            return first;
        }
    }

    bool ActorTables::Reserve(bjit::guest::Machine& machine, const CharacterPool& pool, const AIManager& manager, const AnimationStorage& animations, std::uint32_t additional)
    {
        count = 0;
        const auto& available = pool.Available;
        if (!additional || !available.Slots || !pool.Living || !manager.Used || !manager.Behaviours ||
            !animations.Blocks || !animations.Active || !animations.Stride || pool.Capacity != manager.Count ||
            !pool.Capacity || pool.Count > pool.Capacity || available.Count > available.Capacity ||
            available.Capacity < pool.Capacity || animations.Capacity < pool.Capacity)
            return false;
        if (current.Storage && (current.Free != available.Slots || current.Living != pool.Living ||
                                current.Behaviours != manager.Behaviours || current.Used != manager.Used ||
                                current.Blocks != animations.Blocks || current.Active != animations.Active))
            return false;

        const auto required = static_cast<std::uint64_t>(pool.Capacity) + additional;
        if (required > current.Capacity)
        {
            const auto slots = std::max(required, 2 * static_cast<std::uint64_t>(pool.Capacity));
            const auto bodies = slots + available.Capacity - pool.Capacity;
            const auto workspace = 2 * (slots - pool.Capacity) + animations.Capacity;
            const auto bytes = (bodies + 2 * slots + 2 * workspace) * sizeof(GPointer<void>) + bodies * sizeof(ActorDetail) + slots;
            if (bytes > UINT32_MAX)
                return false;

            pending = {};
            if (!pending.Storage.Reserve(machine, static_cast<std::uint32_t>(bytes)))
                return false;
            pending.Capacity = static_cast<std::uint32_t>(slots);
            const auto bodyCount = static_cast<std::uint32_t>(bodies);
            const auto blockCount = static_cast<std::uint32_t>(workspace);
            GPointer<std::byte> cursor(pending.Storage.GetAddress());
            pending.Free = Take<GPointer<Character>>(cursor, bodyCount);
            pending.Living = Take<GPointer<Character>>(cursor, pending.Capacity);
            pending.Behaviours = Take<GPointer<void>>(cursor, pending.Capacity);
            pending.Blocks = Take<GPointer<std::byte>>(cursor, blockCount);
            pending.Active = Take<GPointer<std::byte>>(cursor, blockCount);
            pending.Ranks = Take<ActorDetail>(cursor, bodyCount);
            pending.Used = Take<std::uint8_t>(cursor, pending.Capacity);
        }
        count = additional;
        return true;
    }

    void ActorTables::Publish(CharacterPool& pool, AIManager& manager, AnimationStorage& animations, GPointer<std::byte> blocks, GAllocation& old) noexcept
    {
        if (!count || !blocks)
            return;
        auto& available = pool.Available;
        if (pending.Storage)
        {
            std::copy_n(available.Slots.Get(), available.Capacity, pending.Free.Get());
            std::copy_n(pool.Living.Get(), pool.Capacity, pending.Living.Get());
            std::copy_n(manager.Behaviours.Get(), manager.Count, pending.Behaviours.Get());
            std::copy_n(manager.Used.Get(), manager.Count, pending.Used.Get());
            std::copy_n(animations.Blocks.Get(), animations.Capacity, pending.Blocks.Get());
            std::copy_n(animations.Active.Get(), animations.Capacity, pending.Active.Get());
            old = std::move(current.Storage);
            current = std::move(pending);
            available.Slots = current.Free;
            pool.Living = current.Living;
            manager.Behaviours = current.Behaviours;
            manager.Used = current.Used;
            animations.Blocks = current.Blocks;
            animations.Active = current.Active;
        }
        std::fill_n(available.Slots.Get() + available.Capacity, count, GPointer<Character>());
        std::fill_n(pool.Living.Get() + pool.Capacity, count, GPointer<Character>());
        std::fill_n(manager.Behaviours.Get() + manager.Count, count, GPointer<void>());
        std::fill_n(manager.Used.Get() + manager.Count, count, 0);
        for (std::uint32_t index = 0; index < 2 * count; ++index)
        {
            const auto slot = animations.Capacity + index;
            animations.Blocks[slot] = blocks + index * animations.Stride;
            animations.Active[slot] = nullptr;
        }
        animations.Capacity += 2 * count;
        available.Capacity += count;
        pool.Capacity += count;
        manager.Count += count;
        count = 0;
    }
}
