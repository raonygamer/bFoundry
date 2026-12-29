#pragma once

#include <foundry/black/FirstPersonFile.hpp>
#include <foundry/black/Physics.hpp>

#include <optional>

namespace black
{
    /// Axes and translation of a weapon attachment in its parent space.
    /// @note USA 0x176DDD supplies the transform at ESP+0x20 to the particle attachment update.
    struct MuzzleTransform
    {
        Vector4 Right;    ///< Local X.
        Vector4 Up;       ///< Local Y.
        Vector4 Forward;  ///< Local Z, along the barrel.
        Vector4 Position; ///< End of the barrel.
    };

    /// An attachment in the character's current model.
    /// @note At 0x1E6757 on USA, the first transform follows Pistol_Root before the
    /// player's weapon pose is applied. The DC3 and Glock slides move independently.
    struct WeaponFrame
    {
        MuzzleTransform Local; ///< Animated attachment relative to the model.
        MuzzleTransform World; ///< Animated attachment in world coordinates.
    };

    /// A relocated RCBS attachment table in an animated model.
    /// @note USA 0x9677F selects one eight-byte record per hierarchy.
    struct SocketTable
    {
        std::int32_t Count;                     ///< Number of attachments in this hierarchy.
        GPointer<const SkeletonSocket> Sockets; ///< Resolved RCBS entries.

        /// @param index Model-specific locator selected by the rig.
        /// @return The attachment, or null for an absent or unmapped slot.
        GPointer<const SkeletonSocket> Get(std::int32_t index) const noexcept
        {
            if (!Sockets || index < 0 || index >= Count)
                return nullptr;
            return Sockets + index;
        }
    };

    /// Relocated skeleton shared by the animation palettes for this model.
    /// @note USA 0x96779 and 0x9677C follow the dictionary and the table at +0x38.
    struct AnimationSkeleton
    {
        Padding<0x38> Unknown0;             ///< Hierarchy and animation data.
        GPointer<const SocketTable> Tables; ///< One set of sockets per hierarchy.
    };

    /// Model-space bone transforms of one animated character.
    ///
    /// @note 0x17F6B5 selects one of two arrays, advancing by Count times 64
    ///       at 0x17F6C4. Character::Submit reads the current pointer at
    ///       0x1C61B7 and stores it in the character's queued skin batches.
    struct AnimationPalette
    {
        Padding<4> Unknown0;                        ///< Animation flags.
        GPointer<const AnimationSkeleton> Skeleton; ///< Loaded skeleton at USA 0x96779.
        std::int16_t Hierarchy;                     ///< Active hierarchy at USA 0x96775.
        Padding<0x14 - 0xA> UnknownA;               ///< Animation controls.
        float Cursor;                               ///< Current frame before sampling, advanced at USA 0x97CC3.
        float Sampled;                              ///< Frame last evaluated at USA 0x97EF1. May span several loops.
        float Frames;                               ///< Source clip length compared at USA 0x97E3C.
        Padding<0x50 - 0x20> Unknown20;             ///< Animation controls.
        GPointer<MuzzleTransform> Current;          ///< Current model-space matrices.
        GPointer<MuzzleTransform> First;            ///< Start of the two alternating buffers.
        Padding<0x5E - 0x58> Unknown58;             ///< Animation bookkeeping.
        std::int16_t Count;                         ///< Number of transforms in each buffer.

        /// @return The alternating animation buffer index, or no value for a detached palette.
        std::optional<std::size_t> GetBuffer() const noexcept
        {
            if (!Current || !First || Count <= 0)
                return std::nullopt;
            const auto offset = Current.GetAddress() - First.GetAddress();
            if (offset == 0)
                return 0;
            if (offset == static_cast<std::size_t>(Count) * sizeof(MuzzleTransform))
                return 1;
            return std::nullopt;
        }
    };

    /// Attachment indices used by held weapons.
    struct WeaponBones
    {
        /// The common soldier skin uses 25 transforms. These indices address Joints,
        /// not the palette itself. The corresponding palette order differs between limbs.
        static constexpr unsigned SoldierJoints = 25;
        static constexpr unsigned LeftShoulder = 8;   ///< Root of the left upper arm.
        static constexpr unsigned LeftElbow = 9;      ///< Left forearm joint.
        static constexpr unsigned LeftWrist = 10;     ///< Left hand joint.
        static constexpr unsigned RightShoulder = 12; ///< Root of the right upper arm.
        static constexpr unsigned RightElbow = 13;    ///< Right forearm joint.
        static constexpr unsigned RightWrist = 14;    ///< Right hand joint.
        static constexpr unsigned Neck = 15;          ///< Torso to head joint.
        static constexpr unsigned Head = 16;          ///< Head joint above the shoulder line.

