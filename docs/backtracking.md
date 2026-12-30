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

## Other terrain checks

The audit's `columns` preserve all upward-facing static intersections at selected XZ points. A change in height flags a route to check with a live character. It can also be a slope, roof, stacked tunnel or dynamic crossing. These samples alone do not establish that a player is trapped.

| Mission | Other observations and remaining checks |
|---|---|
| Veblensk | Only unit 1. No streaming gates. Keep both demolition commands. |
| Treneska | The centre of unit 2's advance box lies six metres above its floor. |
| Naszran Town | Unit 2 by Z 13, unit 4 near X −16, Z 172 and the stacked floors around unit 5's advance. |
| Naszran Foundry | Both surveyed drops are listed above. The high bank in unit 1 extends beyond the central return corridor. |
| Tivliz Asylum | The stairwells in units 4 and 6 span several stories. |
| Vratska Dockyard | At Z 28, the player stopped at X 76.78 before the candidate step. Unit 5's sloping route has another floor underneath. |
| Graznei Bridge | Unit 1's starting tunnel has coincident surfaces at several heights. Units 1 and 3 share distant terrain. |
| Spetriniv Gulag | The apparent ledge at X −106, Z −214 is beyond an intact wall. The player stopped on the upper floor at X −108.03. Check unit 5 near advance 486. |
