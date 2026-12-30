#include <foundry/fixes/detail/WeaponVoices.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/fixes/detail/PhysicsPool.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <memory>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::WeaponSound;

        /// Each of the two fire modes can own a sound. The solver bounds the number of owners.
        constexpr std::uint32_t Maximum = 2 * PhysicsBudget::Maximum;
        /// ESI still points to the sound manager. Both arrays and the initial pitch are ready.
        constexpr game::CodeSite Initialized = { 0x001457B4, "5B C3 CC CC CC CC CC CC CC CC CC CC 8B 4C 24 10" };
        /// Only AI fire modes claim a voice. Save it before binding its samples.
        constexpr game::CodeSite Claimed = { 0x001C2811, "8B 4E 04 89 46 10 8B 91 F0 00 00 00 8B 92 20 03 00" };
        /// Follow the normal continuation if backing memory runs out. Update skips null voices.
        constexpr game::CodeSite Silent = { 0x001C283E, "0F 57 C0 8B 56 04 F3 0F 10 0D ? ? ? ? 8B 0D" };

        /// @param address Weapon sound manager initialized by 0x145650.
        /// @return Arrays and count shared by the allocator and mixer.
        GPointer<black::WeaponVoices> Table(std::uint32_t address) noexcept
        {
            return GPointer<black::WeaponVoices>(address + 0x268);
        }
    }

    bool WeaponVoices::Ensure(std::uint32_t count)
    {
        if (count > Maximum)
            return false;
        if (count <= committed)
            return true;
        const auto next = std::min(Maximum, std::max(count, committed * 2));
        const auto additional = next - committed;
        if (!records.Commit(committed * sizeof(WeaponSound), additional * sizeof(WeaponSound)) ||
            !order.Commit(committed * sizeof(GPointer<WeaponSound>), additional * sizeof(GPointer<WeaponSound>)))
            return false;
        committed = next;
        return true;
    }

    bool WeaponVoices::Initialize(bjit::guest::Machine& machine, black::WeaponVoices& table)
    {
        if (!table.Records || !table.Order || !table.Count || table.Count > Maximum ||
            (!records && !records.ReserveSparse(machine, Maximum * sizeof(WeaponSound))) ||
            (!order && !order.ReserveSparse(machine, Maximum * sizeof(GPointer<WeaponSound>))) ||
            !Ensure(table.Count))
            return false;
        initial = table.Records[0];
        const GPointer<WeaponSound> slots(records.GetAddress());
        const GPointer<GPointer<WeaponSound>> sorted(order.GetAddress());
        std::copy_n(table.Records.Get(), table.Count, slots.Get());
        for (std::uint32_t i = 0; i < table.Count; ++i)
            sorted[i] = slots + i;
        table = { slots, sorted, table.Count };
        return true;
    }

    GPointer<WeaponSound> WeaponVoices::Append(black::WeaponVoices& table)
    {
        if (!table.Count || table.Count > committed || table.Records.GetAddress() != records.GetAddress() ||
            table.Order.GetAddress() != order.GetAddress() || !Ensure(table.Count + 1))
            return {};
        const auto voice = table.Records + table.Count;
        *voice = initial;
        voice->Pitch = table.Records[0].Pitch;
        voice->Claimed = 1;
        table.Order[table.Count++] = voice;
        return voice;
    }

    void WeaponVoices::Install(HookGroup& hooks)
    {
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "weapon voices", std::array{ Initialized, Claimed, Silent }))
            return;

        struct State
        {
            WeaponVoices Pool;                    ///< Stable guest storage reused on restart.
            GPointer<black::WeaponVoices> Active; ///< Most recently initialized sound manager.
        };

        const auto state = std::make_shared<State>();
        hooks.HookInstruction(Initialized.Address, [state](InstructionContext& cpu)
        {
            const auto table = Table(cpu.GetRegister(Register::ESI));
            state->Active = state->Pool.Initialize(*GetRunner().Machine, *table) ? table : nullptr;
        });
        hooks.HookInstruction(Claimed.Address, [state](InstructionContext& cpu)
        {
            auto& sound = cpu.GetRegister(Register::EAX);
            if (sound)
                return;
            if (state->Active)
                sound = state->Pool.Append(*state->Active).GetAddress();
            if (!sound)
            {
                GPointer<black::FireMode>(cpu.GetRegister(Register::ESI))->Sound = nullptr;
                cpu.ContinueAt(Silent.Address);
            }
        });
    }
}
