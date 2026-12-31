#include <foundry/fixes/detail/UnitAmbience.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/fixes/detail/UnitStorage.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <utility>

namespace foundry::fixes::detail
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::AmbientEmitter;
        using black::AmbientPlacement;
        using black::AmbientPlayer;
        using black::LevelArena;
        using black::LevelMemory;
        using black::SoundSystem;
        using black::UnitSlot;

        /// 0xB6310 has already relocated the payload. ECX dispatches its kind.
        constexpr game::CodeSite Dispatch = { 0x000B631C, "8B 08 83 F9 44 0F 87 EC 00 00 00 FF 24 8D ? ? ? ?" };
        /// Kinds sharing this case normally start with a relative link. An
        /// ambient placement instead starts with the X coordinate at 0x14F007.
        constexpr game::CodeSite Link = { 0x000B6406, "8B 40 04 8B 08 85 C9 74 04 03 C8 89 08 C3" };
        constexpr GAddress Linked = { 0x000B6413 }; ///< Final return of Link.
        /// The outgoing unit is in EBP. The loop clears every placement in EBX,
        /// even those just registered by the adjoining stage.
        constexpr game::CodeSite Clear = { 0x001EB3A0, "C6 84 3B 80 18 00 00 00 8B 06 8B CE C7 46 FC 08 00 00 00 FF 50 08" };
        /// Advance both the occupancy index in EDI and the voice ticket in ESI.
        constexpr game::CodeSite Continue = { 0x001EB3B6, "47 83 C6 60 83 FF 40 7C E1 8B 0D ? ? ? ? 8B 91 C8 D3 00 00" };
        /// The sound update calls 0x14EFA0 with the player in EBX, the emitter
        /// index in ESI and the frame's original time step from the stack.
        constexpr game::CodeSite Update = { 0x00154BA3, "8B 45 0C 50 53 8B C6 E8 ? ? ? ? 46 83 FE 40 7C EE" };
        /// After all 64 slots the next operation needs the original player.
        constexpr game::CodeSite Finished = { 0x00154BB5, "8B 0D ? ? ? ? 8B 53 58 89 BC 24 B4 00 00 00 F3 0F 10" };

        /// One stage's placement records at their original indices.
        using Selection = std::array<GPointer<const AmbientPlacement>, AmbientPlayer::Capacity>;

        /// @return Level player while the title's sound system is available.
        GPointer<AmbientPlayer> GetPlayer() noexcept
        {
            const auto* system = SoundSystem::Get();
            return system && system->Output ? system->Output->Ambience : nullptr;
        }

        /// @param player The level's registration table.
        /// @param arena One complete stage file.
        /// @param selected Destination for exact placement identities.
        /// @return False for invalid bounds or a path split between files.
        /// @note The path search at 0x146FA0 reads only the current player's used
        ///       slots. Its point at 0x1472F7 must be a valid, aligned position.
        bool Select(const AmbientPlayer& player, const LevelArena& arena, Selection& selected) noexcept
        {
            if (!UnitStorage::Size(arena))
                return false;
            for (std::size_t i = 0; i < selected.size(); ++i)
            {
                const auto definition = player.Emitters[i].Definition;
                if (player.Used[i] && definition && definition.GetAddress() >= arena.Base.GetAddress() &&
                    std::uint64_t(definition.GetAddress()) + sizeof(AmbientPlacement) <= arena.Top.GetAddress())
                {
                    if (definition.GetAddress() % 16)
                        return false;
                    selected[i] = definition;
                }
            }
            for (const auto source : selected)
            {
                if (source && source->Path >= 0 && source->Point == 0)
                {
                    if (std::ranges::none_of(selected, [source](const auto point)
                    {
                        return point && point->Path == source->Path && point->Point > 0;
                    }))
                        return false;
                }
            }
            return true;
        }
    }

    std::span<const AmbientPlayer> UnitAmbience::GetPlayers() const noexcept
    {
        return { GPointer<const AmbientPlayer>(tables.GetAddress()).Get(), count };
    }

    bool UnitAmbience::Capture(bjit::guest::Machine& machine, GPointer<AmbientPlayer> player, const LevelArena& arena, std::uint32_t capacity)
    {
        if (!player || !player->Dictionary || (owner && player != owner) || (count && player->Dictionary != GetPlayers().front().Dictionary))
            return false;
        Selection selected = {};
        if (!Select(*player, arena, selected))
            return false;
        if (std::ranges::none_of(selected, [](auto record)
        {
            return bool(record);
        }))
            return true;
        if (count >= capacity || capacity > std::numeric_limits<std::uint32_t>::max() / sizeof(AmbientPlayer) ||
            (!tables && !tables.ReserveSparse(machine, capacity * sizeof(AmbientPlayer))) ||
            !tables.Commit(count * sizeof(AmbientPlayer), sizeof(AmbientPlayer)))
            return false;

        const GPointer<AmbientPlayer> base(tables.GetAddress());
        auto& fresh = *std::construct_at((base + count).Get());
        fresh.Dictionary = player->Dictionary;
        fresh.Random = player->Random;
        for (std::size_t i = 0; i < selected.size(); ++i)
        {
            auto& destination = fresh.Emitters[i];
            auto& source = player->Emitters[i];
            // Reset calls the ticket's virtual stop even for unused slots.
            // Preserve its methods but give the voice to exactly one table.
            destination.State = AmbientEmitter::Stopped;
            destination.Ticket = source.Ticket;
            destination.Ticket.Entry = nullptr;
            destination.Ticket.Generation = 0;
            if (selected[i])
            {
                std::swap(destination, source);
                fresh.Used[i] = std::exchange(player->Used[i], 0);
            }
        }
        owner = player;
        ++count;
        return true;
    }

    void UnitAmbience::Begin(const UnitSlot& source, const UnitSlot& successor, std::uint32_t capacity)
    {
        const auto player = GetPlayer();
        const auto& arenas = LevelMemory::Instance->Arenas;
        if (!player || !player->Dictionary || (owner && owner != player) || source.StageArena >= arenas.size())
            return;
        if (successor.Active && successor.Stage && successor.StageArena < arenas.size() && successor.StageArena != source.StageArena)
        {
            const auto& arena = arenas[successor.StageArena];
            Selection selected = {};
            if (successor.Stage.GetAddress() == arena.Base.GetAddress() && Select(*player, arena, selected))
            {
                owner = player;
                retiring = GPointer<const UnitSlot>::Of(&source);
                preserve = selected;
            }
        }
        if (!Capture(*GetRunner().Machine, player, arenas[source.StageArena], capacity))
            Logger::Warn("streaming: cannot retain ambient sounds for unit {}", source.Resident);
    }

    void UnitAmbience::End() noexcept
    {
        retiring = nullptr;
        preserve = {};
    }

    GPointer<AmbientPlayer> UnitAmbience::Next(GPointer<AmbientPlayer> player) const noexcept
    {
        if (!count)
            return {};
        const GPointer<AmbientPlayer> first(tables.GetAddress());
        const auto end = first + count;
        if (player == owner)
        {
            if (player == GetPlayer() && player->Dictionary == first->Dictionary)
                return first;
            return {};
        }
        if (player < first || player >= end || (player.GetAddress() - first.GetAddress()) % sizeof(AmbientPlayer))
            return {};
        const auto next = player + 1;
        return next == end ? owner : next;
    }

    void UnitAmbience::Stop()
    {
        End();
        if (count && owner == GetPlayer() && owner->Dictionary == GetPlayers().front().Dictionary)
        {
            const GPointer<AmbientPlayer> first(tables.GetAddress());
            while (count)
            {
                --count;
                AmbientPlayer::Reset(first + count);
            }
        }
        count = 0;
        tables.Reset();
        owner = nullptr;
        reported = false;
    }

    std::shared_ptr<UnitAmbience> UnitAmbience::Install(HookGroup& hooks)
    {
        const game::CodeSearch code(*GetRunner().Machine);
        constexpr std::array Relocation = { Dispatch, Link };
        if (game::Present(code, "ambient placement", Relocation))
        {
            hooks.HookInstruction(Link.Address, [](InstructionContext& cpu)
            {
                if (cpu.GetRegister(Register::ECX) == AmbientPlacement::Kind)
                    cpu.ContinueAt(Linked);
            });
        }

        constexpr std::array Sites = { Clear, Continue, Update, Finished };
        if (!SoundSystem::Current || !AmbientPlayer::Register || !AmbientPlayer::Reset || !game::Present(code, "unit ambience", Sites))
            return {};

        auto state = std::make_shared<UnitAmbience>();
        hooks.HookFunction(AmbientPlayer::Register, [state](auto& original, GPointer<AmbientPlayer> player, GPointer<const AmbientPlacement> source)
        {
            // The scan ends at 64, but 0x13D703 writes the resulting index even
            // when full. Slot 64 would overwrite active occupancy bytes.
            if (player && source && std::ranges::find(player->Used, 0) != player->Used.end())
                original(player, source);
            else if (!std::exchange(state->reported, true))
                Logger::Warn("streaming: ambient sound registration unavailable");
        });
        hooks.HookInstruction(Clear.Address, [state](InstructionContext& cpu)
        {
            if (!state->retiring || cpu.GetRegister(Register::EBP) != state->retiring.GetAddress() ||
                cpu.GetRegister(Register::EBX) != state->owner.GetAddress())
                return;
            const auto index = cpu.GetRegister(Register::EDI);
            if (index < state->preserve.size() && state->preserve[index] && state->owner->Used[index] &&
                state->owner->Emitters[index].Definition == state->preserve[index])
                cpu.ContinueAt(Continue.Address);
        });
        hooks.HookInstruction(Finished.Address, [state](InstructionContext& cpu)
        {
            if (cpu.GetRegister(Register::ESI) != AmbientPlayer::Capacity)
                return;
            auto& player = cpu.GetRegister(Register::EBX);
            if (const auto next = state->Next(GPointer<AmbientPlayer>(player)))
            {
                player = next.GetAddress();
                if (next != state->owner)
                {
                    cpu.GetRegister(Register::ESI) = 0;
                    cpu.ContinueAt(Update.Address);
                }
            }
        });
        return state;
    }
}
