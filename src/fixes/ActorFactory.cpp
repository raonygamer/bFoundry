#include <foundry/fixes/detail/ActorFactory.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <memory>
#include <utility>

namespace foundry::fixes
{
    /// The original constructors run during startup with a level allocator selected.
    /// A growth operation can also run while another thread streams a different unit.
    namespace
    {
        using namespace black;
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using game::CodeSite;

        /// Do not select arenas 11 and 0 globally when constructing an extra collision shape.
        constexpr CodeSite SelectShapes = { 0x001E0143, "C7 05 ? ? ? ? 0B 00 00 00 C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? 80 00 00 00" };
        /// Resume at the first shape allocation with the constructor arguments intact.
        constexpr CodeSite ShapeStart = { 0x001E0161, "E8 ? ? ? ? 8B 50 08 8B 38 8B 48 04 8B 40 0C 89" };
        /// Skip the matching restore of the shared arena.
        constexpr CodeSite SelectDefault = { 0x001E03A5, "C7 05 ? ? ? ? 00 00 00 00 C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? 80 00 00 00" };
        /// Shape constructor epilogue.
        constexpr CodeSite ShapeEnd = { 0x001E03C3, "5F 8B E5 5D C3 CC CC CC CC CC CC CC CC 55 8B EC 83 E4 F0" };

        /// The soldier's virtual collision setup selects a second global arena.
        constexpr CodeSite SelectHull = { 0x001CD378, SelectShapes.Code };
        /// First geometry instruction after arena selection.
        constexpr CodeSite HullStart = { 0x001CD396, ShapeStart.Code };
        /// Use the construction-local alignment for both hull allocations.
        constexpr CodeSite HullAlign = { 0x001CD3B0, "89 44 24 3C 83 C4 10 B8 ? ? ? ? 89 4A 14 E8" };
        /// Second hull allocation, also through EDX.
        constexpr CodeSite HullJoint = { 0x001CD47C, "B9 10 00 00 00 8B F8 33 F6 B8 ? ? ? ? 89 74 24 2C 89 4A 14" };
        /// Two arena writes straddle the saved ESI pop at 0x1CD4C3.
        constexpr CodeSite RestoreHull = { 0x001CD4BD, "89 35 ? ? ? ? 5E C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? 80 00 00 00 5B" };
        /// Restore ESI without touching the default arena.
        constexpr CodeSite HullPop = { 0x001CD4C3, "5E C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? 80 00 00 00 5B" };
        /// Restore the selected global arena in the original startup path only.
        constexpr CodeSite HullDefault = { 0x001CD4C4, "C7 05 ? ? ? ? ? ? ? ? C7 05 ? ? ? ? 80 00 00 00 5B" };
        /// Resume at the saved EBX pop.
        constexpr CodeSite HullEnd = { 0x001CD4D8, "5B 8B E5 5D C3 CC CC CC 83 EC 0C 8B 46 0C 53 55 33" };

        /// Each constructor reads the selected arena before setting or restoring alignment.
        constexpr CodeSite ShapeAlign = { 0x001E017B, "89 44 24 38 83 C4 0C B8 ? ? ? ? 89 4A 14 E8" };
        /// Align the second shape allocation through EDX.
        constexpr CodeSite BodyAlign = { 0x001E02C4, "B9 10 00 00 00 89 7C 24 2C 8B F8 F3 0F 59 C1" };
        /// Select the private arena for the socket table.
        constexpr CodeSite SocketAlign = { 0x001E05FA, "8B 50 14 C7 40 14 10 00 00 00 33 C0 89 54 24 0C" };
        /// Restore socket alignment to the same private arena.
        constexpr CodeSite SocketReset = { 0x001E0641, "8B 44 24 0C F3 0F 10 05 ? ? ? ? 89 42 14 33 C0" };
        /// Align the rig palette through EAX.
        constexpr CodeSite RigAlign = { 0x0017EBA6, "8B 48 14 C7 40 14 10 00 00 00 33 C0 8D 56 30" };
        /// Restore palette alignment through EDX.
        constexpr CodeSite RigReset = { 0x0017EBF4, "8B 44 24 1C 8A 4D 08 8B 3D ? ? ? ? 89 42 14" };
        /// ECX at RigBind is the rig just returned by 0x17EAE0.
        constexpr CodeSite RigSearch = { 0x001E05BE, "8B 88 F4 00 00 00 83 F9 21 8D B8 F4 00 00 00" };
        /// Bind the newly initialized rig without consuming a native slot.
        constexpr CodeSite RigBind = { 0x001E05EF, "89 8B 28 03 00 00 A1 ? ? ? ? 8B 50 14 C7 40 14" };

