#pragma once

#include <foundry/black/Display.hpp>
#include <foundry/black/Physics.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// The health and weapon panels of BLACK's player HUD (USA default.xbe).

namespace black
{
    /// A turn shared by HUD items, and the texture they draw.
    struct HUDMaterial
    {
        Vector2 Pivot;          ///< Centre of the turn in screen pixels (0xD8E92).
        GPointer<void> Texture; ///< The page, or the font for text (0xD868D).
        float Angle;            ///< Degrees, counter-clockwise (0x209F0).
    };

    static_assert(offsetof(HUDMaterial, Angle) == 0x0C && sizeof(HUDMaterial) == 0x10);

    /// A linear change of an item's colour, position and size, stepped at 0x136F10.
    struct HUDTween
    {
        Vector4 FromColour;             ///< Colour at the start.
        Vector4 ToColour;               ///< Colour at the end.
        Vector2 FromPosition;           ///< Place at the start in the frame's pixels.
        Vector2 ToPosition;             ///< Place at the end.
        Vector2 Pivot;                  ///< Centre of the item's turn.
        Vector2 FromSize;               ///< Extent at the start.
        Vector2 ToSize;                 ///< Extent at the end.
        Vector2 UV0;                    ///< First corner on the texture.
        Vector2 UV1;                    ///< Opposite corner on the texture.
        Padding<0x5C - 0x58> Unknown58; ///< Unmapped bytes before Remaining.
        float Remaining;                ///< Seconds left.
        float Duration;                 ///< Seconds in all.
        std::uint8_t HasMaterial;       ///< Whether Material applies.
        Padding<0x68 - 0x65> Unknown65; ///< Unmapped bytes before Item.
        GPointer<HUDRectangle> Item;    ///< What it moves.
        GPointer<void> Texture;         ///< Page the item draws from.
        GPointer<HUDMaterial> Material; ///< Turn of the item.
        Padding<0x80 - 0x74> Unknown74; ///< Unmapped bytes to the end of HUDTween.
    };

    static_assert(offsetof(HUDTween, Remaining) == 0x5C && offsetof(HUDTween, Item) == 0x68 && sizeof(HUDTween) == 0x80);

    /// The health bar's strokes, updated at 0x1385C0.
    struct HealthStrokes
    {
        static constexpr std::uint16_t LayerCount = 2; ///< Layers of its own.

        HUDComponent Component;                       ///< What every component of the HUD starts with.
        Padding<0x20 - 0x18> Unknown18;               ///< Unmapped bytes before Tweens.
        std::array<HUDTween, 22> Tweens;              ///< Movement of each stroke.
        std::array<GPointer<HUDRectangle>, 22> Items; ///< The strokes from the left.
        HUDMaterial Material;                         ///< Turn they share.
        std::uint8_t Pulsing;                         ///< Whether health is low enough for them to pulse (0x1381C0).
        std::uint8_t Enlarged;                        ///< Whether the pulse shows them large.
        std::int8_t Player;                           ///< Which of the world's players it is for.
        Padding<1> UnknownB8B;                        ///< Unmapped byte before Lit.
        std::int32_t Lit;                             ///< Strokes lit, bound to the front end's Health (0x1146A0).
        std::uint32_t Stage;                          ///< Step of the movement as a medkit is used, zero at rest.
        Padding<0xB98 - 0xB94> UnknownB94;            ///< Unmapped bytes before HealWait.
        float HealWait;                               ///< Seconds before the next stroke may light.
        float PulseTime;                              ///< Seconds into the pulse.
        Vector2 StrokeSize;                           ///< Extent of a stroke now.
        Padding<0xBB0 - 0xBA8> UnknownBA8;            ///< Unmapped bytes before Colour.
        Vector4 Colour;                               ///< Colour of the lit strokes at low health.
    };

    static_assert(offsetof(HealthStrokes, Items) == 0xB20 && offsetof(HealthStrokes, Lit) == 0xB8C && offsetof(HealthStrokes, HealWait) == 0xB98);
    static_assert(offsetof(HealthStrokes, Colour) == 0xBB0 && sizeof(HealthStrokes) == 0xBC0);

    /// The three medkits, updated at 0x1376A0.
    struct HealthMedkits
    {
        static constexpr std::uint16_t LayerCount = 2; ///< Layers of its own.

