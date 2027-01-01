# Debugging campaign streaming

BLACK owns the two streaming slots. When the mission advances, the game can release the outgoing unit and reuse its slot for the next file. The debugger reads these slots directly. An unloaded area is no longer a teleport destination.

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

The [walks](../tools/backtracking/walks.csv) cover all 62 volumes. Use the expected unit and trigger state from the 30 Hz reference runs. D1006 should stay armed. These are individual crossings with repositioning between checks. They do not exercise the combat encounters between volumes.

1. Run a mission from unit 1 with `scenario`, enemies off, invulnerability on and heading zero. Follow the rows for that mission in order. Wait for the preceding action to finish before approaching the next volume.
2. Find the volume by the audit's script key in the mission object lists. Confirm that `AreaTrigger::Armed` is 1. Use `player action=move` to set the starting XYZ. Let the player settle for about 0.3 seconds and verify that the area is still armed. At Dockyard A49, first clear the pallets with ordinary gunfire and a grenade facing +Z from X 86.54, Y 3.27, Z 25.34.
3. Apply the outbound keys, then the return keys. Use W for +Z, A for +X, S for −Z and D for −X. Hold adjacent letters together. Spaces separate successive legs, with the matching durations in seconds. Release for about 0.1 seconds between legs. In Asylum unit 6 the path turns at the landing.
4. Check `Armed` after each direction against `armed_after`. Check the mission's current unit against `expected_unit`. For an activation also check that the next unit is active in `scene.slots`.

### Doors

Of 22 kind-26 commands, three attach props, six animate them and thirteen use operation 4. BLACK runs the four closure commands below when the player crosses the corresponding areas. To test these events, enter from the preceding unit so all the referenced objects have loaded.

| Level | Area unit and record | Links | Command unit and record | Operation | Placement |
|---|---|---:|---|---|---|
| 4 | 5 / 175 | 7 | 5 / 214 | Attach | LW04053240 |
| 4 | 7 / 157 | 3 | 7 / 279 | Attach | LW04074484 |
| 8 | 6 / 2 | 2 | 6 / 6 | Animate | LW080615 |
| 8 | 7 / 0 | 1 | 6 / 7 | Animate | LW080614 |

### Shared collision

The scan compares full triangles after expanding the signed cells and 16-bit local coordinates. It ignores vertex order and counts each shared triangle once per unit pair. All nine pairs are listed here. Different surface words can carry different collision flags. Neither a matching bounding box nor shared triangles alone establish that a wall blocks passage.

| Level | Unit pair | Shared | Different surface words |
|---|---|---:|---:|
| 5 | 5–6 | 7 | 0 |
| 5 | 5–7 | 39 | 11 |
| 6 | 1–3, 3–7 | 16 each | 0 |
| 6 | 1–5, 1–7, 5–7 | 988 each | 0 |
| 6 | 3–5 | 72 | 6 |
| 7 | 1–3 | 3,483 | 31 |
