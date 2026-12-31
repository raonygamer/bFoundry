#pragma once

#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// The graph and working data of a queued character movement in the USA release.

namespace black
{
    using foundry::GPointer;
    using foundry::Padding;

    struct AIBrain;

    /// One waypoint. The lookup at 0x1AF47A steps 20 bytes and rejects index -1.
    struct NavigationNode
    {
        std::uint32_t Index;           ///< Index of this point, or UINT32_MAX.
        std::array<float, 3> Position; ///< World position tested at 0x1AF3DE.
        Padding<4> Unknown10;          ///< Remaining node data.
    };

    /// The live graph used by 0x18EAAA and by the path solver at 0x18426C.
    struct NavigationGraph
    {
        Padding<0xC> Unknown0;                ///< Graph header.
        std::uint32_t Count;                  ///< Node count at 0x1AF46D.
        Padding<8> Unknown10;                 ///< Remaining counts.
        GPointer<const NavigationNode> Nodes; ///< Base of the waypoint table at 0x1AF477.
        Padding<0x54 - 0x1C> Unknown1C;       ///< Edges and adjacency lists.
        GPointer<void> Cost;                  ///< Search callback selected at 0x1AF613.
        GPointer<void> Estimate;              ///< Search callback selected at 0x1AF603.
    };

    /// One of the regular navigation banks, selected by 0x1B3C40.
    struct NavigationBank
    {
        Padding<4> Unknown0;                     ///< First graph slot.
        GPointer<NavigationGraph> Graph;         ///< Character graph at 0x18EA99.
        Padding<4> Unknown8;                     ///< First index slot.
        GPointer<void> Grid;                     ///< Spatial index matching Graph at 0x18EA9C.
        Padding<4> Unknown10;                    ///< Other region data.
        GPointer<const std::uint8_t> Regions;    ///< Region of each node (0x1ABE00).
        Padding<4> Unknown18;                    ///< Other region data.
        GPointer<const std::uint64_t> Reachable; ///< Region masks at 0x1ABDFD.
        Padding<4> Unknown20;                    ///< Other region data.
        GPointer<void> Parameters;               ///< Fourth field of the connectivity test (0x1ABDFA).
        std::uint32_t Count;                     ///< Number of per-node records at 0x196F69.
        GPointer<void> Records;                  ///< Node records at 0x196FB2.
        GPointer<void> Source;                   ///< Unit resource detached at 0x1B3C49.
        std::uint8_t Bank;                       ///< Streaming slot.
        std::uint8_t Loaded;                     ///< Graph loaded (0x1B3D2A).
        std::uint8_t Active;                     ///< Unit in use (0x1B3D34).
        std::uint8_t Selected;                   ///< Installed by 0x1970A8.
    };

    /// Region lookup passed to 0xB3ED0. The connectivity check temporarily
    /// replaces Reachable with Scratch and restores it at 0xB4033.
    struct NavigationRegions
    {
        GPointer<NavigationGraph> Graph;         ///< Installed at 0x1ABE03.
        GPointer<const std::uint8_t> Regions;    ///< Region index for a node.
        GPointer<const std::uint64_t> Reachable; ///< Region connectivity before applying conditional links.
        GPointer<void> Parameters;               ///< Copied at 0x1ABE15.
        std::array<std::uint64_t, 64> Scratch;   ///< 128 words copied at 0xB3EEC.
    };

    /// A conditional edge, bound to its graph at 0xB4380.
    struct NavigationEdge
    {
        std::uint32_t Index;             ///< Index into the graph's directed edges (0xB3F90).
        GPointer<NavigationGraph> Graph; ///< Owner of the endpoints (0xB3F7E).
    };

    /// One unit's edge permissions, applied only to the matching actor types.
    struct NavigationModifiers
    {
        std::uint32_t Count;                            ///< Number of assigned edges (0xB44BC).
        GPointer<void> Rules;                           ///< Permission records, 0x60 bytes each (0xB3FFA).
        GPointer<GPointer<const NavigationEdge>> Edges; ///< Conditional edges (0xB3F78).
    };

    /// The two conditional edge lists consulted by 0xB3F0C through 0xB3FFD.
    struct NavigationLinks
    {
        Padding<0x70> Unknown0;                                   ///< Other navigation services.
        std::array<std::uint32_t, 2> Counts;                      ///< Number of edges in each list.
        std::array<GPointer<const NavigationModifiers>, 2> Lists; ///< Unit-owned modifiers assigned by 0xB4460.
    };

    /// Movement queued at 0x18F05E. Only the head advances its endpoint searches.
    struct NavigationRequest
    {
        static constexpr std::uint32_t StartSearch = 3; ///< 0x1AF768 looks up Start.
        static constexpr std::uint32_t GoalSearch = 4;  ///< 0x1AF68A looks up Goal.

        GPointer<AIBrain> Brain;             ///< Owner at 0x1AF5AD.
        GPointer<NavigationRequest> Next;    ///< Queue link (0x187DB9).
        std::uint32_t State;                 ///< Phase dispatched by 0x1AF7EC.
        std::uint32_t Error;                 ///< Failure reason or zero.
        std::array<float, 4> Start;          ///< Character position copied at 0x18EFAC.
        std::array<float, 4> Goal;           ///< Requested location copied at 0x18EFB6.
        GPointer<const NavigationNode> From; ///< Start node at 0x1AF673.
        GPointer<const NavigationNode> To;   ///< Goal node at 0x1AF5A8.
    };

    static_assert(sizeof(NavigationNode) == 0x14 && offsetof(NavigationNode, Position) == 4);
    static_assert(offsetof(NavigationGraph, Count) == 0xC && offsetof(NavigationGraph, Nodes) == 0x18 && offsetof(NavigationGraph, Cost) == 0x54);
    static_assert(sizeof(NavigationBank) == 0x38 && offsetof(NavigationBank, Grid) == 0xC && offsetof(NavigationBank, Regions) == 0x14);
    static_assert(offsetof(NavigationBank, Reachable) == 0x1C && offsetof(NavigationBank, Count) == 0x28 && offsetof(NavigationBank, Bank) == 0x34);
    static_assert(offsetof(NavigationLinks, Counts) == 0x70 && offsetof(NavigationLinks, Lists) == 0x78);
    static_assert(offsetof(NavigationRegions, Scratch) == 0x10 && sizeof(NavigationRegions) == 0x210);
    static_assert(sizeof(NavigationEdge) == 8 && sizeof(NavigationModifiers) == 12);
    static_assert(offsetof(NavigationRequest, State) == 8 && offsetof(NavigationRequest, Start) == 0x10 && offsetof(NavigationRequest, From) == 0x30);
}