        HUDComponent Component;                      ///< What every component of the HUD starts with.
        Padding<0x70 - 0x18> Unknown18;              ///< Unmapped bytes before Tweens.
        std::array<HUDTween, 3> Tweens;              ///< Movement of each medkit.
        std::array<GPointer<HUDRectangle>, 3> Items; ///< The medkits from the left.
        Padding<0x200 - 0x1FC> Unknown1FC;           ///< Unmapped bytes before Material.
        HUDMaterial Material;                        ///< Turn they share.
        std::uint32_t Stage;                         ///< Zero at rest, 1 and 2 picking up, 3 to 8 using.
        std::int8_t Count;                           ///< Medkits shown.
        Padding<0x218 - 0x215> Unknown215;           ///< Unmapped bytes before Active.
        GPointer<HUDTween> Active;                   ///< Movement being played.
        std::uint8_t Animating;                      ///< Whether Active is still going.
        Padding<0x220 - 0x21D> Unknown21D;           ///< Unmapped bytes to the end of HealthMedkits.
    };

    static_assert(offsetof(HealthMedkits, Items) == 0x1F0 && offsetof(HealthMedkits, Stage) == 0x210 && offsetof(HealthMedkits, Active) == 0x218);
    static_assert(sizeof(HealthMedkits) == 0x220);

    /// The panel at the top left, updated at 0x137F10.
    struct HealthPanel
    {
        static constexpr std::uint16_t LayerCount = 2; ///< Layers of its own.

        HUDComponent Component;              ///< What every component of the HUD starts with.
        Padding<0x20 - 0x18> Unknown18;      ///< Unmapped bytes before TopTween.
        HUDTween TopTween;                   ///< Slide of the upper plate.
        GPointer<HUDRectangle> TopPlate;     ///< Plate behind the strokes.
        GPointer<HUDRectangle> BottomPlate;  ///< Plate behind the medkits.
        HUDMaterial Material;                ///< Turn both plates share.
        Padding<0xC0 - 0xB8> UnknownB8;      ///< Unmapped bytes before Strokes.
        HealthStrokes Strokes;               ///< The bar.
        HealthMedkits Medkits;               ///< The medkits carried.
        Padding<0xEA8 - 0xEA0> UnknownEA0;   ///< Unmapped bytes before Stage.
        std::uint32_t Stage;                 ///< Step of the movement as a medkit is used, zero at rest.
        std::array<char16_t, 8> MissionTime; ///< Countdown bound to the front end's HUD_timercount (0x1145B0).
        Padding<0xEC0 - 0xEBC> UnknownEBC;   ///< Unmapped bytes to the end of HealthPanel.
    };

    static_assert(offsetof(HealthPanel, TopPlate) == 0xA0 && offsetof(HealthPanel, Strokes) == 0xC0 && offsetof(HealthPanel, Medkits) == 0xC80);
    static_assert(offsetof(HealthPanel, Stage) == 0xEA8 && sizeof(HealthPanel) == 0xEC0);

    /// An item and the material it draws with.
    struct HUDSprite
    {
        GPointer<HUDRectangle> Item;    ///< Where it draws.
        GPointer<HUDMaterial> Material; ///< Its texture and turn.
    };

    static_assert(sizeof(HUDSprite) == 8);

    /// The name of the ammunition in hand, which takes no item and so draws nothing (0x131310).
    struct AmmunitionLabel
    {
        static constexpr std::uint16_t LayerCount = 3; ///< Layers of its own.

        HUDComponent Component;         ///< What every component of the HUD starts with.
        Padding<0x20 - 0x18> Unknown18; ///< Unmapped bytes before FromColour.
        Vector4 FromColour;             ///< Colour at the start of its slide.
        Vector4 ToColour;               ///< Colour at its end.
        Vector2 FromPosition;           ///< Place at the start.
        Vector2 ToPosition;             ///< Place at the end.
        Vector2 FromSize;               ///< Extent at the start.
        Vector2 ToSize;                 ///< Extent at the end.
        float Remaining;                ///< Seconds left of the slide.
        float Duration;                 ///< Seconds in all, half a second each way.
        Padding<0x7C - 0x68> Unknown68; ///< Unmapped bytes before Name.
        std::array<char16_t, 20> Name;  ///< Bound to the front end's HUD_AmmoType (0x1145B0).
        std::uint8_t Outward;           ///< Whether it slides away.
        std::uint8_t NameStale;         ///< Whether Name is for the weapon before.
        Padding<2> UnknownA6;           ///< Unmapped bytes before NoiseClass.
        std::uint32_t NoiseClass;       ///< Class of the weapon in hand, which picks Name (0x12AE60).
        Padding<0xB0 - 0xAC> UnknownAC; ///< Unmapped bytes to the end of AmmunitionLabel.
    };

