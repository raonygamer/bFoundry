# Backtracking through campaign units

The player can revisit scenery that [unit residency](unit-residency.md) has kept in the current mission. The mission's current unit, checkpoint and objective state continue forward. An earlier unit has terrain and props, including damage already applied to them. Its unloaded script, enemies and pickups do not restart when the player walks back.

## Reproduce the disc audit

Run the following from bRunner with a local USA game partition. The [audit](../tools/backtracking/audit.py) needs only Python's standard library. It reads the image without extracting any files. Use `--level 8` to limit the scan to one mission.

```sh
python3 packages/bFoundry/tools/backtracking/audit.py run/game.iso > backtracking.json
```

The USA scan covered 42 pairs of `Unit_NN.bin` and `stg_0001/StUnitNN.bin`, 18,222 script records, 1,325 areas and 1,577,822 collision triangles. The JSON includes spawn positions, area keys, placements, dimensions, command targets and the direct area links to them. Coordinates are X, Y, Z in metres. Y is up. USA 0x1C9215 adds the Y half-extent to the authored base before inverting the trigger transform. A placement at the resulting centre may put the player several metres above a level floor.

### Streaming actions

Each entry is a zero-based stage record. **A** activates the next unit. **D** advances the mission to the unit named in the volume. Entries are grouped by operation. The order in a cell does not imply a route.

| Disc and mission | Unit 1 | Unit 2 | Unit 3 | Unit 4 | Unit 5 | Unit 6 | Unit 7 |
|---|---|---|---|---|---|---|---|
| 0 Veblensk City Streets | End | | | | | | |
| 1 Treneska Border Crossing | A1288 | D46 A47 | D979 D1006 A980 | D34 A35 | End | | |
| 5 Naszran Town | A777 | D56 A57 | D646 A647 | D82 A83 | D661 A662 | D37 A36 | End |
| 3 Naszran Foundry | A574 | D26 A27 | D940 A941 | D35 A36 | End | | |
| 4 Tivliz Asylum | A640 | D23 A24 | D530 A531 | D12 A13 | D224 A225 | D31 A32 | End |
| 6 Vratska Dockyard | A936 | D48 A49 | D656 A657 | D37 A38 | D680 A681 | D36 A37 | End |
| 7 Graznei Bridge | A634 | D43 A44 | End | | | | |
| 8 Spetriniv Gulag | A812 | D18 A19 | D332 A333 | D50 A51 | D486 A487 | D17 A16 | End |

All 34 activations and 28 advances are armed in one-shot mode. Each final unit lacks an advance volume. Treneska unit 3 has two. During a reverse crossing, keep the two regular script banks at their native progression. In particular, the last Gulag area still addresses a prop command in the previous unit. A direct stage start can lack the previous unit altogether.

Use **D979** to advance Treneska on foot. The base of D1006 at X −312.32, Z 20.61 is at Y 16.46. The only static floor there is at Y 11.75. Walking across this spot and back kept D1006 armed and the mission in unit 2. Walking through D979 at X −569.46, Z 238.78 advanced to unit 3. The return left it in unit 3. Placing the player directly inside the elevated D1006 with a debug command can also advance the mission.

### Repeating the volume checks

The [walks](../tools/backtracking/walks.csv) cover all 62 volumes. In the USA game at 30 Hz, all 34 activations and 27 advances fired once and remained disarmed after the return. D1006 stayed armed. None of the returns rolled the mission back. These are individual crossings with repositioning between checks. They do not exercise the combat encounters between volumes.

1. Run a mission from unit 1 with `scenario`, enemies off, invulnerability on and heading zero. Follow the rows for that mission in order. Wait for the preceding action to finish before approaching the next volume.
2. Find the volume by the audit's script key in the mission object lists. Confirm that `AreaTrigger::Armed` is 1. Use `player action=move` to set the starting XYZ. Let the player settle for about 0.3 seconds and verify that the area is still armed. At Dockyard A49, first clear the pallets with ordinary gunfire and a grenade facing +Z from X 86.54, Y 3.27, Z 25.34.
3. Apply the outbound keys, then the return keys. Use W for +Z, A for +X, S for −Z and D for −X. Hold adjacent letters together. Spaces separate successive legs, with the matching durations in seconds. Release for about 0.1 seconds between legs. In Asylum unit 6 the path turns at the landing.
4. Check `Armed` after each direction against `armed_after`. Check the mission's current unit against `expected_unit`. For an activation also check that the next unit is active in `scene.slots`.

### Doors

Of 22 kind-26 commands, three attach props, six animate them and thirteen use operation 4. [Passages](../src/fixes/Passages.cpp) checks the mission, command ID, operation and single compact target. Only the four closure commands below are suppressed, and only with retention enabled and both adjoining units resident. The area disarms normally and still triggers all its other links. The gas meters, door ahead in Gulag unit 7, bunker events, damage and demolition commands keep their original behavior.

