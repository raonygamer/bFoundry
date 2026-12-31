#include <foundry/fixes/detail/UnitNavigation.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/AI.hpp>
#include <foundry/fixes/detail/UnitStorage.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace foundry::fixes::detail
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::AIManager;
        using black::LevelArena;
        using black::NavigationBank;
        using black::NavigationGraph;
        using black::NavigationNode;
        using black::NavigationRequest;

        constexpr float Radius = 4.f;               ///< Search radius passed at 0x18EBEC.
        constexpr float Height = .8f;               ///< Vertical offset from the vector at 0x2AD390.
        constexpr std::uint32_t SolverNodes = 2500; ///< Node arrays allocated at 0x1A9053.

        /// The two reads of the selected bank in 0x1AF430's endpoint search.
        /// EDI at the first site and ESI at the second identify its workspace.
        constexpr game::CodeSite Nearby = { 0x0018EA91, "8B 4D 0C 53 8B 5D 10 57 8B 78 04 8B 40 0C 53 51 56" };
        /// Resolves an index from the spatial search against the same bank.
        constexpr game::CodeSite Resolve = { 0x001AF462, "8B 56 20 8B 44 96 24 55 8B 69 04 3B 45 0C 57 72" };
        /// 0x1AF5CD passes the region table in EDX. Its callee reads conditional
        /// edges from EDI while testing connectivity for the actor's type.
        constexpr game::CodeSite Regions = { 0x001AF5CC, "52 E8 ? ? ? ? 84 C0 75 12 C7 47 08 0A 00 00 00" };
        /// Selects conditional edges for the region test.
        constexpr game::CodeSite Links = { 0x000B3F00, "B8 01 00 00 00 33 D2 E8 ? ? ? ? 8B 4F 70 89 54 24 18" };
        /// EDI still holds the request when the path and both callbacks receive
        /// the solver graph. 0x187D39 continues with the graph stored in the path.
        constexpr game::CodeSite Path = { 0x001AF5F6, "89 42 04 8B 16 8B CE FF 52 3C 8B 4E 64" };
        /// Stores the distance estimate callback on the chosen graph.
        constexpr game::CodeSite Estimate = { 0x001AF603, "89 41 58 8B 16 8B CE FF 52 20 8B 4E 64" };
        /// Stores the edge cost callback on the chosen graph.
        constexpr game::CodeSite Cost = { 0x001AF610, "0F 57 C0 89 41 54 C7 05 ? ? ? ? 00 00 00 00" };

        /// @param arena Geometry retained through teardown.
        /// @param pointer Borrowed graph data.
        /// @param bytes Required extent.
        /// @return True for a complete range in the unit's live allocation.
        bool Within(const LevelArena& arena, GPointer<const void> pointer, std::uint64_t bytes) noexcept
        {
            return pointer && pointer.GetAddress() >= arena.Base.GetAddress() &&
                   std::uint64_t(pointer.GetAddress()) + bytes <= arena.Top.GetAddress();
        }

        /// @param graph Character graph supplying candidate nodes.
        /// @param request Both endpoints of the queued movement.
        /// @return Squared distance to the worse of the two nearest nodes.
        float Distance(const NavigationGraph& graph, const NavigationRequest& request) noexcept
        {
            const auto squared = [](const auto& node, const auto& point)
            {
                const float x = node[0] - point[0];
                const float y = node[1] - (point[1] + Height);
                const float z = node[2] - point[2];
                return x * x + y * y + z * z;
            };
            float start = std::numeric_limits<float>::infinity();
            float goal = start;
            for (std::uint32_t i = 0; i < graph.Count; ++i)
            {
                const auto& node = graph.Nodes[i];
                if (node.Index == UINT32_MAX)
                    continue;
                start = std::min(start, squared(node.Position, request.Start));
                goal = std::min(goal, squared(node.Position, request.Goal));
            }
            return std::max(start, goal);
        }

        /// @param graph Graph used for the first endpoint.
        /// @param node Result from the title's nearest-node search.
        /// @return Whether the solver can use this result in the same graph.
        bool Contains(const NavigationGraph& graph, GPointer<const NavigationNode> node) noexcept
        {
            if (node < graph.Nodes)
                return false;
            const auto distance = node.GetAddress() - graph.Nodes.GetAddress();
            return distance % sizeof(NavigationNode) == 0 && distance / sizeof(NavigationNode) < graph.Count;
        }
    }

    bool UnitNavigation::Capture(bjit::guest::Machine& machine, const AIManager& manager, const LevelArena& arena, std::uint32_t capacity)
    {
        const auto bank = manager.Selected;
        if (!bank || !manager.Links || (owner && owner.Get() != &manager) || !UnitStorage::Size(arena) || !bank->Selected ||
            !bank->Count || bank->Count > SolverNodes || !Within(arena, bank->Graph, sizeof(NavigationGraph)) ||
            !Within(arena, bank->Grid, 4) || !Within(arena, bank->Regions, bank->Count) ||
            !Within(arena, bank->Reachable, sizeof(black::NavigationRegions::Scratch)))
            return false;
        const auto& graph = *bank->Graph;
        if (bank->Count != graph.Count || !Within(arena, graph.Nodes, graph.Count * sizeof(NavigationNode)))
            return false;
        // A link referencing the adjacent unit might outlive that unit's bank.
        // Keep only complete sets whose edge bindings belong to this graph.
        const auto& links = *manager.Links;
        for (std::size_t i = 0; i < links.Counts.size(); ++i)
        {
            const auto entries = links.Counts[i];
            if (!entries)
                continue;
            const auto list = links.Lists[i];
            if (!Within(arena, list, sizeof(*list)) || entries != list->Count ||
                !Within(arena, list->Rules, std::uint64_t(entries) * 0x60) ||
                !Within(arena, list->Edges, std::uint64_t(entries) * sizeof(*list->Edges)))
                return false;
            for (std::uint32_t j = 0; j < entries; ++j)
            {
                const auto edge = list->Edges[j];
                if (!Within(arena, edge, sizeof(*edge)) || edge->Graph != bank->Graph)
                    return false;
            }
        }
        if (count >= capacity || capacity > UINT32_MAX / sizeof(Saved) ||
            (!storage && !storage.ReserveSparse(machine, capacity * sizeof(Saved))) ||
            !storage.Commit(count * sizeof(Saved), sizeof(Saved)))
            return false;
        const auto next = GPointer<Saved>(storage.GetAddress()) + count;
        auto& saved = *std::construct_at(next.Get());
        saved.Bank = *bank;
        saved.Regions.Graph = bank->Graph;
        saved.Regions.Regions = bank->Regions;
        saved.Regions.Reachable = bank->Reachable;
        saved.Regions.Parameters = bank->Parameters;
        saved.Links.Counts = links.Counts;
        for (std::size_t i = 0; i < links.Counts.size(); ++i)
            if (links.Counts[i])
                saved.Links.Lists[i] = links.Lists[i];

        saved.Minimum.fill(std::numeric_limits<float>::infinity());
        saved.Maximum.fill(-std::numeric_limits<float>::infinity());
        for (std::uint32_t i = 0; i < graph.Count; ++i)
        {
            const auto& node = graph.Nodes[i];
            if (node.Index == UINT32_MAX)
                continue;
            for (std::size_t j = 0; j < node.Position.size(); ++j)
            {
                const float value = node.Position[j] - (j == 1 ? Height : 0.f);
                saved.Minimum[j] = std::min(saved.Minimum[j], value - Radius);
                saved.Maximum[j] = std::max(saved.Maximum[j], value + Radius);
            }
        }
        owner = GPointer<const AIManager>::Of(&manager);
        ++count;
        return true;
    }

    bool UnitNavigation::Matches(GPointer<NavigationRequest> request) const noexcept
    {
        return selected && pending && request == pending && owner && owner->Request == pending &&
               (request->State == NavigationRequest::StartSearch ||
                (request->State == NavigationRequest::GoalSearch && Contains(*selected->Bank.Graph, request->From)));
    }

    GPointer<NavigationBank> UnitNavigation::Select(const AIManager& manager) noexcept
    {
        const auto request = manager.Request;
        if (owner.Get() != &manager || !request)
            return {};
        if (request->State == NavigationRequest::StartSearch)
        {
            selected = nullptr;
            pending = nullptr;
            const auto active = manager.Selected;
            if (!active || !active->Graph || !active->Graph->Nodes || active->Count != active->Graph->Count || active->Count > SolverNodes)
                return {};
            const GPointer<Saved> base(storage.GetAddress());
            float best = std::numeric_limits<float>::infinity();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto& saved = base[i];
                const auto inside = [&](const auto& point)
                {
                    for (std::size_t axis = 0; axis < saved.Minimum.size(); ++axis)
                        if (!(point[axis] >= saved.Minimum[axis] && point[axis] <= saved.Maximum[axis]))
                            return false;
                    return true;
                };
                if (!inside(request->Start) || !inside(request->Goal))
                    continue;
                const auto distance = Distance(*saved.Bank.Graph, *request);
                if (distance <= Radius * Radius && distance < best)
                {
                    best = distance;
                    selected = base + i;
                }
            }
            // Keep the current bank whenever it covers the same search. No
            // extra graph scan is needed for movements outside earlier units.
            if (!selected || Distance(*active->Graph, *request) <= Radius * Radius)
            {
                selected = nullptr;
                return {};
            }
            pending = request;
        }
        return Matches(request) ? GPointer<NavigationBank>::Of(&selected->Bank) : nullptr;
    }

    void UnitNavigation::Stop() noexcept
    {
        selected = nullptr;
        pending = nullptr;
        owner = nullptr;
        count = 0;
        storage.Reset();
    }

    std::shared_ptr<UnitNavigation> UnitNavigation::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { Nearby, Resolve, Regions, Links, Path, Estimate, Cost };
        if (!AIManager::Current || !game::Present(game::CodeSearch(*GetRunner().Machine), "unit navigation", Sites))
            return {};
        auto state = std::make_shared<UnitNavigation>();
        hooks.HookInstruction(Nearby.Address, [state](InstructionContext& cpu)
        {
            if (const auto manager = state->owner; manager && manager.Get() == AIManager::Get() &&
                                                   cpu.GetRegister(Register::EDI) == GPointer<const void>::Of(&manager->Nearest).GetAddress() &&
                                                   cpu.GetRegister(Register::EAX) == manager->Selected.GetAddress())
            {
                if (const auto bank = state->Select(*manager))
                    cpu.GetRegister(Register::EAX) = bank.GetAddress();
            }
        });
        hooks.HookInstruction(Resolve.Address, [state](InstructionContext& cpu)
        {
            if (const auto manager = state->owner; manager && state->Matches(manager->Request) &&
                                                   cpu.GetRegister(Register::ESI) == GPointer<const void>::Of(&manager->Nearest).GetAddress() &&
                                                   cpu.GetRegister(Register::ECX) == manager->Selected.GetAddress())
                cpu.GetRegister(Register::ECX) = GPointer<NavigationBank>::Of(&state->selected->Bank).GetAddress();
        });
        hooks.HookInstruction(Regions.Address, [state](InstructionContext& cpu)
        {
            if (state->Matches(GPointer<NavigationRequest>(cpu.GetRegister(Register::EDI))) &&
                Contains(*state->selected->Bank.Graph, state->pending->To))
                cpu.GetRegister(Register::EDX) = GPointer<black::NavigationRegions>::Of(&state->selected->Regions).GetAddress();
        });
        hooks.HookInstruction(Links.Address, [state](InstructionContext& cpu)
        {
            if (state->selected && cpu.GetRegister(Register::EBP) == GPointer<black::NavigationRegions>::Of(&state->selected->Regions).GetAddress())
                cpu.GetRegister(Register::EDI) = GPointer<black::NavigationLinks>::Of(&state->selected->Links).GetAddress();
        });

        const auto bind = [&hooks, state](const game::CodeSite& site, Register target)
        {
            hooks.HookInstruction(site.Address, [state, target](InstructionContext& cpu)
            {
                if (state->Matches(GPointer<NavigationRequest>(cpu.GetRegister(Register::EDI))) &&
                    Contains(*state->selected->Bank.Graph, state->pending->To))
                    cpu.GetRegister(target) = state->selected->Bank.Graph.GetAddress();
            });
        };
        bind(Path, Register::EAX);
        bind(Estimate, Register::ECX);
        bind(Cost, Register::ECX);
        return state;
    }
}