    static_assert(offsetof(AmmunitionLabel, Remaining) == 0x60 && offsetof(AmmunitionLabel, Name) == 0x7C && offsetof(AmmunitionLabel, Outward) == 0xA4);
    static_assert(offsetof(AmmunitionLabel, NoiseClass) == 0xA8 && sizeof(AmmunitionLabel) == 0xB0);

    /// The magazine's gauge and the counts, driven by the weapon panel's update (0x13B8B0).
    struct WeaponCounters
    {
        static constexpr std::uint16_t LayerCount = 3; ///< Layers of its own.

        HUDComponent Component;                                    ///< What every component of the HUD starts with.
        HUDSprite MagazineText;                                    ///< Rounds in the weapon.
        HUDSprite ReserveText;                                     ///< Rounds carried for it.
        std::array<GPointer<HUDRectangle>, 3> ReserveGlows;        ///< Flash as the reserve grows, from the left.
        std::array<GPointer<HUDMaterial>, 3> ReserveGlowMaterials; ///< Their materials.
        HUDSprite GrenadeText;                                     ///< Hand grenades carried.
        HUDSprite GrenadeGlow;                                     ///< Flash as they grow.
        HUDSprite TopPlate;                                        ///< Plate behind the gauge.
        HUDSprite BottomPlate;                                     ///< Plate behind the reserves.
        HUDSprite CartridgeIcon;                                   ///< Stroke beside the reserve.
        HUDSprite GrenadeIcon;                                     ///< Grenade beside its count.
        std::array<GPointer<HUDRectangle>, 15> Strokes;            ///< The gauge from the left.
        std::array<GPointer<HUDMaterial>, 15> StrokeMaterials;     ///< Their materials.
        std::array<GPointer<HUDRectangle>, 8> Cartridges;          ///< Strokes thrown off by shots.
        std::array<GPointer<HUDMaterial>, 8> CartridgeMaterials;   ///< Their materials.
        float ShakeStart;                                          ///< Game::Timer's time at the start of the shake (0x12CF50).
        std::uint32_t ShakeStage;                                  ///< Zero at rest.
        float ReserveGainStart;                                    ///< Time the reserve last grew (0x12CEC0).
        std::uint32_t ReserveGainStage;                            ///< Zero at rest.
        float GrenadeGainStart;                                    ///< Time the grenades last grew (0x13A8EA).
        std::uint32_t GrenadeGainStage;                            ///< Zero at rest.
        std::int8_t Player;                                        ///< Which of the world's players it is for.
        Padding<1> Unknown141;                                     ///< Unmapped byte before LitStrokes.
        std::uint16_t LitStrokes;                                  ///< Strokes lit.
        std::uint16_t DrainFrom;                                   ///< Rounds the gauge drains from as the magazine changes.
        std::uint16_t MagazineSize;                                ///< Rounds in a full magazine.
        std::uint16_t RoundsBefore;                                ///< Rounds shown before the change.
        std::uint16_t FillTo;                                      ///< Rounds the gauge fills to.
        std::uint32_t Reserve;                                     ///< Reserve shown.
        std::uint32_t Rounds;                                      ///< Rounds shown.
        std::uint16_t Grenades;                                    ///< Grenades shown.
        Padding<2> Unknown156;                                     ///< Unmapped bytes before PhaseLength.
        float PhaseLength;                                         ///< Seconds to drain and again to fill, one half (0x130A5F).
        float PhaseTime;                                           ///< Seconds into the phase.
        std::uint32_t GaugeRounds;                                 ///< Rounds the strokes stand for.
        std::uint32_t StrokeLimit;                                 ///< Most strokes for the magazine, not read back.
        Padding<0x170 - 0x168> Unknown168;                         ///< Unmapped bytes before ReserveDigits.
        std::array<char16_t, 6> ReserveDigits;                     ///< Text of the reserve.
        std::array<char16_t, 4> MagazineDigits;                    ///< Text of the rounds.
        std::uint8_t Draining;                                     ///< Whether the first phase is on.
        Padding<0x18A - 0x185> Unknown185;                         ///< Unmapped bytes before GrenadeDigits.
        std::array<char16_t, 2> GrenadeDigits;                     ///< Text of the grenades.
        Padding<0x192 - 0x18E> Unknown18E;                         ///< Unmapped bytes before Animating.
        std::uint8_t Animating;                                    ///< Whether the gauge drains or fills.
        std::uint8_t AnimationStarted;                             ///< Whether it began this update.
        Padding<1> Unknown194;                                     ///< Unmapped byte before Weapon.
        std::int8_t Weapon;                                        ///< Number of the weapon shown.
        std::int8_t PreviousWeapon;                                ///< Number of the one before.
        Padding<1> Unknown197;                                     ///< Unmapped byte before CartridgeWait.
        float CartridgeWait;                                       ///< Seconds since the last cartridge flew, for large magazines.
        std::array<std::uint8_t, 8> CartridgeFlying;               ///< Which cartridges are in the air.
        Padding<4> Unknown1A4;                                     ///< Unmapped bytes before CartridgeSteps.
        std::array<Vector2, 8> CartridgeSteps;                     ///< Pixels each moves in an update.
        std::array<std::uint32_t, 2> Random;                       ///< State of the draw that picks the steps.
    };