        /// EAX holds the behaviour table. Leave its existing prefix and the player untouched.
        constexpr CodeSite Store = { 0x00197BF4, "89 2C 06 E8 ? ? ? ? 83 C6 04 83 C4 08 83 FE 40 89 74 24 18" };
        /// At startup 0x1909B0 detaches every temporary navigation participant. During
        /// a live growth only 0x189A36 may attach one, after it has acquired a body.
        constexpr CodeSite RegisterEmpty = { 0x00197BF7, "E8 ? ? ? ? 83 C6 04 83 C4 08 83 FE 40 89 74 24 18" };
        /// Dispose of both registration arguments before advancing the loop.
        constexpr CodeSite Advance = { 0x00197BFC, "83 C6 04 83 C4 08 83 FE 40 89 74 24 18 0F 8C" };
        /// Start of the unique player records after all soldier records.
        constexpr CodeSite Player = { 0x00197C0F, "8B 0D ? ? ? ? 8B 11 8D 44 24 14 50 6A 70 89 5C" };
        /// Balance the saved EBP without constructing another player.
        constexpr CodeSite RestoreFrame = { 0x00197E40, "5D 74 10 8B 54 24 24 50 68 D0 00 00 00 52 FF D1" };
        /// Avoid the player-only allocation after restoring the frame.
        constexpr CodeSite PlayerEnd = { 0x00197E41, "74 10 8B 54 24 24 50 68 D0 00 00 00 52 FF D1 83 C4" };
        /// Shared success epilogue for the behaviour pass.
        constexpr CodeSite Return = { 0x00197EA8, "5F 5E B0 01 5B 83 C4 14 C2 04 00 CC CC CC CC CC CC" };
        /// Re-enter just the two-action constructor loop, preserving the scheduler and player.
        constexpr CodeSite Begin = { 0x001AE8D8, "89 9E 40 0A 00 00 89 9E 44 0A 00 00 33 FF 8D AE 04" };
        /// Initialize both actions for each controller in the new bank.
        constexpr CodeSite Actions = { 0x001AE9C8, "C7 44 24 10 10 00 00 00 8B 0D ? ? ? ? 8B 01" };
        /// Leave the existing global action pointers intact.
        constexpr CodeSite Finished = { 0x001AEA8D, "8B BE 90 2C 02 00 89 BE 40 11 00 00 68 F0 07 00 00" };
        /// Return after the final action in this page.
        constexpr CodeSite End = { 0x001AEAB0, "5F 5D 5B 83 C4 08 C3 CC CC CC CC CC CC CC CC CC 55 8B EC" };

        /// Measured USA allocations per complete agent occupy 46,080 bytes with 128-byte alignment.
        /// Keep the rounded upper bound local to the page. A different title build can request more.
        constexpr std::uint32_t AgentBytes = 64 * 1024;
        constexpr std::uint32_t Alignment = 128; ///< Largest alignment requested by the original constructors.

        /// Only redirects the synchronous calls of a page under construction.
        struct Construction
        {
            /// @param page Empty, fully reserved storage.
            /// @param first First new controller index.
            Construction(ActorPage& page, std::uint32_t first) noexcept :
                Arena(GPointer<LevelArena>::Of(&page.Arena)),
                First(first),
                Controllers(GPointer<AIBrain>::Of(page.Brains.data())),
                Previous(std::exchange(Current, this))
            {
            }

            /// Restore an enclosing constructor redirect on every exit.
            ~Construction()
            {
                Current = Previous;
            }

            GPointer<LevelArena> Arena;                ///< Alignment and cursor, private to this operation.
            std::uint32_t First;                       ///< Offset for the native behaviour factory.
            GPointer<AIBrain> Controllers;             ///< Beginning of the action constructor pass.
            GPointer<SoldierRig> Rig;                  ///< Rig for the current soldier only.
            Construction* Previous;                    ///< Restore the outer state at return.
            static thread_local Construction* Current; ///< Never redirects async disc jobs.
        };

        thread_local Construction* Construction::Current = nullptr;

        /// @param context Instruction about to set the requested alignment.
        /// @param target Register holding the selected arena.
        void UseArena(InstructionContext& context, Register target)
        {
            if (const auto* state = Construction::Current)
                context.GetRegister(target) = state->Arena.GetAddress();
        }
    }

    bool ActorFactory::Available()
    {
        constexpr std::array Sites = { SelectShapes, ShapeStart, SelectDefault, ShapeEnd, SelectHull, HullStart, HullAlign, HullJoint, RestoreHull, HullPop, HullDefault, HullEnd, ShapeAlign, BodyAlign, SocketAlign, SocketReset, RigAlign, RigReset,
                                       RigSearch, RigBind, Store, RegisterEmpty, Advance, Player, RestoreFrame, PlayerEnd, Return, Begin, Actions, Finished, End };
        return CharacterList::Insert && Soldier::Initialize && SoldierRig::Initialize && AnimationStorage::Current && Allocator::Reserve &&
               AIBrain::Construct && AIBrain::Initialize && BehaviourGroup::Construct && BehaviourGroup::Initialize &&
               game::Present(game::CodeSearch(*GetRunner().Machine), "actor constructors", Sites);
    }