        Padding<0x34> Unknown0; ///< Model resources.
        /// Maps the skin's joint order into AnimationPalette::Current (0x17DB6A, 0x1C61CE).
        GPointer<const std::int32_t> Joints;
        std::int32_t Weapon;                     ///< Locator zero in the character effect update at 0x176C59.
        std::array<std::int32_t, 4> Accessories; ///< Attachment indices between weapon and muzzle.
        std::int32_t Muzzle;                     ///< Negative when the model has no muzzle attachment.

        std::array<std::int32_t, 2> Trailing; ///< Last two locator indices.

        /// First-person palms in the animation palette.
        struct Wrists
        {
            unsigned Support; ///< Wrist_lft, after the left twist where present.
            unsigned Trigger; ///< Wrist_rt, before the weapon and fingers.
        };

        /// @param count Number of animation matrices.
        /// @return Both palms for the retail first-person skeletons, or nothing for a different hierarchy.
        /// @note The Magnum's cylinder precedes the arms. The belt-fed rig omits Joint_wrist_twist.
        std::optional<Wrists> FirstPersonWrists(std::int16_t count) const noexcept
        {
            if (!Joints || count < 40 || count > 47)
                return std::nullopt;
            if (count == 47 && Joints[3] == 7 && Joints[4] == 11 && Joints[13] == 17)
                return Wrists{ 17, 19 };
            if (Joints[3] != 3 || Joints[4] != 5)
                return std::nullopt;
            if (Joints[5] == 7 && Joints[23] == 8)
                return Wrists{ 7, 8 };
            if (Joints[6] == 7 && Joints[24] == 9)
                return Wrists{ 7, 9 };
            return std::nullopt;
        }
    };

    /// Requests for character animations, including weapons and hit reactions.
    ///
    /// @note 0x1E7AC9 builds request 5, 0x17F3FA reads its fields for slot +0x24 on Bones.
    struct AnimationRequest
    {
        static constexpr std::uint32_t Hit = 5;     ///< Select the hit reaction.
        static constexpr std::uint32_t Reload = 10; ///< 0x1EFD17 begins a reload.
        static constexpr std::uint32_t Fire = 11;   ///< 0x1EF5B4 selects the firing pose.
        static constexpr std::uint32_t Throw = 18;  ///< 0x1EFF4B checks the carried grenades and starts FP_*_S_104.
        static constexpr std::uint32_t Strike = 20; ///< 0x1EFF64 requests a melee swing.
        std::uint32_t Kind;                         ///< Operation in the table at 0x17F604.
        std::uint32_t Clip;                         ///< Reaction selector, 0x29 to 0x2B at 0x1E7AD1 and 0x1DFC14.
        float Strength;                             ///< Scaled hit intensity or zero (0x1E7B07).
        std::uint32_t Part;                         ///< Struck body region or weapon animation variant.
        std::uint8_t Back;                          ///< Hit direction at 0x1E7AE3 or alternate weapon clip.
        Padding<0x20 - 0x11> Unknown11;             ///< Remaining request storage.
    };

    static_assert(offsetof(AnimationRequest, Back) == 0x10 && sizeof(AnimationRequest) == 0x20);

    /// The weapon attachments of a character.
    /// @note USA 0x16B2F6 reads the player's rig at World+0x358, checks the bone at 0x16B2FF
    /// and takes the muzzle's world matrix from the frame at 0x16B30C.
    struct WeaponRig
    {
        GPointer<Character> Owner;                              ///< Character whose world basis supplies the parent transform at USA 0x17F0CD.
        Padding<0x30 - 4> Unknown4;                             ///< Before the animated sockets.
        GPointer<WeaponFrame> Weapon;                           ///< Held weapon frame at 0x176C67 with locator zero.
        std::array<GPointer<const WeaponFrame>, 4> Accessories; ///< Additional animated models.
        GPointer<const WeaponFrame> Muzzle;                     ///< Animated muzzle frame.
        std::array<GPointer<const WeaponFrame>, 2> Trailing;    ///< Final two animated frames.
        GPointer<const WeaponBones> Bones;                      ///< Model's attachment mapping.
        GPointer<AnimationPalette> Palette;                     ///< Character animation buffers used by the skinned draw.

        Padding<0xB6 - 0x58> Unknown58; ///< Clip selection and playback state.
        std::uint8_t FullDetail;        ///< Bypass distance and field-of-view masks during SelectDetail (USA 0x17DA77).