    static_assert(offsetof(WeaponCounters, ReserveGlows) == 0x28 && offsetof(WeaponCounters, GrenadeText) == 0x40 && offsetof(WeaponCounters, Strokes) == 0x70);
    static_assert(offsetof(WeaponCounters, Cartridges) == 0xE8 && offsetof(WeaponCounters, ShakeStart) == 0x128 && offsetof(WeaponCounters, Player) == 0x140);
    static_assert(offsetof(WeaponCounters, LitStrokes) == 0x142 && offsetof(WeaponCounters, Reserve) == 0x14C && offsetof(WeaponCounters, Rounds) == 0x150);
    static_assert(offsetof(WeaponCounters, PhaseLength) == 0x158 && offsetof(WeaponCounters, MagazineDigits) == 0x17C && offsetof(WeaponCounters, Draining) == 0x184);
    static_assert(offsetof(WeaponCounters, Animating) == 0x192 && offsetof(WeaponCounters, Weapon) == 0x195 && offsetof(WeaponCounters, CartridgeWait) == 0x198);
    static_assert(offsetof(WeaponCounters, CartridgeSteps) == 0x1A8 && sizeof(WeaponCounters) == 0x1F0);

    /// The panel at the top right, updated at 0x13B8B0.
    struct WeaponPanel
    {
        static constexpr std::uint16_t LayerCount = 2; ///< Layers of its own.

        HUDComponent Component;            ///< What every component of the HUD starts with.
        Padding<0x30 - 0x18> Unknown18;    ///< Unmapped bytes before Label.
        AmmunitionLabel Label;             ///< Undrawn, but its slide paces the panel's.
        WeaponCounters Counters;           ///< Everything the panel shows.
        Vector2 LabelPosition;             ///< Where the label rests.
        std::int8_t Player;                ///< Which of the world's players it is for.
        std::uint8_t Reloading;            ///< Whether a reload's movement is on (0x134A90).
        std::uint8_t ReloadOutward;        ///< Whether it is in its first half.
        std::uint8_t Changing;             ///< Whether a weapon change's movement is on (0x1348E0).
        std::uint8_t ChangeOutward;        ///< Whether it is in its first half.
        std::int8_t Weapon;                ///< Number of the weapon shown, -1 for none.
        Padding<2> Unknown2DE;             ///< Unmapped bytes before FireMode.
        std::int32_t FireMode;             ///< Fire mode of the weapon shown.
        Padding<0x2F0 - 0x2E4> Unknown2E4; ///< Unmapped bytes to the end of WeaponPanel.
    };

    static_assert(offsetof(WeaponPanel, Label) == 0x30 && offsetof(WeaponPanel, Counters) == 0xE0 && offsetof(WeaponPanel, LabelPosition) == 0x2D0);
    static_assert(offsetof(WeaponPanel, Reloading) == 0x2D9 && offsetof(WeaponPanel, Weapon) == 0x2DD && sizeof(WeaponPanel) == 0x2F0);
}
