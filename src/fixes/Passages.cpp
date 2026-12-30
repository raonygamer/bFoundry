#include <foundry/fixes/Passages.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/PropAction.hpp>
#include <foundry/black/ResourceKey.hpp>
#include <foundry/fixes/UnitResidency.hpp>

#include <array>
#include <bit>

namespace foundry::fixes
{
    namespace
    {
        using black::PropAction;
        using black::ResourceKey;
        using black::World;
        using Action = black::PropCommand::Action; ///< Operations on the placed door.

        /// A one-way door between consecutive units.
        struct Closure
        {
            std::uint8_t Level;      ///< Disc level number.
            int Incoming;            ///< Later of the two units connected by the opening.
            std::uint64_t Output;    ///< Command key in the stage script.
            std::uint64_t Placement; ///< Instance key in the unit geometry.
            Action Operation;        ///< Expected action on the door.
        };

        /// Asylum shutters and Gulag blast doors. See docs/backtracking.md for the corresponding areas.
        /// @note In Gulag the last area belongs to unit 7 but its command and door both belong to unit 6.
        constexpr std::array Closures = {
            Closure{ 4, 5, *ResourceKey::Encode("GP0505000567"), *ResourceKey::Encode("LW04053240"), Action::Attach },
            Closure{ 4, 7, *ResourceKey::Encode("GP0507000638"), *ResourceKey::Encode("LW04074484"), Action::Attach },
            Closure{ 8, 6, *ResourceKey::Encode("GP0806000014"), *ResourceKey::Encode("LW080615"), Action::Animate },
            Closure{ 8, 7, *ResourceKey::Encode("GP0806000015"), *ResourceKey::Encode("LW080614"), Action::Animate }
        };

        /// @param world Mission whose script is firing.
        /// @param action Command with live guest pointers.
        /// @return The matching closure or null for a different output, target or command.
        const Closure* FindClosure(const World& world, const PropAction& action) noexcept
        {
            if (!PropAction::Methods || action.Object.Methods.GetAddress() != PropAction::Methods.GetAddress() ||
                !action.Command || action.Command->Count != 1 || !action.Targets)
                return nullptr;

            const auto target = action.Targets[0];
            if (!target || !black::CompactProp::Methods || target->Methods.GetAddress() != black::CompactProp::Methods.GetAddress())
                return nullptr;

            for (const auto& door : Closures)
            {
                if (door.Level == world.Level && door.Output == action.Object.ID() &&
                    door.Operation == action.Command->Operation && door.Placement == std::bit_cast<std::uint64_t>(target->Key))
                    return &door;
            }
            return nullptr;
        }
    }

    bool Passages::Closes(const World& world, const PropAction& action) noexcept
    {
        return FindClosure(world, action) != nullptr;
    }

    void Passages::Install(HookGroup& hooks)
    {
        if (!PropAction::Methods || !black::CompactProp::Methods || !PropAction::Trigger ||
            PropAction::Methods->Trigger.GetAddress() != PropAction::Trigger.GetAddress())
            return;

        hooks.HookFunction(PropAction::Trigger, [](auto& original, GPointer<black::ScriptObject> object, GPointer<void> instigator)
        {
            // The area still disarms and fires all its other links. Only the closing command
            // is withheld, and only while there is a real floor to return to on both sides.
            if (const auto* world = World::Get(); object && world && UnitResidency::IsEnabled(*world))
            {
                const auto* door = FindClosure(*world, *object.As<PropAction>());
                if (door && UnitResidency::IsResident(*world, door->Incoming - 1) && UnitResidency::IsResident(*world, door->Incoming))
                    return;
            }
            original(object, instigator);
        });
    }
}
