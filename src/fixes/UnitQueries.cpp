#include <foundry/fixes/UnitResidency.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/SceneEffects.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::UnitEffects;
        using black::UnitSlot;
        using black::World;
        using game::CodeSite;

        /// Each pair designates a completed traversal and its per-unit body. The regular
        /// slots are visited first, including their active checks and any short-circuit hit.
        constexpr CodeSite TraceEnd = { 0x001DB11F, "F6 C1 6F 74 69 8D 54 24 20 52 68 ? ? ? ? 8B C2" };
        /// Checks activity and masks for the unit whose resident number is at EBX.
        constexpr CodeSite TraceUnit = { 0x001DB0C2, "8A 43 30 84 C0 74 3F 8A 45 14 84 C0 8D 44 24 20 74 16" };
        /// Resumes visibility testing against non-terrain objects after both banks.
        constexpr CodeSite VisibilityEnd = { 0x001D6EBB, "F6 C3 6F 74 18 8D 54 24 10 52 68 ? ? ? ?" };
        /// Checks the active flag and visibility mask for the slot in ESI.
        constexpr CodeSite VisibilityUnit = { 0x001D6E65, "8A 46 38 84 C0 74 3B 8A 45 14 84 C0 74 19 8B D3" };
        /// Returns the accumulated result when the sweep runs out of meshes.
        constexpr CodeSite SweepEnd = { 0x001BEAB0, "8A 44 24 13 5D 5B 5F 5E 83 C4 24 C2 14 00" };
        /// Starts a sweep at the slot's first mesh in EBX.
        constexpr CodeSite SweepUnit = { 0x001BE970, "8A 83 38 F9 FF FF 84 C0 0F 84 ? ? ? ? 8B 44 24 44 33 ED" };
        /// Continues the overlap test with the caller's shape after both mesh lists.
        constexpr CodeSite OverlapEnd = { 0x001CDCCB, "8B 5D 08 8B 75 0C 8B 43 58 8D 94 24 A0 00 00 00 52 51" };
        /// Starts the overlap queries at the first mesh in ESI.
        constexpr CodeSite OverlapUnit = { 0x001CDBF0, "8A 86 38 F9 FF FF 84 C0 0F 84 ? ? ? ? 8B 45 10" };
        /// Checks the remaining classes of hits after the terrain segment tests.
        constexpr CodeSite SegmentEnd = { 0x001D3C0A, "8B 4D 08 F6 C1 6F 74 77 8A 44 24 1B 84 C0 74 08" };
        /// Reads the selected slot's collision tree for the segment test.
        constexpr CodeSite SegmentUnit = { 0x001D3B9B, "8B 48 0C 8B 79 08 8D 94 24 C0 00 00 00 52" };
        /// Examines the nearest terrain hit after the ray has visited both banks.
        constexpr CodeSite RayEnd = { 0x001D8F1A, "8A 44 24 17 84 C0 74 63 0F 28 4C 24 20 0F 28 16" };
        /// Reads the selected slot's collision tree for the ray test.
        constexpr CodeSite RayUnit = { 0x001D8E34, "8B 48 0C 8B 79 08 8D 94 24 E0 00 00 00 52" };
        /// Returns whether a surface colour was found.
        constexpr CodeSite ColourEnd = { 0x001D6882, "8A 44 24 0F 5F 5E 5B 8B E5 5D C2 10 00" };
        /// Tests the selected slot's readiness before accessing its colour samples.
        constexpr CodeSite ColourUnit = { 0x001D6491, "83 38 1C 0F 85 ? ? ? ? 8B 40 0C 8B 70 0C 85 F6" };
        /// Returns whether a lighting sample was found.
        constexpr CodeSite LightEnd = { 0x001D6C22, "8A 44 24 1B 5F 5E 5B 8B E5 5D C2 08 00" };
        /// Tests the selected slot's readiness before accessing its lighting samples.
        constexpr CodeSite LightUnit = { 0x001D68DE, "83 38 1C 0F 85 ? ? ? ? 8B 50 0C 8B 72 0C 85 F6" };
        /// Resumes the late world pass after submitting grass in both banks.
        constexpr CodeSite GrassEnd = { 0x001EEA35, "8B 35 ? ? ? ? 8B 15 ? ? ? ? 8B BA 90 D5 00 00" };
        /// Tests the slot and its grass definition before submitting the patches.
        constexpr CodeSite GrassUnit = { 0x001EEA14, "8A 48 38 84 C9 74 14 8B 88 B8 06 00 00 85 C9 74 0A 05 70 02 00 00" };
        /// Starts the particle simulation for one list of placed effects.
        constexpr CodeSite EffectUnit = { 0x00177F33, "8B 19 85 DB 0F 84 ? ? ? ? 8A 41 04 84 C0 0F 86 ? ? ? ?" };
        /// Steps to the next entry and saves both the cursor and remaining count.
        constexpr CodeSite EffectStep = { 0x0017808C, "8B 44 24 1C 83 C1 08 48 89 4C 24 18 89 44 24 1C 0F 85 ? ? ? ?" };
        /// Leaves the simulation after all lists have advanced.
        constexpr CodeSite EffectEnd = { 0x001780A2, "5F 5E 5B 8B E5 5D C3" };
        /// Compares distances to placements in the next list before extinguishing one.
        constexpr CodeSite NearestUnit = { 0x00163DC0, "8B 02 85 C0 74 56 8A 4A 04 84 C9 76 4F 8B 5D 08" };
        /// Checks the nearest placement in ESI after exhausting the two regular lists.
        constexpr CodeSite NearestEnd = { 0x00163E22, "85 F6 74 15 8B 86 10 01 00 00 85 C0 74 0B" };

        /// Simulation locals at ESP after a placement list finishes.
        struct EffectFrame
        {
            Padding<0x18> Unknown0;             ///< Saved registers and simulation time.
            GPointer<const UnitEffects> Cursor; ///< Reloaded into ECX at 0x178088.
            std::uint32_t Remaining;            ///< Countdown at 0x17808C.
        };

        /// Frames at ESP when each pointer-based loop falls through.
        struct TraceFrame
        {
            Padding<0x18> Unknown0;  ///< Trace flags and temporary hit.
            std::uint32_t Remaining; ///< Countdown at 0x1DB119.
        };

        /// Saved visibility traversal state at ESP on leaving both regular banks.
        struct VisibilityFrame
        {
            Padding<0xC> Unknown0; ///< Saved registers.
            std::uint32_t Index;   ///< Ascending counter at 0x1D6EB5.
        };

        /// Common stack fields of the sweep and overlap queries at the outer loop boundary.
        struct MeshFrame
        {
            Padding<0x1C> Unknown0;                 ///< Working data for one mesh.
            GPointer<const black::UnitMesh> Meshes; ///< Restored by the inner loop.
            std::uint32_t Counter;                  ///< Countdown at 0x1BEAA6 or ascending index at 0x1CDCBD.
        };

        /// The loop saves its colour index at ESP+30 while EBX holds colour channels.
        struct ColourLocals
        {
            Padding<0x30> Unknown0; ///< Working colour and position.
            std::uint32_t Index;    ///< Restored at 0x1D6868.
        };

        /// Frame at EBP for the four arguments of the per-unit colour lookup.
        struct ColourFrame
        {
            Padding<0x14> Unknown0; ///< Saved registers and first three arguments.
            std::int32_t Unit;      ///< Specific unit requested at 0x1D6430 or negative for all.
        };

        /// @return Additional, already active scenery on the title thread.
        std::span<const UnitSlot> Retained() noexcept
        {
            const auto* world = World::Get();
            return world ? UnitResidency::GetRetained(*world) : std::span<const UnitSlot>();
        }

        /// Checks the cursor for the regular banks. No work is repeated when the additional
        /// pass itself finishes, or when the caller's mask omitted terrain entirely.
        ///
        /// @param cursor Current guest address.
        /// @param field Offset visited within each slot.
        /// @return Whether the cursor reached the end of the world's own pair.
        bool Finished(bjit::guest::Address cursor, std::size_t field) noexcept
        {
            const auto* world = World::Get();
            const auto end = GPointer<const UnitSlot>::Of(world->Slots.data()) + world->Slots.size();
            return cursor == end.GetAddress() + field;
        }

        /// Both mesh traversals use the same frame slots but opposite counting directions.
        ///
        /// @param context State on leaving the outer bank loop.
        /// @param sweep Whether the query decrements a count in EBX's traversal.
        void ContinueMeshes(InstructionContext& context, bool sweep)
        {
            const auto retained = Retained();
            auto& cursor = context.GetRegister(sweep ? Register::EBX : Register::ESI);
            if (retained.empty() || !Finished(cursor, offsetof(UnitSlot, Meshes)))
            {
                return;
            }
            const GPointer<MeshFrame> frame(context.GetRegister(Register::ESP));
            frame->Meshes = GPointer<const black::UnitMesh>::Of(retained.front().Meshes.data());
            cursor = frame->Meshes.GetAddress();
            const auto count = static_cast<std::uint32_t>(retained.size());
            // The ascending loop increments a signed index and stops at two. Its address
            // comes directly from the cursor, independently of the starting index.
            frame->Counter = sweep ? count : 2u - count;
            context.ContinueAt(sweep ? SweepUnit.Address : OverlapUnit.Address);
        }

        /// The indexed loops already advance their counter through the frame. Enter with
        /// EAX pointing to the next slot, bypassing the native two-slot address calculation.
        ///
        /// @param context State after incrementing the loop counter.
        /// @param target First instruction that reads the chosen slot.
        void ContinueIndexed(InstructionContext& context, const CodeSite& target)
        {
            const auto retained = Retained();
            const auto index = context.GetRegister(Register::EAX) - 2u;
            if (index < retained.size())
            {
                context.GetRegister(Register::EAX) = GPointer<const UnitSlot>::Of(&retained[index]).GetAddress();
                context.ContinueAt(target.Address);
            }
        }

        /// Continue the late world pass only for earlier units that contain grass.
        ///
        /// @param context Registers after the two regular submissions.
        /// @note USA 0x1EEA2F increments EBX once per slot. Jump past the signed byte
        ///       address calculation with EAX pointing at the selected descriptor. The
        ///       original renderer culls each patch and updates its wind at 0x1764B0.
        void ContinueGrass(InstructionContext& context)
        {
            const auto retained = Retained();
            auto& cursor = context.GetRegister(Register::EBX);
            for (auto i = cursor - 2u; i < retained.size(); ++i)
            {
                const auto& slot = retained[i];
                if (slot.Grass.Definition)
                {
                    cursor = i + 2u;
                    context.GetRegister(Register::EAX) = GPointer<const UnitSlot>::Of(&slot).GetAddress();
                    context.ContinueAt(GrassUnit.Address);
                    return;
                }
            }
        }

        /// Continue only after visiting the current scene's regular pair. The distance
        /// search keeps its best match in ESI and XMM2 throughout both traversals.
        ///
        /// @param context Registers at the end of the native loop.
        /// @param simulate Advance the simulation or search for the closest placement.
        void ContinueEffects(InstructionContext& context, bool simulate)
        {
            const auto* world = World::Get();
            const auto system = *black::SceneEffects::Current;
            auto& cursor = context.GetRegister(simulate ? Register::ECX : Register::EDX);
            if (!world || !system || cursor != (GPointer<UnitEffects>::Of(system->Units.data()) + system->Units.size()).GetAddress())
            {
                return;
            }
            const auto retained = UnitResidency::GetRetainedEffects(*world);
            if (retained.empty())
            {
                return;
            }
            const auto start = GPointer<const UnitEffects>::Of(retained.data());
            const auto count = static_cast<std::uint32_t>(retained.size());
            cursor = start.GetAddress();
            if (simulate)
            {
                const GPointer<EffectFrame> frame(context.GetRegister(Register::ESP));
                frame->Cursor = start;
                frame->Remaining = count;
                context.ContinueAt(EffectUnit.Address);
            }
            else
            {
                context.GetRegister(Register::EDI) = count;
                context.ContinueAt(NearestUnit.Address);
            }
        }

        /// @param context End of the regular colour query, with the bank number in EBX.
        void ContinueColour(InstructionContext& context)
        {
            const auto retained = Retained();
            auto& cursor = context.GetRegister(Register::EBX);
            const auto index = cursor - 2u;
            if (index >= retained.size())
            {
                return;
            }
            const GPointer<ColourFrame> frame(context.GetRegister(Register::EBP));
            for (auto i = index; i < retained.size(); ++i)
            {
                const auto& slot = retained[i];
                if (frame->Unit < 0 || frame->Unit == slot.Resident)
                {
                    cursor = i + 2u;
                    const GPointer<ColourLocals> locals(context.GetRegister(Register::ESP));
                    locals->Index = cursor;
                    context.GetRegister(Register::EAX) = GPointer<const UnitSlot>::Of(&slot).GetAddress();
                    context.ContinueAt(ColourUnit.Address);
                    return;
                }
            }
        }
    }

    bool UnitResidency::InstallEffects(HookGroup& hooks)
    {
        constexpr std::array Sites = { EffectUnit, EffectStep, EffectEnd, NearestUnit, NearestEnd };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "retained particle effects", Sites))
        {
            return false;
        }
        hooks.HookInstruction(EffectEnd.Address, [](InstructionContext& context)
        {
            ContinueEffects(context, true);
        });
        hooks.HookInstruction(NearestEnd.Address, [](InstructionContext& context)
        {
            ContinueEffects(context, false);
        });
        return true;
    }

    bool UnitResidency::InstallQueries(HookGroup& hooks)
    {
        constexpr std::array Sites = { TraceEnd, TraceUnit, VisibilityEnd, VisibilityUnit, SweepEnd, SweepUnit, OverlapEnd, OverlapUnit, SegmentEnd, SegmentUnit, RayEnd, RayUnit, ColourEnd, ColourUnit, LightEnd, LightUnit };
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "retained unit queries", Sites))
        {
            return false;
        }
        hooks.HookInstruction(TraceEnd.Address, [](InstructionContext& context)
        {
            const auto retained = Retained();
            auto& cursor = context.GetRegister(Register::EBX);
            if (!retained.empty() && Finished(cursor, offsetof(UnitSlot, Resident)))
            {
                const GPointer<TraceFrame> frame(context.GetRegister(Register::ESP));
                frame->Remaining = static_cast<std::uint32_t>(retained.size());
                cursor = GPointer<const std::int32_t>::Of(&retained.front().Resident).GetAddress();
                context.ContinueAt(TraceUnit.Address);
            }
        });
        hooks.HookInstruction(VisibilityEnd.Address, [](InstructionContext& context)
        {
            const auto retained = Retained();
            auto& cursor = context.GetRegister(Register::ESI);
            if (!retained.empty() && Finished(cursor, 0))
            {
                const GPointer<VisibilityFrame> frame(context.GetRegister(Register::ESP));
                frame->Index = 2u - static_cast<std::uint32_t>(retained.size());
                cursor = GPointer<const UnitSlot>::Of(retained.data()).GetAddress();
                context.ContinueAt(VisibilityUnit.Address);
            }
        });
        hooks.HookInstruction(SweepEnd.Address, [](InstructionContext& context)
        {
            ContinueMeshes(context, true);
        });
        hooks.HookInstruction(OverlapEnd.Address, [](InstructionContext& context)
        {
            ContinueMeshes(context, false);
        });
        hooks.HookInstruction(SegmentEnd.Address, [](InstructionContext& context)
        {
            ContinueIndexed(context, SegmentUnit);
        });
        hooks.HookInstruction(RayEnd.Address, [](InstructionContext& context)
        {
            ContinueIndexed(context, RayUnit);
        });
        hooks.HookInstruction(ColourEnd.Address, &ContinueColour);
        hooks.HookInstruction(LightEnd.Address, [](InstructionContext& context)
        {
            ContinueIndexed(context, LightUnit);
        });
        constexpr std::array GrassSites = { GrassEnd, GrassUnit };
        if (game::Present(game::CodeSearch(*GetRunner().Machine), "retained grass", GrassSites))
        {
            hooks.HookInstruction(GrassEnd.Address, &ContinueGrass);
        }
        return true;
    }
}