        /// @param frame Attachment currently assigned to a character model.
        /// @return Its parent and authored offset in the active skeleton, or null if detached.
        /// @note USA 0x16ED2 walks eight frames at +0x30 and their indices at +0x38 on Bones.
        ///       USA 0x967FD reads the parent directly as a palette index.
        GPointer<const SkeletonSocket> GetSocket(GPointer<const WeaponFrame> frame) const noexcept
        {
            if (!frame || !Bones || !Palette || !Palette->Skeleton || !Palette->Skeleton->Tables || Palette->Hierarchy < 0)
                return nullptr;
            const auto& table = Palette->Skeleton->Tables[Palette->Hierarchy];
            if (frame == Weapon)
                return table.Get(Bones->Weapon);
            if (frame == Muzzle)
                return table.Get(Bones->Muzzle);
            for (std::size_t i = 0; i < Accessories.size(); ++i)
                if (frame == Accessories[i])
                    return table.Get(Bones->Accessories[i]);
            for (std::size_t i = 0; i < Trailing.size(); ++i)
                if (frame == Trailing[i])
                    return table.Get(Bones->Trailing[i]);
            return nullptr;
        }

        /// Selects the set of joints BLACK will sample on the next animation step.
        /// @note USA 0x18021C passes the rig in ESI before sampling. The reduced
        ///       offscreen mask at 0x17DB1B keeps the firing arm but omits the head and legs.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<WeaponRig>>)>::Resolved SelectDetail;

        /// Updates the eight socket frames from the current local animation.
        /// @note USA 0x1DFFF4 and 0x1E675E pass the rig on the stack. 0x17F233 pops four bytes.
        FOUNDRY_API static GFunction<void(GPointer<WeaponRig>)>::Resolved UpdateAttachments;

        /// Submits a character animation request.
        /// @note (rig in ECX, request in EAX) at 0x1E765D and 0x1E7B0D, plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<WeaponRig>>, InRegister<bjit::guest::Register::EAX, GPointer<AnimationRequest>>)>::Resolved Request;
    };

    /// One of BLACK's attached particle effects.
    /// @note USA 0x16FE43 skips layers marked 1 and starts unclaimed layers at 0x16FEE8.
    /// The pool retires the effect once all layers have finished (0x176E86).
    struct AttachedEffect
    {
        std::array<std::uint32_t, 8> Layers; ///< Zero until spawned, then a layer address or 1 when finished.
        MuzzleTransform Transform;           ///< Attachment updated by 0x163FD0.
        GPointer<const char> Definition;     ///< Effect template beginning with its twelve-byte name.
        float Start;                         ///< Time of emission on the world clock.
        Padding<8> Unknown68;                ///< Unmapped playback state.
    };

    static_assert(sizeof(SocketTable) == 8 && offsetof(AnimationSkeleton, Tables) == 0x38);
    static_assert(offsetof(AnimationPalette, Skeleton) == 4 && offsetof(AnimationPalette, Hierarchy) == 8);
    static_assert(offsetof(WeaponRig, Accessories) == 0x34 && offsetof(WeaponRig, Trailing) == 0x48);
    static_assert(offsetof(WeaponBones, Accessories) == 0x3C && offsetof(WeaponBones, Trailing) == 0x50);
    static_assert(sizeof(MuzzleTransform) == 0x40 && offsetof(WeaponFrame, Local) == 0 && offsetof(WeaponFrame, World) == 0x40);
    static_assert(offsetof(AnimationPalette, Cursor) == 0x14 && offsetof(AnimationPalette, Sampled) == 0x18 && offsetof(AnimationPalette, Frames) == 0x1C);
    static_assert(offsetof(AnimationPalette, Current) == 0x50 && offsetof(AnimationPalette, First) == 0x54 && offsetof(AnimationPalette, Count) == 0x5E);
    static_assert(offsetof(WeaponRig, Owner) == 0 && offsetof(WeaponRig, FullDetail) == 0xB6);
    static_assert(offsetof(WeaponBones, Joints) == 0x34 && offsetof(WeaponRig, Palette) == 0x54);
    static_assert(offsetof(WeaponBones, Weapon) == 0x38 && offsetof(WeaponRig, Weapon) == 0x30);
    static_assert(offsetof(WeaponBones, Muzzle) == 0x4C && offsetof(WeaponRig, Muzzle) == 0x44 && offsetof(WeaponRig, Bones) == 0x50);
    static_assert(sizeof(AttachedEffect) == 0x70 && offsetof(AttachedEffect, Definition) == 0x60 && offsetof(AttachedEffect, Start) == 0x64);
}