| Level | Area unit and record | Links | Command unit and record | Operation | Placement |
|---|---|---:|---|---|---|
| 4 | 5 / 175 | 7 | 5 / 214 | Attach | LW04053240 |
| 4 | 7 / 157 | 3 | 7 / 279 | Attach | LW04074484 |
| 8 | 6 / 2 | 2 | 6 / 6 | Animate | LW080615 |
| 8 | 7 / 0 | 1 | 6 / 7 | Animate | LW080614 |

### Shared collision

The scan compares full triangles after expanding the signed cells and 16-bit local coordinates. It ignores vertex order and counts each shared triangle once per unit pair. All nine pairs are listed here. Different surface words can carry different collision flags. Keep the ordinary slots first in query order. Neither a matching bounding box nor shared triangles alone establish that a wall blocks passage.

| Level | Unit pair | Shared | Different surface words |
|---|---|---:|---:|
| 5 | 5–6 | 7 | 0 |
| 5 | 5–7 | 39 | 11 |
| 6 | 1–3, 3–7 | 16 each | 0 |
| 6 | 1–5, 1–7, 5–7 | 988 each | 0 |
| 6 | 3–5 | 72 | 6 |
| 7 | 1–3 | 3,483 | 31 |

## Repeating the door checks

The following checks used the USA game at 30 Hz with enemies off. The [debug commands](debug-http.md) position the player before each test. Movement through the opening uses ordinary forward input. Start with the indicated unit, facing +X in Asylum or −X in Gulag. Activate its successor at the A record in the table. Move to the trigger, wait half a second for shutters or at least two seconds for blast doors, then start the walk. Hold forward for 1.25 seconds.

| Start level / unit | Trigger XYZ | Walk from XYZ | Door X | Original clearance | With fix |
|---|---|---|---:|---:|---:|
| 4 / 4 | −318.98, 10.54, −11.88 | −318.10, 10.37, −12.16 | −316.44 | −0.56 m | +4.02 m |
| 4 / 6 | −384.08, −3.27, −12.31 | −383.80, −3.39, −12.16 | −382.07 | −0.56 m | +3.95 m |
| 8 / 5 | 370.205, −45.97, −124.40 | 351.57, −37.03, −124.23 | 349.90 | −0.69 m | +4.01 m |
| 8 / 6 | 443.51, −70.02, −124.22 | 441.86, −70.02, −124.20 | 440.00 | −0.69 m | +3.82 m |

Clearance is signed distance from the door plane at the end of the walk. Positive is through the door. Check the active [area](../include/foundry/black/AreaTrigger.hpp) by script key in the [mission object lists](../include/foundry/black/MissionObjects.hpp). In all four runs the area was armed before entry, disarmed on entry and remained disarmed after returning. The current mission units after firing and after walking back were respectively 5, 6, 5 and 6. The first test walked back onto retained unit 4.

## Returning up a drop

After walking off one of the edges below, walk back to the same opening and keep moving toward the ledge. The player starts climbing after about 0.15 seconds of pressure. Release movement or turn away to let go. No jump button is needed.

At the broken floor in **Naszran Town**, walk to the far side of the hole in the ceiling. Look up at the low, sloping rim and walk toward it. Keep looking up through the ascent. Looking straight ahead lets you walk underneath. At the broad **Naszran Foundry** embankment, return to the middle of the face near X 59 and Z 80.

A [climb](../src/fixes/LedgeClimb.cpp) requires the player's own continuous descent, the same loaded terrain and a return within the measured opening. Loading a checkpoint at the bottom gives no descent history. Loading the next unit normally keeps the history while the old terrain is resident. Death, replacement of the character or a fresh load of that terrain clears it.

The local player has one [LedgeClimb](../include/foundry/fixes/LedgeClimb.hpp). A server driving a partner owns one per participant and calls `Update` on the title thread after recording the movement for animation. Call `Reset` when control of the body changes. Replicas and ordinary AI have no automatic climb. The filter never writes a position. It requests up to 3 m/s of ascent through BLACK's ordinary character collision. USA 0x1DF6CC treats a body rising at 0.1 m/s as airborne. USA 0x1F0AD4 adds that component to the requested movement. The filter subtracts it from the requested speed first.

### Repeating the walks

Use `scenario` with enemies off and the heading in radians from `atan2(X, Z)` of the facing shown. When starting one unit before the edge, activate the next unit at its A record. Also activate unit 4 from Town unit 3 and use a pitch of 0.67 radians on the return through the hole. Use `player action=move` once to set up the start position and allow 0.4 seconds to settle. Hold backward for the first duration, release for about 0.4 seconds, then hold forward for the second. All movement between the high and low landings uses player input. Each comparison below ran at 30 Hz. The last two columns give observed feet Y after the return attempt, in metres. The starting unit, current unit and facing disambiguate stacked floors.

