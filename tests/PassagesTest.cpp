#include <foundry/GAllocation.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/PropAction.hpp>
#include <foundry/fixes/Passages.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/host/Run.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/runtime/RuntimePackage.hpp>
#include <runner/tests/Suite.hpp>

#include <bit>

/// Synthetic prop commands in the title's address space.
namespace
{
    using namespace black;
    using foundry::fixes::Passages;
    using Action = PropCommand::Action; ///< Operations of the two kinds of door.

    /// Command and placement reached through the same guest pointers as in a live script.
    struct Command
    {
        PropCommand Data;          ///< Command with exactly one expected target.
        GPointer<UnitProp> Target; ///< Resolved slot.
        UnitProp Prop;             ///< Common placement fields.
    };

    /// Exercises the four disc commands and rejects similar but unrelated outputs.
    void CheckClosures()
    {
        bjit::guest::Machine machine;
        const runner::runtime::RuntimePackage package = {};
        const runner::Launch startup = { .Package = package };
        runner::Context core = { .Startup = startup, .Machine = &machine };
        foundry::host::Context session = { core, {}, foundry::host::Revision::USA };
        const foundry::host::Scope scope(session);
        foundry::GAllocation storage;
        RUNNER_CHECK(storage.Reserve(machine, sizeof(Command)));
        if (!storage)
            return;

        const foundry::game::CodeSearch code(machine);
        RUNNER_CHECK(PropAction::Methods.Resolve(code));
        RUNNER_CHECK(CompactProp::Methods.Resolve(code));
        RUNNER_CHECK(CompoundProp::Methods.Resolve(code));
        const GPointer<Command> command(storage.GetAddress());
        *command = {};
        World world = {};
        PropAction action = {};
        action.Object.Methods = PropAction::Methods.GetPointer();
        action.Command = GPointer<const PropCommand>::Of(&command->Data);
        action.Targets = GPointer<GPointer<UnitProp>>::Of(&command->Target);
        command->Target = GPointer<UnitProp>::Of(&command->Prop);
        command->Prop.Methods = CompactProp::Methods.GetPointer();
        command->Data.Count = 1;

        const auto match = [&](std::uint8_t level, std::uint64_t output, std::uint64_t placement, Action operation)
        {
            world.Level = level;
            action.Object.Key = std::bit_cast<ScriptKey>(output);
            command->Prop.Key = std::bit_cast<ScriptKey>(placement);
            command->Data.Operation = operation;
            return Passages::Closes(world, action);
        };
        RUNNER_CHECK(match(4, 0x72AE4507A4C7D172ULL, 0x90CD98E7966938C0ULL, Action::Attach));
        RUNNER_CHECK(match(4, 0x72AE45098D0FD73BULL, 0x90CD98E9851DD9C0ULL, Action::Attach));
        RUNNER_CHECK(match(8, 0x72AE56EA3BEBB167ULL, 0x90CDB0C002C68000ULL, Action::Animate));
        RUNNER_CHECK(!match(8, 0x72AE56EA3BEBB167ULL, 0x90CDB0C0029F7000ULL, Action::Animate));
        RUNNER_CHECK(!match(4, 0x72AE56EA3BEBB168ULL, 0x90CDB0C0029F7000ULL, Action::Animate));
        RUNNER_CHECK(!match(8, 0x72AE56EA3BEBB168ULL, 0x90CDB0C0029F7000ULL, Action::Attach));
        RUNNER_CHECK(!match(8, 0x72AE56EA3BEBB169ULL, 0x90CDB0C0029F7000ULL, Action::Animate));
        RUNNER_CHECK(match(8, 0x72AE56EA3BEBB168ULL, 0x90CDB0C0029F7000ULL, Action::Animate));

        command->Data.Count = 2;
        RUNNER_CHECK(!Passages::Closes(world, action));
        command->Data.Count = 1;
        command->Prop.Methods = CompoundProp::Methods.GetPointer();
        RUNNER_CHECK(!Passages::Closes(world, action));
        command->Prop.Methods = CompactProp::Methods.GetPointer();
        action.Object.Methods = {};
        RUNNER_CHECK(!Passages::Closes(world, action));
        action.Object.Methods = PropAction::Methods.GetPointer();
        command->Target = {};
        RUNNER_CHECK(!Passages::Closes(world, action));
        action.Targets = {};
        RUNNER_CHECK(!Passages::Closes(world, action));
        action.Command = {};
        RUNNER_CHECK(!Passages::Closes(world, action));
    }

    const runner::tests::Suite Closures(BRUNNER_TEST_NAME, "door-commands", CheckClosures); ///< Exact matches only.
}
