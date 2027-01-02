#pragma once

#include <foundry/black/DrawTexture.hpp>
#include <foundry/black/UnitProp.hpp>

namespace black
{
    struct GameCamera;

    /// One impact in world or prop space.
    /// @note USA 0x16A7F0 reads both rows. The low byte of the second row's last word
    ///       selects an atlas cell and the remaining bytes supply B, G and R at 0x16A9CB.
    struct Decal
    {
        std::array<float, 3> Center; ///< Centre of the projected quad.
        float Radius;                ///< Half width and height.
        std::array<float, 3> Normal; ///< Outward unit normal.
        std::uint32_t Tint;          ///< RGB in the upper 24 bits, cell in the low byte.
    };

    /// One ring of impacts attached to a surface.
    /// @note USA 0x1637F0 assigns a fixed slice by group. 0x16C520 tests visibility before Count.
    struct DecalGroup
    {
        std::uint16_t Count;            ///< Occupied prefix.
        std::uint16_t Next;             ///< Next write position.
        std::uint16_t First;            ///< Offset in marks from the start of the pool.
        std::uint16_t Capacity;         ///< Entries reserved for this group.
        GPointer<const UnitProp> Owner; ///< Only dereferenced for prop groups.
        std::uint8_t Component;         ///< Index on a compound prop.
        std::uint8_t Visible;           ///< Active in this view.
        Padding<2> UnknownE;            ///< Trailing flags.
    };

    /// USA 0x1EEA49 selects the scene's impact list at +0x33030.
    struct DecalList
    {
        /// The allocator calls at USA 0x163BD7, 0x163B7D and 0x163ACE partition the pool.
        static constexpr std::size_t WorldCount = 8;
        static constexpr std::size_t PropCount = 12;                                                ///< Ordinary moving props.
        static constexpr std::size_t PartCount = 8;                                                 ///< Components on compound props.
        static constexpr std::size_t GroupCount = WorldCount + PropCount + PartCount;               ///< Total live attachment slots.
        static constexpr std::size_t Capacity = WorldCount * 256 + PropCount * 96 + PartCount * 32; ///< Total ring storage.

        std::array<DecalGroup, GroupCount> Groups; ///< World, props and individual components in order.
        std::array<Decal, Capacity> Marks;         ///< Records indexed by DecalGroup::First.

        /// USA 0x164850 looks up the atlas, returns true in AL and uses a plain ret.
        FOUNDRY_API static GFunction<bool()>::Resolved Initialize;
        /// Name passed at 0x1648A6.
        FOUNDRY_API static GPointer<const char>::Resolved TextureName;
        /// Installed by USA 0x1648B2, released at 0x156980.
        FOUNDRY_API static GPointer<GPointer<const DrawTexture>>::Resolved Atlas;
        /// USA 0x15AC90 reads the current camera in EDI and returns at 0x15ADE0.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<const GameCamera>>)>::Resolved Begin;
        /// USA 0x1EEA54 and 0x16C561 pass the same list in EDI to each pass. All three return with a plain ret.
        using Submit = GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<const DecalList>>)>;
        FOUNDRY_API static Submit::Resolved World; ///< USA 0x16C510 iterates the first eight groups.
        FOUNDRY_API static Submit::Resolved Props; ///< USA 0x16C4C0 visits twelve rigid attachments.
        FOUNDRY_API static Submit::Resolved Parts; ///< USA 0x16C440 selects each component pose.
    };

    static_assert(sizeof(Decal) == 32 && offsetof(Decal, Radius) == 12 && offsetof(Decal, Normal) == 16 && offsetof(Decal, Tint) == 28);
    static_assert(sizeof(DecalGroup) == 16 && offsetof(DecalGroup, First) == 4 && offsetof(DecalGroup, Owner) == 8 && offsetof(DecalGroup, Visible) == 13);
    static_assert(offsetof(DecalList, Marks) == 0x1C0 && sizeof(DecalList) == 0x1B1C0);
}