| Mission | Start → current unit | Start XYZ | Facing XZ | Back / forward (s) | Original Y | Return Y |
|---|---|---|---|---|---:|---:|
| Treneska | 3 → 4 | −647.8, 27.5, 234.2 | 0.61, −0.792 | 1.94 / 3.15 | 22.02 | 26.39 |
| Town | 3 → 3 | 3.25, 6.65, 150.6 | 0, −1 | 1.26 / 2.90 | 3.43 | 6.52 |
| Foundry | 1 → 1 | 62, 4.56, 80 | 1, 0 | 1.36 / 2.75 | 0.54 | 4.20 |
| Foundry | 1 → 2 | −47.6, −3.62, 204 | 1, 0 | 1.24 / 2.55 | −6.11 | −3.86 |
| Asylum | 1 → 1 | −190, 22.84, −92.4 | 0, −1 | 1.32 / 2.75 | 20.00 | 22.67 |
| Dockyard | 1 → 2 | 67, 7.27, 40.2 | 0, 1 | 1.72 / 2.95 | 4.62 | 7.00 |
| Gulag | 1 → 2 | −59, −13.06, −128.1 | −0.887, −0.461 | 1.77 / 3.13 | −14.06 | −13.35 |

For a control, start a fresh Foundry unit 1 at X 56, Y 0.5, Z 80 facing +X. Holding forward from below stopped at Y 0.55. After descending normally, the stationary player stayed at the lower height. Releasing movement during a climb returned the player from Y 1.28 to Y 0.56. A fresh attempt reached the top.

Repeating the Town walk with the same timing and zero pitch kept the player under the broken floor at Y 3.43. Looking up on the return brought the player to Y 6.52. Both runs left the mission in unit 3.

To check retention, descend first, then trigger the next activation and advance. Check that the old unit appears in `scene.retained`. Place the same player back on the lower landing and walk up. Town unit 3, Foundry units 1 and 2, Asylum unit 1, Dockyard unit 2 and Gulag unit 2 all allowed the climb with the mission still one unit ahead.

### Sills and ramps

In Town, use the centre of the opening above the pile of rubble in unit 2. In Dockyard unit 2, walk around the handrail to the open end of the landing. Unit 4 has a wide drop with a return near the middle at X 71.45. In unit 6, step back up to the high end of the ramp at Z −26.65.

The following runs used zero heading, with W toward +Z and A toward +X. Start in unit 2, use the ordinary activation and advance volumes in order and stop when the unit being tested is active. Use `player action=move` to set the starting point. Wait 0.4 seconds, walk off the edge with the first input, release for about 0.35 seconds and return with the second input. The final two columns compare the point reached on the return, in metres. At a ramp, the floor heights at both ends can be the same.

| Location | Start XYZ | Inputs and seconds | Original stop | Return |
|---|---|---|---|---|
| Town unit 2 | 11.52, 1.52, 9.15 | W 1.62, S 2.47 | Z 13.95 | Z 7.59 |
| Town unit 4 | −12.67, 2.38, 172.65 | D 1.43, A 2.35 | X −16.58 | X −10.54 |
| Dockyard unit 2 | 79, 3.84, 25.49 | W 1.22, S 2.17 | Z 27.52 | Z 24.82 |
| Dockyard unit 4 | 71.45, 3.29, −114.62 | S 1.29, W 2.10 | Z −117.78 | Z −113.85 |
| Dockyard unit 6 | 187.55, 2.29, −26.65 | D 1.54, A 2.48 | X 183.92 | X 189.41 |

### Broken stairs and rubble

In the two Asylum stairwells, walk back up the centre of the broken upper flight at Z −8.8. In Gulag, approach the centre of the broken stairs in unit 3 and the opening from the lower walkway in unit 5. These four walks use the corresponding rows of the volume checks. The table gives feet Y after the return attempt.

| Location | Volume | Original Y | Return Y |
|---|---|---:|---:|
| Asylum unit 4 | D12 | 21.05 | 24.02 |
| Asylum unit 6 | D31 | 7.23 | 10.20 |
| Gulag unit 3 | D332 | −22.59 | −20.67 |
| Gulag unit 5 | D486 | −29.80 | −28.27 |

## Other terrain checks

The audit's `columns` preserve all upward-facing static intersections at selected XZ points. A change in height flags a route to check with a live character. It can also be a slope, roof, stacked tunnel or dynamic crossing. These samples alone do not establish that a player is trapped.

| Mission | Other observations and remaining checks |
|---|---|
| Veblensk | The starting slope is walkable both ways. From X −6.5, Z 68.5 the player descended from Y −0.34 to −3.59 and returned to Y −0.34. Keep both demolition commands. |
| Treneska | The centre of unit 2's advance box lies six metres above its floor. Walk beside the truck at X −197, Z 42. |
| Naszran Town | The doorway under the broken floor is passable in both directions at X 1. The player crossed unit 5's stacked advance at Y 1.89. |
| Naszran Foundry | Both surveyed drops are listed above. The high bank in unit 1 extends beyond the central return corridor. |
| Tivliz Asylum | The stairwells in units 4 and 6 span several stories. |
| Vratska Dockyard | The handrail at Z 28 still blocks movement at X 76.78. Unit 5's sloping route has another floor underneath. |
| Graznei Bridge | Walks in both directions in the first tunnel and at all three streaming volumes succeeded with overlapping geometry. |
| Spetriniv Gulag | The apparent ledge at X −106, Z −214 is beyond an intact wall. The player stopped on the upper floor at X −108.03. The lower run of stairs in unit 2 is walkable both ways. |