    void ActorFactory::Install(HookGroup& hooks)
    {
        hooks.HookFunction(Allocator::Reserve, [](auto& original, GPointer<void> memory, std::uint32_t bytes) -> GPointer<void>
        {
            if (const auto* state = Construction::Current)
            {
                auto& arena = *state->Arena;
                const auto start = (arena.Top.GetAddress() + Alignment - 1) & ~(Alignment - 1);
                if (start <= arena.End.GetAddress() && bytes <= arena.End.GetAddress() - start)
                {
                    arena.Top = GPointer<std::byte>(start + bytes);
                    arena.Last = GPointer<void>(start);
                    return arena.Last;
                }
            }
            return original(memory, bytes);
        }, bjit::guest::BindingTraits());

        const auto skip = [&hooks](CodeSite first, CodeSite after)
        {
            hooks.HookInstruction(first.Address, [after](InstructionContext& context)
            {
                if (Construction::Current)
                    context.ContinueAt(after.Address);
            });
        };
        skip(SelectShapes, ShapeStart);
        skip(SelectDefault, ShapeEnd);
        skip(SelectHull, HullStart);
        skip(RestoreHull, HullPop);
        skip(HullDefault, HullEnd);
        skip(RegisterEmpty, Advance);
        skip(Player, RestoreFrame);
        skip(PlayerEnd, Return);
        skip(Finished, End);
        for (const auto& site : { ShapeAlign, BodyAlign, HullAlign, HullJoint, SocketReset, RigReset })
            hooks.HookInstruction(site.Address, [](InstructionContext& context)
            {
                UseArena(context, Register::EDX);
            });
        for (const auto& site : { SocketAlign, RigAlign })
            hooks.HookInstruction(site.Address, [](InstructionContext& context)
            {
                UseArena(context, Register::EAX);
            });

        hooks.HookInstruction(RigSearch.Address, [](InstructionContext& context)
        {
            const auto* state = Construction::Current;
            if (state && state->Rig)
            {
                context.GetRegister(Register::ECX) = state->Rig.GetAddress();
                context.ContinueAt(RigBind.Address);
            }
        });
        hooks.HookInstruction(Store.Address, [](InstructionContext& context)
        {
            if (const auto* state = Construction::Current)
                context.GetRegister(Register::EAX) += state->First * sizeof(GPointer<void>);
        });
        hooks.HookInstruction(Begin.Address, [](InstructionContext& context)
        {
            if (const auto* state = Construction::Current)
            {
                // 0x1AE9C2 positions EDI at the second action pointer in each brain.
                context.GetRegister(Register::EDI) = state->Controllers.GetAddress() + 0x9E0;
                context.ContinueAt(Actions.Address);
            }
        });
    }

    bool ActorFactory::Reserve(bjit::guest::Machine& machine, const CharacterPool& pool, const AIManager& manager, const AnimationStorage& animations, ActorTables& tables)
    {
        const auto bytes = sizeof(ActorPage) + AgentBytes * ActorPage::Size + 2ull * animations.Stride * ActorPage::Size;
        if (!pool.Soldiers.front().Methods || bytes > UINT32_MAX || !storage.Reserve(machine, static_cast<std::uint32_t>(bytes)))
            return false;
        if (!tables.Reserve(machine, pool, manager, animations, ActorPage::Size))
            return false;
        auto& page = *std::construct_at(GetPage().Get());
        auto& arena = page.Arena;
        arena.Base = (GetPage() + 1).As<std::byte>();
        arena.Top = arena.Base;
        arena.End = arena.Base + AgentBytes * ActorPage::Size;
        arena.Alignment = Alignment;
        arena.Enabled = 1;
        return true;
    }

    void ActorFactory::Construct(CharacterPool& pool, AIManager& manager, AnimationStorage& animations, ActorTables& tables)
    {
        auto& page = *GetPage();
        const auto first = manager.Count;
        tables.Publish(pool, manager, animations, page.Arena.End, previous);
        Construction state(page, first);
        for (std::uint32_t index = 0; index < ActorPage::Size; ++index)
        {
            auto& body = page.Bodies[index];
            body.Methods = pool.Soldiers.front().Methods;
            state.Rig = GPointer<SoldierRig>::Of(&page.Rigs[index]);
            SoldierRig::Initialize(state.Rig, 0);
            const auto actor = GPointer<Soldier>::Of(&body);
            Soldier::Initialize(actor, 0);
            auto& carried = actor.As<Character>()->Carried;
            carried.Slots = GPointer<GPointer<WeaponInstance>>::Of(page.Weapons[index].data());
            carried.SlotCount = static_cast<std::int8_t>(page.Weapons[index].size());

            const auto brain = GPointer<AIBrain>::Of(&page.Brains[index]);
            AIBrain::Construct(brain);
            AIBrain::Initialize(brain);
            brain->Index = first + index;
        }
        state.Rig = nullptr;
        const auto table = GPointer<GPointer<GPointer<void>>>::Of(&manager.Behaviours).As<std::byte>();
        const auto group = (table - offsetof(BehaviourGroup, Behaviours)).As<BehaviourGroup>();
        BehaviourGroup::Construct(group);
        BehaviourGroup::Initialize(GPointer<AIManager>::Of(&manager));
    }
}
