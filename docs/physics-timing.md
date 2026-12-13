# Physics, character contacts and ragdoll timing

**The largest discrepancy is the upward rebound when animation hands a character over to physics.** In all three uncapped runs the highest body centre rose above one metre. At 30 FPS with console timing it stayed below 33 cm. The movement tests also separate two effects. A character can stick on a small lip at either rate, while sustained diagonal input slides the character farther along a smooth wall at high rates.

## Test conditions

BLACK USA, `default.xbe` SHA-1 `c5bfed25449c8212d7a976f15246e87ead57713f`. Addresses are guest virtual addresses in that image. The starting revisions were bRunner `3b774d8` and bFoundry `1441e2b`. The repeated tests also used the rotated fixtures described below. No movement or physics constants were changed.

- Run the release build in the foreground at 1920 × 1080, 100% render resolution, VSync off. Use a separate copy of the profile. The runs used Linux, Vulkan and the dummy audio output. Instrumentation, recording and scheduling may affect timing, particularly the shortest steps. The accompanying OBS recording samples at 60 Hz. Use the solver for individual updates between video frames.
- For the reference, use `--console-timing` and a 30 FPS cap. [GameFixes](../src/fixes/GameFixes.cpp) returns before installing the frame clock and rate fixes in this mode. The solver step was 33.333 ms. This is a reference run under bRunner, not a capture from an Xbox.
- For uncapped playback omit that argument and set `fps_cap` to 0. Leave the frame clock and rate fixes on. One clear-floor sample averaged roughly 4,300 updates/s with a 0.213 ms median step. Rates vary by level and with the probes active. For controls, use the same frame clock and fixes with 30 and 120 FPS caps.
- Use [Checkerboard and the SCENE panel](debug-overlay.md#scene) or the [local debugger API](debug-http.md) for fixtures. Clear the default test boxes and keep the floor at Y = 0. Use fixed left-stick inputs relative to the camera. Positions below are in metres. Allow the player to settle after teleporting and check the actual feet and camera before applying input. The game can push a placement out of a wall.
- A test-only bFoundry mod fed controller state to the test process and used bJIT instruction hooks to record registers and solver data. The runs did not pause the guest. Capture at `0x7DAEF` with the solver in ESI, just before the tail call to `0x75640`. Copy the world step, player position, body IDs, positions, linear terms, contact count and linked joint endpoints. Sum the actual step durations from the first sample, then compare interpolated positions at equal simulated times. Ignore counters accumulated before the first marked sample. Discard runs where mission input was still locked.
- F7's 240-step history can show a single event. For a multi-second uncapped trace, use a separate bounded buffer. The measurements here used 65,536 slots and copied out each trial before the next one. Track the 13 distinct bodies by their 12 links within each activation. IDs change across loads. Body centres are distinct from the visible mesh and from the character's root.

## Walking and wall response

Walking forward on the clear floor reached 4.50 m/s at both rates. Start at `(0, 0, -4)` facing heading 0.02210 radians. Measure the slope after the first 0.65 s. For a smooth wall, place one fixed box centred at `(0, 1.25, 0)` with half extents `(6, 1.25, 0.5)`. Start at `(-1, 0, -1.4)`, hold stick `(-0.45, 1)` and fit X against elapsed time from 0.55 to 1.35 s. The character is against the wall at Z = −1 throughout the fit.

| Measurement | 30 FPS | Uncapped |
| --- | ---: | ---: |
| Lateral speed | 1.083 m/s | 1.337 m/s |
| X after 1.40 s | 0.485 | 0.772 |
| Speed with the approach reversed, from X = 1 | −0.954 m/s | −1.181 m/s |

The 30 FPS control with fixes enabled produced the same 1.083 m/s as console timing. Both 120 FPS runs measured 1.265 m/s. At the add instruction, the incoming X and Z components of XMM1 were −1.513 and +4.238 at all three rates. The measured lateral displacement diverges despite that matching input.

The roughly 23% speed increase occurs with a single uninterrupted face. Splitting it into two flush boxes gave 1.095 and 1.337 m/s in the first direction. The small camera heading matters when comparing directions.

At `0x1CC672` the game compares XMM1 against XMM0. Read the pair at `0x1CC675`, after the timing hook. The smaller scalar multiplies a direction at `0x1CC6A1` and the result adds to the existing movement vector at `0x1CC6AB`. The XMM1 limit divided by the actual step was 24 in both runs. XMM0 remained 1.5 during the slide. The limit scales correctly. The wall result still depends on how often the game integrates movement and resolves a contact.

## Angled seam

Use two fixed boxes with half extents `(3, 1.25, 0.5)`. The left centre is `(-3.025, 1.25, 0)` with no rotation. Keep the near left corner of the right box at X = 0.025, Z = −0.4. This leaves a 5 cm lateral gap and a 10 cm change in depth at the front corners. For a right box heading θ use the following centre.

```text
x = 0.025 + 3 cos(θ) + 0.5 sin(θ)
y = 1.25
z = -0.4 - 3 sin(θ) + 0.5 cos(θ)
```

For example, send these `experiment` arguments in order after clearing the fixtures. Heading takes radians. F7's BOX HEADING uses 5° increments for hand placement. The game returned the expected quaternion for a 30° fixed box after moving and resetting it. A player placed above its rotated footprint landed on the top, while a point outside that footprint fell to the floor. A dynamic box released at −35° retained its heading as it fell and settled.

```json
{"action":"add","position":[-3.025,1.25,0],"half":[3,1.25,0.5],"fixed":true}
```
```json
{"action":"add","position":[3.047057,1.25,-0.057693],"half":[3,1.25,0.5],"fixed":true,"heading":0.05235988}
```

Keep the same camera heading as for the smooth wall. The table shows X at 1.40 s. Each pair is 30 FPS followed by uncapped.

| Right box yaw | Start X = −1, stick (−0.45, 1) | Start X = 1, stick (0.45, 1) | Start X = 0.25, stick (0.14, 1) |
| --- | ---: | ---: | ---: |
| −6° | 0.674 / 1.044 | 0.307 / 0.308 | 0.743 / 0.860 |
| −3° | 0.627 / 0.963 | 0.293 / 0.292 | 0.553 / 0.620 |
| 0° | 0.569 / 0.876 | 0.276 / 0.275 | 0.355 / 0.373 |
| +3° | 0.515 / 0.782 | 0.258 / 0.257 | 0.259 / 0.257 |
| +6° | 0.466 / 0.683 | 0.239 / 0.238 | 0.240 / 0.238 |

The shallow third approach stops against the lip at +3° and +6° and slides away at −3° and −6°. Approaching from the other side can clear the seam. Reversing the order of registration at 0° reproduced the stop. Reversing the depth offset instead mirrored the blocked direction. There was no passage through the gap in these trials.

## Campaign geometry

The tests below use the first unit of each mission with AI ignoring the player. Keep the stick held for at least 1.8 s. All comparison points use the player's feet. The two Gulag runs faced within 0.004 radians of one another, so the exact magnitudes at a corner are examples, not a deterministic timing threshold.

### Spetriniv Gulag

Test both the open frame leading back into the spawn room and the closed doors behind spawn. The first open frame spans Z = −264.496 to −264.023. Its left edge steps inward from X = −156.693 to −156.494. The change of depth is large enough to catch a player sliding along the side.

- Look back towards spawn, heading approximately −2.92 radians. Place the player against the left side at actual feet `(-156.192, -10.195, -262.350)`. With stick `(-0.48, 1)`, the 30 FPS player reached `(-156.744, -10.195, -265.720)` after 1.70 s. The uncapped player reached `(-157.402, -10.195, -266.688)`. The separation was **1.17 m**. Both had passed the frame.
- At `(-0.64, 1)`, both caught at `(-156.192, -10.195, -263.622)`. The uncapped run reached the stop sooner. Eight approaches across the two sides produced endpoint differences from zero to 1.17 m. None showed vertical launch.
- For the closed doors facing back from spawn, start at `(-157.39, -10.19, -269.76)` with stick `(1, 1)`. At 1.70 s both were against Z = −270.586, with X = −154.572 and −154.107 respectively. This was the largest separation in eight approaches at the rear doors.

### Naszran Town

Use the wooden stair rail in the first unit at heading −1.03091 radians. Press *into* the side as well as forwards. Settled positions matter here because the sloping rail pushes the player away from some requested starts.

- From `(-23.10, 1.536, -161.38)` with stick `(0.86, 1)`, the upper edge produced a brief reversal at 30 FPS. At 1.13 s the next two horizontal displacements in (X, Z) were `(-0.1465, -0.0322)` and `(+0.0539, +0.0708)` m with no change in input. The corresponding uncapped pass curved into the same stop without that abrupt reversal.
- Against the lower side, start at settled feet `(-22.944, 1.536, -162.881)` with stick `(0.40, 1)`. Both ended at `(-24.008, 1.536, -163.471)`. They came within 2 mm of the final position and remained there after 0.667 s and 0.545 s respectively.
- Ten targeted rail approaches ended within 3.6 cm of one another at 1.70 s. Looking only at final positions would miss the transient. These paths reproduced catching and deflection, without establishing a high-rate-only launch or a way through solid geometry.

## Gravity, floor contact and settling

For the player, release from rest above the cleared floor with no stick input. The elapsed times below start at the first captured position and end at the first sample with feet at floor height. The 30 FPS sampling interval itself is 33.3 ms. These are discrete observations, not precise continuous impact times.

| Initial height | 30 FPS | Uncapped |
| ---: | ---: | ---: |
| 1 m | 0.367 s | 0.408 s |
| 2 m | 0.533 s | 0.577 s |
| 4 m | 0.767 s | 0.816 s |
| 8 m | 1.167 s | 1.216 s |

For rigid bodies, drop a single 0.8 m cube from centre `(0, 4, 0)` while the player stands at `(0, 0, -4)`. Measure from the first sample with the cube active to the first four ground contacts, before integration. The centre should settle at Y = 0.4.

- Two reference drops first contacted at 0.5333 s with centre Y = 0.4047 m. Both left the active list after the sample at 1.567 s.
- At 120 FPS, all three drops made first contact at 0.550 s with the centre at 0.362 m. The bottom was already about 3.8 cm below the nominal floor, then recovered. The 30 FPS control with fixes on contacted at 0.533 s and 0.405 m. Floor penetration here varies with where a sample falls relative to impact.
- Two uncapped drops first contacted at 0.5493 s with centre Y = 0.4258 and 0.4264 m. The last active samples were at 2.216 and 1.800 s. Another run still had an active cube at 3 s. The position can look settled while the solver still updates the body.
- The median gravity increment divided by step squared was −25 m/s², linear retention over one second was about 0.7397, and the rest threshold divided by the squared fraction of a console frame was 0.01 in both modes. XMM1 at `0xA18A9` still contained 30 for contact reach. These checks argue against an overall gravity or damping multiplier error.

[PhysicsWorld::Rescale](../src/black/Physics.cpp) converts per-step motion when the duration changes. [The physics fixes](../src/fixes/Physics.cpp) adjust damping, limits, joint terms, reach, prediction and rest counting. At `0x77ED7` XMM1 holds the rest limit and XMM0 the current motion measure. The next comparison uses the previous measure at `0x77EDC`–`0x77EE7`. The fix gates the increment at `0x77EE9`. The reset at `0x77F05` still runs on an over-limit update. Count both branches when investigating why two visually stationary cubes retire at different times.

## Ragdoll handoff

Start with one character on the bare Checkerboard floor. Place the player at `(0, 0, -4)` and the first mission template at `(-0.09, 0, 0)`, heading 3.14. Disable AI awareness, leave the animation running and use the same input to trigger the character's normal death animation in each run. Keep other actors out of the scene. Do not replace the handoff with a scripted body drop. Align traces at the first update with all twelve joints, about 1.9 s after starting the input sequence. Observe for at least five more seconds.

| Timing | Peak height of any of the 13 centres | Height at 0.20 s | Largest single-update displacement |
| --- | ---: | ---: | ---: |
| Console timing, 30 FPS (3 runs) | 0.318–0.321 m | 0.299–0.302 m | 0.167–0.341 m |
| Frame clock, 30 FPS (1 run) | 0.399 m | 0.365 m | 0.559 m |
| Frame clock, 120 FPS (2 runs) | 0.486–0.487 m | 0.479 m in both | 0.086–0.316 m |
| Frame clock, uncapped (3 runs) | 1.166–1.383 m | 1.159–1.383 m | 0.0506–0.0509 m |

The 30 FPS control with fixes on had a single 55.9 cm movement at 0.133 s. The solver step varied from 33.326 to 33.333 ms. One run cannot establish whether small changes in step, handoff pose or constraint state triggered this outlier.

The uncapped runs peaked 183–199 ms into simulation. The recording shows the body rising from the floor, then falling back. This matches the positions the solver produced. A different symptom, a late one-step jump, also occurred at 30 FPS. One 120 FPS run moved a centre 31.6 cm at 1.10 s. The other never moved a centre more than 8.7 cm in a single update. These observations distinguish the repeatable early rebound from sporadic late motion.

### Which instructions move the body?

1. At `0x7DAEF`, save both ends of each joint by body ID. In the world solve at `0x75640`, sample the same centres at `0x75696`, `0x7569D` and `0x756CA`. They stayed at their input positions through constraint preparation. The displacement appeared across the call to `0x76860`, which visits bodies via `0x77910`. The end-of-solve positions matched the post-integration positions.
2. Break at `0x779D9` before the packed additions. ESI identifies the body. XMM2 holds its centre. XMM3 comes from the per-body solver record at EDI + 0x10. XMM0 includes incoming linear motion, impulse and the term at EDI + 0x00. Add their XYZ lanes to reproduce the next centre. The two additions precede the position stores at `0x77A0A`–`0x77A1A`.
3. On an uncapped first step of **0.216 ms**, body 33 moved **5.06 cm**. The incoming linear-plus-impulse magnitude was 0.047 mm. XMM3 contributed +38.19 mm on Y and XMM0 contributed +11.58 mm on Y. At 120 FPS the corresponding vertical terms were +41.48 and +17.18 mm over 8.33 ms. The direct displacement term stayed centimetre-sized as the step shrank.
4. The linear limit at `0x77E74` is applied after writing position. The next sample's largest stored linear displacement divided by its own step was 6 m/s in the uncapped runs. Dividing the first centre jump by 0.216 ms would give about 234 m/s, which conflates positional correction with carried velocity. The two are separate.

In the 30 FPS control outlier, the two solver contributions had a different balance. The incoming motion plus impulse measured 3.19 cm, XMM0 reached 55.52 cm and XMM3 measured only 0.80 cm. The large jump was already present in XMM0 before position integration. Investigate that path separately from the sustained upward rebound.

### Which constraints write those terms?

The USA executable separates direct pose corrections from motion that can carry into the next update. The following is a static trace of the instructions around the measured sites.

At `0x75650` and `0x75657` the world prepares contacts and active joints. The counts at world offsets `+0x30` and `+0x38` select the contact-only (`0x76890`), joint-only (`0x76BD0`) or combined (`0x76F20`) solve. In the combined path, each iteration processes 0x100-byte contact rows then 0x180-byte joint rows. Both index the same 0x40-byte body records using the body ID. The integrator reconstructs that address at `0x77920`–`0x77938`.

| Body record | Contact stores for A / B | Joint stores for A / B | Use in integration |
| --- | --- | --- | --- |
| `+0x00` | `0x77154` / `0x771D3` | `0x773FD` / `0x7749A` | Linear motion, part of XMM0 at `0x779D9` |
| `+0x10` | `0x77157` / `0x771D6` | None | Direct translation, XMM3 at `0x779D9` |
| `+0x20` | `0x771A6` / `0x7721F` | `0x7747B` / `0x77515` | Angular motion |
| `+0x30` | `0x771AA` / `0x77223` | None | Direct rotation, added at `0x77A48` |

For the 38.19 mm vertical term, start with the **contact** rows. Contact preparation at `0x7AFE0` saves the signed difference of the two contact points at EBP − 0x50, accounting for which body is active. The projected separation feeds the fourth lane of the prepared row at `0x7B8A9` (row offset `+0x6C`). The solver updates the accumulated response at `0x770E2`, takes its difference from the previous iteration at `0x770E6` and broadcasts that fourth lane into XYZ at `0x770FB`. The resulting vector contributes to the direct translation stores above. The contact-only loop has the corresponding stores at `0x76AB7` and `0x76B36`.

The linear path saves XMM0 at ESP + 0xB0 before adding it to position. It reloads that value at `0x77DB6`, applies damping and tests the linear limit at `0x77E74`. The result goes to the body's linear field at `0x77F26`. The angular path uses ESP + 0xC0, the earlier limit at `0x77DFF` and the angular field at `0x77F31`. The game resets all four record vectors at `0x77F3E`–`0x77F4A`. A direct translation changes the current pose without being added directly to the saved linear term.

This narrows the initial lift to a contact contribution plus a mixed motion term. The first uncapped step was followed by a longer frame of about 3–4 ms. Incoming poses and contact counts also varied slightly at handoff. The traces do not identify the individual contact or explain the entire later arc. Joints can still change the shared motion and the next contact geometry.

## Next checks

- For the rebound, record each contributing contact's body IDs, normal, prepared fourth lane and change in response at `0x770E9`. Sum contributions over iterations for the same body and compare with XMM3 at `0x779D9`. Track the separate linear stores for the late jumps. Compare identical initial poses and contact sets before changing either path.
- For the slide, follow the movement vector from `0x1CC6AB` into the character sweep. Capture the requested displacement, contact normal, remaining distance and tangent after each hit, starting with the uninterrupted wall. Repeat at the ±3° seam and on the upper stair edge. A change to collision resolution must preserve free walking and avoid opening the blocked corner.
- For settling, compare the per-body counter at ESI + 0xAC with the sequence of over-limit resets and previous-motion comparisons. Verify that any proposed change preserves the cube's rest height and releases the body when it should.
