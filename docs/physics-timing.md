# Physics, character contacts and ragdoll timing

**Current timing.** The [physics update](../src/fixes/Physics.cpp) runs once per game frame using measured time up to six retail intervals (normally 200 ms). The solver retains split impulses, finite rotation corrections and consecutive rest samples. Fixed stepping is deferred. The experiment and its campaign results are recorded below. The split impulse tests in “Separating pose recovery from motion” compare the frame-clock fix with the original calculation on the same handoff. The earlier measurements below describe the coupled solver.

**The largest discrepancy was the upward rebound when animation hands a character over to physics.** In all three uncapped runs the highest body centre rose above one metre. At 30 FPS with console timing it stayed below 33 cm. The movement tests also separate two effects. A character can stick on a small lip at either rate, while sustained diagonal input slides the character farther along a smooth wall at high rates.

## Below 30 FPS

The old clock discarded elapsed time beyond 33.3 ms. At 10 FPS the world therefore advanced only a third of a second per second. The clock now lets a frame consume up to six intervals. A longer stall still discards time. At 4 FPS, the game clock advanced 1.600 s in 2.000 s and returned to real time on recovery to 10 FPS. The first sample starts at one interval, and console timing keeps its original step. Debris, sound delays and rest counters consume whole intervals with fractional carry, saturating at expiration or the sleep threshold.

Changing the clock alone let a falling box pass through the floor. On long updates the following order matters.

1. Rescale the active bodies, then fold pending linear impulses into their motion. The fixture bounds at `0x7C409` and relative travel at `0xA1852` both read this motion. Waiting until integration at `0x77910` hides this frame's gravity from both tests. Skip the retail distance clamp at `0xA1928` for these frames only.
2. Let predicted contacts use the free distance before applying restitution. For a fixed surface, exclude the current gravity increment from incident speed and suppress a rebound whose upward speed cannot survive one gravity increment. Pose recovery for both joints and contacts stops at 100% of the error. Previously it reached 125% at 12 FPS and 250% at 6 FPS.
3. Integrate once. In free flight, `n` undamped retail updates contribute `n(n+1)/2` increments of gravity to displacement. Moving at the final velocity for the entire update would contribute `n²`. Correct only free displacement, keeping the final velocity and any constrained solution intact. The solver still samples contacts once per update. Damping, rotation, multiple impacts and changing constraints can give different trajectories from repeated 30 Hz updates.

In a Linux Release run on BLACK USA, the campaign timer advanced 5.000 s in 4.996 s at 10 FPS and 4.800 s in 4.813 s at 5 FPS. On Checkerboard, the test dropped a 0.8 m cube with its centre at 1, 2, 3, 4, 5, 6 and 8 m at each of 5, 6, 8, 10 and 12 FPS. All 35 drops reached the floor. The lowest sampled centre was 0.399 m (floor contact at 0.400 m). A separate 8 m control at 30 FPS still dipped to 0.272 m before recovering to 0.400 m, also observed in three runs with the original contact reach. This checks collision detection in the running title. Offline replay only has the contact rows present in its capture.

For a rate transition test, capture a cube just as it meets the floor. Select its connected bodies with `--island=ID` so the height measurement excludes the player. Run `bPhysics capture.json --island=ID --hz=5,6,8,10,12,15,20,24,30,60,120,240 --steps=1200`. With four floor contacts each, seven captures taken between 5 and 30 FPS stayed within 0.2 mm of the expected height.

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

### Arm snaps at 30 FPS

**An angular limit can ask for a very large correction in one update.** It happens with console timing too. The arm can turn through most of a half turn and reverse on the next update. In the 60 Hz recording of the 30 FPS run, successive pairs of frames show the same pose. Compare distinct game updates around 21:19.18–21:19.22, a few seconds after the cube at 21:15. There is also a reversal near 18:09.10 with console timing.

The following tests repeated the Checkerboard handoff offscreen at 960 × 540 and 50% render resolution with bRunner `6684f0e` and bFoundry `2b81ca4`. Update 1 is the first solve with twelve joints. Joint indices start at zero. Follow the links in each capture since allocations can change the body IDs. In these runs the affected chain was 29 → 31 → 34 → 38, connected by joints 1, 4 and 8.

1. At `0x7DAEF` record the bodies, linked joints, both local frames, material parameters and unprepared contacts. At `0x7565C` record the two row arrays, body accumulators and iteration count. Retain the original inputs to each update separately.
2. During joint preparation at `0x785F0`, identify the output row from the pointer at ESP + 0x48. In the type 2 path, `0x7918F` divides XMM0 by XMM4 to find a swing bound. The type 1 twist path at `0x792AE` divides XMM6 by XMM0. Capture the low lanes immediately before each division. At `0x7932E`, read the three lower and upper bounds at ESP + 0x60 and ESP + 0x80. This includes any scaling by the frame clock at `0x79327`.
3. Sample both active bodies after each row at `0x77230` and `0x77520`. Subtract the last snapshot of **that body**, including changes from other rows. Sum over all ten iterations. Check the result against the integrator at `0x779D9` and the pose at `0x756CA`.

On update 12 at console timing, joint 4 requested a lower bound of **20.087**. The last link passed the correction on to body 38. Its centre started 8.00 cm above ground. The motion term moved it down 12.65 cm and the direct floor correction raised it 0.39 cm. It finished 4.26 cm below ground. The following update lifted it back above ground. The distance between the two ends of joint 8 increased from 1.6 cm to 18.0 cm. Limiting the velocity saved for the next update comes too late to prevent this reversal.

#### Replaying the same update

Run the original USA image's arithmetic routines as 32-bit x86 code on the captured inputs. With the observed x87 control word `0x007F`, contact preparation (`0x775C0`), joint preparation (`0x77560`), the combined solve (`0x76F20`) and integration (`0x76860`) matched bJIT bit for bit over all 50 active console-timing updates. This includes all 1,950 ragdoll position components and the final rotations. Each update starts from its own capture. This checks the solver independently of translation, while leaving the earlier animation and handoff outside the comparison. A second game run with `--magnum=off --translation-rules=off` also reproduced the same row history and movement.

For a single-variable test, restore the prepared rows before each replay. Set only the indicated axis's two angular response terms to zero in the copy of that row. For axis index i, these are the floats at offsets `0x8C + 16i` and `0xA0 + 4i`. Leave the other axes and all other joints in place. For a separate control, restore the unmodified joints and run the joint-only solve without contacts. The last three columns give the total distance body 38 moved in that one step.

| Timing and update | Joint and axis | Division before rate scaling | Original | Axis neutralized | Contacts removed |
| --- | --- | ---: | ---: | ---: | ---: |
| Console 30, 6 | 1, swing | 1.7809 / −0.081771 | 13.61 cm | 7.62 cm | 24.28 cm |
| Console 30, 12 | 4, twist | 0.5344 / 0.026606 | 17.96 cm | 1.61 cm | 18.73 cm |
| Frame clock 30, 8 | 1, swing | 0.3061 / 0.002669 | 71.53 cm | 1.83 cm | 107.50 cm |
| Frame clock 120, 207 | 1, swing | 0.0286 / 0.000720 | 6.94 cm | 0.03 cm | 10.89 cm |

Small changes in pose change the divisor. A near-zero divisor with a finite numerator produces a large bound even with correct arithmetic. At 120 FPS the frame clock reduced the quotient from 39.72 to 9.94, still enough to produce a snap. The initiating joint varies. Looking only at the final link or the subsequent ground contact misses the cause.

#### Finite rotation experiment

A separate test mod changed the two calculations only when a limit was already violated. For the active angular axis let x be the current projection, y its derivative and t the target. For swing, x is the first diagonal element of the relative rotation matrix at ESP + 0x2C0. For twist it is the sum of the other two diagonal elements at ESP + 0x2D4 and ESP + 0x2E8. At the divisions above, the numerator is t − x and the divisor is y.

The test solved `x cos(θ) + y sin(θ) = t` along the direction of increasing projection. The trial correction had the sign of y and magnitude `atan2(|y|, x) − acos(clamp(t / hypot(x, y), −1, 1))`. If the target exceeded the reachable projection this stopped at the maximum on that axis. The original branch for zero derivative, subsequent frame scaling, contacts, iterations and integration stayed in place. No joint was disabled.

| Timing | Largest step of body 38, original → trial | Largest orientation change across all 13 bodies, original → trial |
| --- | ---: | ---: |
| Console 30 | 17.96 → 3.58 cm | 157.6° → 64.6° |
| Frame clock 30 | 71.53 → 3.57 cm | 176.7° → 64.6° |
| Frame clock 120 | 6.94 → 1.68 cm | 140.7° → 13.9° |

The console pair had identical body data at handoff. The frame-clock runs had slightly different steps and poses. Each cell compares one run per condition, over the active updates recorded in the first 2.5 seconds. Orientation changes use the shorter angle between consecutive normalized quaternions. The console trial still had a 10.6 cm first-step movement of body 29. The trial is diagnostic and has no effect on normal playback.

#### First-step lift

The initial lift survives the angular experiment. In an uncapped 0.242 ms first step, bodies 34 and 33 started with a signed separation of −51.86 mm along the contact normal (0.292, −0.950, −0.108). Summing changes to body 33's direct Y translation over ten iterations gave +38.154 mm from row 20 and +0.006 mm from row 21. Both rows pair those same bodies. Together they account for XMM3's +38.160 mm. With the trial calculation the first step took 0.223 ms and those rows still produced +38.159 mm. The first lift here comes from self-contact. The next section follows the same pair by joint links as the body IDs change between runs.

### From the first contact to the rebound

**The floor supplies the net upward impulse.** Self-contact moves individual bodies apart and changes how they load the floor. The jump continues after the initial overlap clears. In one uncapped run the centre of mass rose 52.36 cm in 212 ms. Direct position corrections accounted for 2.10 cm of that rise. The rest came through the motion term.

Repeat the Checkerboard setup above with bRunner `7fec1ae` and bFoundry `980fc52`. These offscreen runs used 960 × 540 at 50% render resolution. Record at least 480 ms of simulated time. For each step compute the centre of mass of the 13 linked bodies using the reciprocals of the inverse masses in the prepared joint rows at +0xEC and +0x13C. Count each ID once. Divide each body's saved linear displacement by that step's duration before averaging velocities. The last column is an absolute height above the floor.

| Timing | Upward speed after update 1 | Rise of centre of mass to peak | Highest individual centre |
| --- | ---: | ---: | ---: |
| Console 30 | 0.315 m/s | 3.44 cm | 0.318 m |
| Frame clock 30 | 0.324 m/s | 3.45 cm | 0.319 m |
| Frame clock 120 | 0.852 m/s | 9.88 cm | 0.487 m |
| Uncapped, three runs | 3.43–3.46 m/s | 44.90–52.36 cm | 1.283–1.322 m |

#### Before contact generation

The USA handoff at `0xDF31A` calls `0xDF080`. It constructs the assembly and calls `0xDEF30` to populate 13 fixtures from the animation transforms. The call at `0xDF32A` registers the assembly in mode 4. Compare the **body centres** just after registration of the bodies at `0x7C566`, at wake (`0x7BF24`), before pair generation (`0x7DAE0`) and at the first solve. In the instrumented registration run all 13 positions agreed to within 0.001 mm. Fixture origins and body centres can differ.

In the 2,734-step uncapped trace the IDs were 28–40 and the fixed floor was 11. The deepest floor contact on body 29 started 61.04 mm below the plane. The anchors of joint 1 were already 22.39 cm apart. The game starts solving a pose with both floor penetration and mismatched anchors.

#### Accounting for vertical motion

Capture the unprepared contacts at `0x75650`, prepared rows at `0x7565C`, solved rows and accumulators at `0x75696` and integrated bodies at `0x756CA`. The change in each row's accumulated response across all iterations gives its net contribution. For contacts use +0x50 with the three response vectors at +0x70, +0x80 and +0x90. The fourth lane acts along the first vector for direct correction. For joints use the first three lanes at +0x80 with vectors at +0xB0, +0xC0 and +0xD0. Multiply by inverse mass, adding for A and subtracting for an active B. Sum by body before weighting. All contact and joint sums agreed with the measured linear and direct accumulators within 0.001 mm. Replaying the original 32-bit combined solve from each update's inputs matched all 13 accumulator records byte for byte across 8,113 baseline updates.

1. In the first **0.189 ms** step the overlap of bodies 33 and 32 moved body 32 up 38.16 mm directly. Their signed separation on successive updates was −51.87, −22.00, −2.02 and +0.01 mm. The pair's direct lift on body 32 fell to 9.90, 0.63 and 0 mm. Internal contributions cancel in the mass-weighted sum before individual limits.
2. Floor contacts added **4.08 mm of linear displacement** to the centre of mass in that first step. Dividing by the short step gives +21.61 m/s before damping and limits. Rows 23, 33 and 15 on bodies 33, 28 and 35 accounted for +11.01, +5.44 and +3.68 m/s respectively. The centre of mass left the step at **+3.46 m/s**. The 19.55 mm direct correction is separate. The following step lasted 3.108 ms and started with that same +3.46 m/s after rescaling.
3. During updates 8–82, ending at 19.90 ms, the floor supplied a further +3.67 m/s before damping and limits. Bodies 37, 35 and 39 accounted for nearly all of it. On update 41, joint 8 pulled body 37 down by 0.70 m/s while its floor contact pushed up by 0.65 m/s. The other end of the joint received the opposite impulse. The centre of mass was still rising at 3.95 m/s at 49.89 ms, slowing to 0.31 m/s by 199.89 ms.

#### Controlled checks

With the same first-step inputs, omit the fixed rows in an offline replay. The pre-limit vertical speed falls from +21.60 to −0.008 m/s. Omitting only self-contacts leaves +5.14 m/s. These are separate re-solves. Removing a row changes the reactions at the other rows.

The following checks each used a separate uncapped run. They isolate effects and do not change normal play.

| Test | Vertical speed after update 1 | Rise to peak from that run's start |
| --- | ---: | ---: |
| Lift all fixtures 6.5 cm before registration to clear the floor | −0.020 m/s | 35.57 cm |
| Scale positive contact separation corrections in both targets by the console step fraction | +0.544 m/s | 52.84 cm |
| Separate direct correction from motion in the combined solver | +0.459 m/s | 22.51 cm |
| Finite rotation experiment alone | +3.480 m/s | 55.23 cm |
| Separate correction and use finite rotation | +0.257 m/s | 54.95 cm |

For the separation test subtract the positive penetration term at +0x6C from +0x60, retain +0x6C, and omit the addition of direct correction into relative motion at `0x77020`. In the last run the centre of mass reached +4.12 m/s by 50 ms as the floor continued to supply upward impulses. With separation alone, also suppressing the joint anchor error at `0x78B17` and zeroing the six prepared angular targets reduced the rise to 2.08 cm. That control sacrifices joint behaviour. It shows why a test must follow the coupled joints and floor contacts for the full rebound. Neither a smaller first movement nor the finite rotation change establishes a fix.

### Swapping poses at the handoff

**Two contacts can launch the ragdoll without any joint response.** The animation supplies a pose that intersects the floor and itself. At small steps the contact solve turns some of that overlap into motion. The joints then press bodies against the floor again. This test isolates the rebound in Checkerboard. The angular reversal at 30 FPS and the character sweep are separate cases.

Repeat the offscreen setup above with bRunner `b6deff5` and bFoundry `b3e5292`. At `0xDEF60` read the fixture index in EBX and the animation slot in EAX. At `0xDEF86` EAX holds the bone index. At `0xDEF90` it points to that bone's matrix. For the first template the 13 indices were `8 5 20 19 15 20 19 4 3 22 21 7 6`. The repeated indices come from the game's slot selection at `0xDEF43`–`0xDEF60`.

Read the actor transform via the second argument at `0xDF02E`. With row vectors, compute `fixture = bone × actor` and `centre = inverse(offset) × fixture`. Use identity for a missing offset at fixture +0x50. Check the fixture at `0x7C538` and the centre via EAX at `0x7BA53`. The independently computed position components agreed within 0.001 mm in both original runs. The centre translations reached the first solve bit for bit.

At `0x7860E` transform the two local anchors at EDI +0x20 and +0x40 by their respective centre matrices. This predicts the 22.47 cm separation of joint 1 in the console pose and 22.39 cm in the uncapped pose before the first iteration. The other large gaps were at joints 2 and 3. Agreement through the transfer leaves open whether the source animation and the physics skeleton fit each other correctly.

In a separate run, replace only the XYZ lanes of all four rows of each fixture matrix at `0x7C538`, before body registration. Keep the receiving run's clock, incoming motion, gravity and contact generation. Check all 13 initial positions and quaternions and the 12 pairs of prepared anchor offsets against the source capture byte for byte. Measure the rise of the mass centre over at least 480 ms.

| Source pose | Console 30 | Frame clock 120 | Uncapped |
| --- | ---: | ---: | ---: |
| Console 30 | 3.44 cm | 9.54 cm | 54.32 and 63.34 cm |
| Uncapped | 2.78 cm | — | 34.97 cm |

The timing effect survives both swaps. The two uncapped repeats also show why the peak from one run is an unreliable measure of a fix. With the console pose, 34 of the 38 contacts involving the chain matched across rates in body order, contact points and normals. Only the three motion targets at +0x60 through +0x68 differed in these prepared contact rows. Four extra rows at 30 FPS had positive gaps of 50–65 mm. One of those rows produced a response.

#### Reproducing the initial kick with two rows

Use the first update of the 54.32 cm run. Its step lasted 0.202 ms. Keep one contact between bodies 33 and 32 (46.23 mm overlap, normal Y = −0.914), then the contact between 33 and floor 11 (5.54 mm overlap, normal Y = +1). These were rows 20 and 22 counting from zero. Row 21 duplicated row 20. The example needs only one copy.

Replay the original contact-only routine `0x76890` with zero accumulators and no joints. To isolate penetration, copy +0x6C into +0x60 and zero +0x64 and +0x68 in each prepared row. This removes incoming motion from the targets. Compare the two vertical terms of the 13-body mass centre before integration or speed limits. Restore the inputs for each solve.

| Contact inputs | Motion after 10 passes | Motion after 500 passes | Direct correction after 10 passes |
| --- | ---: | ---: | ---: |
| Both, original friction | +2.257 mm | +1.794 mm | +2.615 mm |
| Both, zero +0x3C and +0x4C on both rows | +0.037 mm | <0.001 mm | +2.615 mm |
| Both, all four targets zero | 0 | 0 | 0 |

Either row alone gave less than 0.001 mm of vertical motion at ten passes. The contact solve adds the direct correction to relative motion at `0x76980` (`0x77020` in the combined solve) before projecting onto the normal and tangents. Friction acts on that combined motion. The resulting linear term survives separately from the direct translation. Increasing iterations leaves a residual even in this two-row example. Removing friction globally would also change ordinary sliding and resting contacts.

#### Following the second push

Run the game again with the console pose and uncapped timing. Each control below changes one part of the solve in the test process. Starting the same pose 1.5 m higher left the chain clear of fixed contacts for the first 50 ms and it fell immediately.

| Control | Upward speed after update 1 | Speed near 20 ms | Rise to peak |
| --- | ---: | ---: | ---: |
| Combined solve | 2.01 m/s | 4.37 m/s | 54.32 cm |
| Select contacts only at `0x7566D` | 2.19 m/s | 1.79 m/s | 17.42 cm |
| Zero all six angular response terms per joint | 2.06 m/s | 2.23 m/s | 21.41 cm |
| Use 50 passes at `0x76F44` instead of 10 | 1.75 m/s | 6.00 m/s | 67.01 cm |

To separate joint effects from changes in frame time, replay each recorded update from its own inputs. On updates 10–82 of the first run, the summed upward speed contribution from the solver before limits was 2.90 m/s. Zeroing the angular response terms of **joint 1** (30–28) alone reduced it by 1.08 m/s. For **joint 6** (35–29) alone the reduction was 0.83 m/s. Axis 1 was the largest contributor in both. The repeat gave reductions of 1.12 and 0.84 m/s over the corresponding interval. These sensitivities overlap. They cannot be added or treated as a prediction of the next pose.

### Veblensk comparison with xemu

**The original game can reverse a limb well into a fall.** In xemu 0.8.140, one ragdoll kept the same 13 body IDs for 46 samples. At the end of the chain 84 → 152 → 97 → 110, body 110 turned 69.4° on transition 40. Its next three vertical displacements in world space were **+3.77, −4.86 and +5.43 cm**. Relative to body 84 they were +3.49, −4.21 and +5.52 cm. A viewer who missed the lowest pose would see only a 0.57 cm rise across the last two steps.

Use the same USA disc image in xemu and bRunner with `--console-timing`. Start Veblensk City Streets on Easy and observe the opening encounters without attacking. Read the prepared joints and incoming bodies before the solve at `0x7567D` or `0x75686` in xemu and `0x7565C` in bRunner. Both reported 33.33 ms physics steps. Track the 12 joint links across consecutive samples. Require at least six samples and initial anchor separations below 1 mm on joints 0, 4, 5, 8, 9, 10 and 11 to exclude partial starts. Count the first transition between recorded poses as 1.

| Capture | Tracks | Largest initial anchor gap | Largest rotation in one step | Largest rotation after step 4 |
| --- | ---: | ---: | ---: | ---: |
| Unmodified game in xemu, three starts | 13 | 21.4 cm | 120.8° | 69.4° |
| bRunner, one start | 8 | 24.8 cm | 77.0° | 77.0° |

Each column gives a maximum across the recorded tracks. The shorter bRunner run repeated the first five tracks and is excluded. These samples cover different impacts and durations. Debugger stops affect presentation, so the traces cannot tell how often a player sees the reversal or whether either runner shows it more often. Neither campaign sample reached the 157.6° Checkerboard turn.

For the closest pair, subtract the first body's position and fit one yaw rotation to all 13 starting centres. Keep that rotation fixed. The root-relative RMS difference grew from 0.02 mm initially to 53.09 mm after one step and 82.63 mm after five. The roots started 54.5 cm apart in the world. The first solve had 30 contacts in xemu and 28 in bRunner across the whole world. A matching pose alone does not isolate a solver difference. Compare the contacts involving the chain and their order before attributing that divergence to translation or timing.

## Native constraint passes

In normal frame timing, [bFoundry](../src/fixes/ConstraintSolver.cpp) replaces the contact-only, joint-only and combined loops. The [native solver](../src/fixes/ConstraintPass.cpp) borrows the prepared rows and response pool for one call. The title retains its dispatch order, iteration count and row order. Console timing retains the original loops for comparison.

The fidelity check uses the original USA loops as the reference. Capture the rows and response pool at `0x7565C`. Replay each input separately in all three modes, keeping the original number of iterations. Compare the complete pool and both row arrays after each solve, including the fourth lanes. All 8,268 comparisons matched exactly across 15 console steps, 58 steps at 120 FPS and 2,683 uncapped steps. In the integrated test, instruction counters inside the guest loops stayed at zero while contact and combined dispatches continued. See [the regression tests](../tests/ConstraintSolverTest.cpp) for asset-free examples.

For timing, measure from the dispatch at `0x7565C` to `0x75696`, restoring identical inputs outside the timed region. These Linux release measurements include the call and probes. Run both orders, discarding the first 128 of 2,048 samples per case. Each table entry gives the two medians in microseconds for ten passes. The empty dispatch took 0.05–0.09 µs.

| Contact rows | Joint rows | Original through bJIT | Native including hook |
| ---: | ---: | ---: | ---: |
| 1 | 0 | 0.200 / 0.220 | 0.220 / 0.180 |
| 4 | 0 | 0.722 / 0.621 | 0.621 / 0.561 |
| 44 | 0 | 5.401 / 5.270 | 4.589 / 4.589 |
| 0 | 12 | 1.492 / 1.413 | 1.293 / 1.242 |
| 44 | 12 | 6.743 / 6.713 | 5.852 / 5.821 |

The combined solve took about 13% less time. One contact was within the variation between runs. These timings exclude detection, preparation, integration and gameplay callbacks. The original rebound remains reproducible because this port preserves the response to penetration and friction.

## Native body integration

In normal frame timing, the [world pass](../src/fixes/Physics.cpp) at `0x76860` follows the active list once. The [integrator](../src/fixes/BodyIntegrator.cpp) advances each pose, rotates the inverse inertia tensor, damps and caps the retained motion, updates sleep and resets the accumulators. It preserves the separate direct corrections, the summation order and the console-rate sleep decision. The previous implementation hooked damping, both speed limits and the conditional increment inside each body update. A single function hook now handles the whole list. With `--console-timing` the original guest code still runs without those rate adjustments.

For a parity check, capture every linked body at `0x75696` and `0x7569D` with the original guest integrator and existing frame-rate corrections. Save its response, material coefficients, step share, scaled rest limit, rest decision, maximum count and gravity. Replay the new integrator once per input. All 176 body bytes and 64 response bytes matched for every sample, including 17,872 with a nonzero final rest count.

| Frame cap | Original samples replayed | Live native samples |
| --- | ---: | ---: |
| 30 | 966 | 979 |
| 120 | 3,840 | 3,867 |
| Uncapped | 80,007 | 80,014 |

The live native runs used the same 13-body starting pose on Checkerboard. The guest body probe at `0x77920` received no hits. The combined solver replay still matched on all 2,832 captured ragdoll steps. The centre of mass rose 4.3 cm at 30 FPS, 9.5 cm at 120 FPS and 58.0 cm uncapped over the first half second. These are individual variable-step runs. Preserving the math also preserves the rate-dependent rebound.

### Cost of integration

In Linux release builds, time `0x75696` through `0x7569D`. Restore each run's original bodies and responses outside the timed region. Cycle through prefixes of one, four and all 18 bodies, ending each list at the original sentinel. Use 2,048 samples per size and discard the first 128. The two 120 FPS comparisons ran in opposite orders. Each entry shows median microseconds including dispatch and timing probes. The final column is a separate 30 FPS control with the original time step and all rate fixes off.

| Bodies | Guest with rate hooks | Native with rate adjustments | Console timing |
| ---: | ---: | ---: | ---: |
| 1 | 0.281 / 0.351 | 0.080 / 0.070 | 0.170 |
| 4 | 1.002 / 0.791 | 0.151 / 0.140 | 0.300 |
| 18 | 2.535 / 2.605 | 0.521 / 0.511 | 0.892 |

### How much of the frame could a fixed step save?

Measure live updates separately from the repeated-input benchmarks. Time from `0x7DAB0` through the tail call to `0x75640` ending at `0x756CA`. Count `0x1F11D3` independently. The call at `0x1F11D8` returns before this work takes place. Use the interval between consecutive pass starts as the frame duration only after checking that each interval spans one frame. For the two new runs there were 3,194 and 3,119 passes in half a second each, exactly one per observed frame. All had 18 bodies and 12 joints. Contact counts varied with the trajectory.

The following are Linux release, headless, uncapped Checkerboard runs. Use the same initial pose, run the builds in opposite orders, discard the first 10 ms and exclude the final incomplete interval. Times are medians in microseconds. Shares are summed durations divided by summed frame intervals.

| Path | Frame interval | Dynamics | Solve and integrate | Dynamics share | Solve and integrate share |
| --- | ---: | ---: | ---: | ---: | ---: |
| Previous frame-rate hooks | 153.06 / 150.00 | 29.75 / 29.26 | 6.35 / 6.49 | 18.77% / 18.86% | 3.97% / 4.17% |
| Native passes | 145.29 / 146.46 | 26.78 / 26.99 | 3.50 / 3.47 | 17.63% / 17.76% | 2.39% / 2.38% |

The interval before row preparation alone accounts for 11.2–11.9% of frame time after the port. In a separate run with probes around each call, contact generation at `0xA1AA0` took a median 11.64 µs, the largest individual stage. Advancing just the solve and integration less often would still pay for those contacts every frame. Row preparation and gameplay callbacks also need a consistent time base.

Even eliminating the entire measured dynamics interval would give about 21–22% more throughput at unchanged cost elsewhere, using `1 / (1 - share)`. This is an optimistic bound for this fixture. A real schedule must still pay for simulation ticks, synchronization and presentation. These measurements do not predict rendered mission FPS or cover the separate character movement sweep.

## Contact preparation

At `0x775C0` the title converts each 256-byte raw contact into a prepared row in the same storage. The [native pass](../src/fixes/ContactPreparation.cpp) preserves the following details of `0x7AFE0`.

- If both bodies participate, add their angular contributions component by component before the effective mass reduction. If only B participates, exchange the anchors and body references, negate the normal and first tangent, and preserve the bitangent.
- The effective mass uses the packed reciprocal instruction at `0x7B7B8`. Its rounding affects the response across iterations.
- The normal correction uses the gap projected in X, Z, Y order. At `0x7B866`, the low lane of `SHUFPS XMM1, XMM0, 1` comes from the old XMM1. This selects the Y product of signed restitution and relative movement. With a purely horizontal normal this term vanishes. Preserve this distinction when isolating the source of energy in the solver.

Capture the unprepared contacts and their two bodies at `0x75650`, then read the same slots at `0x75655`. For the USA release, all 256 bytes matched on 539 console samples, 1,791 at 120 FPS and 64,020 uncapped. A separate 32-bit replay of the original routine varied the two participation bits and retained flags on 10,000 inputs. All 30,000 outputs matched, including 10,000 where only B participated. The new game runs processed 68,012 sampled rows at 120 FPS and uncapped without reaching the probe inside the old builder.

Measure from `0x75650` through `0x75655`, restoring prefixes of the first 44-contact ragdoll update outside the timed section. Median nanoseconds across two opposite-order comparisons of 2,048 calls each, excluding the first 128 per size, include dispatch and the probes.

| Contacts | Original | Native |
| ---: | ---: | ---: |
| 0 | 40 / 30 | 50 / 60 |
| 1 | 50 / 50 | 70 / 71 |
| 4 | 110 / 110 | 120 / 120 |
| 32 | 591 / 591 | 521 / 531 |

The single hook costs more than the guest loop on short lists. Grouping preparation with the solve would require preserving the dispatcher's independent post-processing and other callers.

## Joint preparation

At `0x75657` the world walker `0x77560` clears the two counters and visits the intrusive list. Each link with at least one active body contributes a row at a stride of 384 bytes. With frame fixes, one world hook replaces that loop and the six separate instruction hooks inside `0x785F0`. Console timing keeps the original loop.

- Compute the two anchor displacements in world coordinates. Their predicted separation includes the relative motion of the anchors. Scale only the difference between that prediction and the motion by the step share.
- Compose the angular frames separately. The relative quaternion is the **fourth column** of the matrix at `0x78848`. The swing dispatch at `0x78E77` and twist dispatch at `0x79045` determine which axes are locked and which side of a limit needs correction. Retain the original derivative divisions, including their behavior near zero.
- Preserve link order for the coordinates. If only B participates, put it first in the output, then reverse and negate each interval. For a fixed partner preserve its unused scratch lanes. The third rotational response is split across three fourth lanes.

To compare on the USA release, capture both bodies, frames, limits, flags, step share and old destination at `0x75655`. Compare the levers, bases and limits against the scratch vectors at `0x795A1`, then compare the entire row at `0x7565C`. All 420 console, 1,632 at 120 FPS and 44,004 uncapped captures matched exactly. An independent 32-bit run of the original builder varied five swing selectors (including the default branch), three twist selectors, flags, widths and all three active-body combinations over 810 inputs. All 36,450 rows matched. Subsequent game runs visited the native builder for 45,660 sampled rows, with zero calls inside the guest builder. A console retest still visited the guest builder for all 420 sampled rows.

For timing, alternate the empty world and its first twelve active ragdoll links, keeping poses unchanged. Time from `0x75655` to `0x7565C` in a Linux release build, including probes and dispatch. Discard the first 128 of 4,096 samples per size. Repeat in reverse build order. Median durations in nanoseconds follow.

| Active links | Previous frame fixes | Native |
| ---: | ---: | ---: |
| 0 | 80 / 30 | 51 / 40 |
| 12 | 3,317 / 3,306 | 1,032 / 1,032 |

The 12-link pass took about 69% less time. These are isolated preparation times. No change to correction math or frame scheduling was evaluated here.

## Where repeated contacts enter the solve

**Duplicate contacts are present with console timing.** The repeats begin when a single assembly is compared with itself, before the game computes contact normals. They do change the result, but removing them alone increased the initial uncapped rebound in the test below.

In the USA release the step at `0x7DAB0` updates broad-phase links, collects candidates at `0x7CA50`, updates body activity and calls `0xA1AA0` at `0x7DAEA`.

1. The two fixture loops in `0x7D6F0` each start at zero. When the assemblies match, `0x7D78A` selects the assembly exclusion table. The loop rejects identical fixture indices at `0x7D805`, checks exclusions and activity, then tests bounds. Both orders of an eligible pair can reach `0x7D886`. Each call to `0x7C1C0` adds a node to **both** fixture lists.
2. At `0x7CB45` the walk follows the paired node and skips partners already visited. Two links to the same unvisited partner still produce two entries. The two stores at `0x7CBB6` and `0x7CBB8` preserve the same order for both. At the first console update, fixture indices 21 and 22 reached the insertion call in both orders. The walk visited 22 with partner 21 twice, yielding body IDs 39 and 40 twice.
3. For every eight-byte candidate, `0xA1AC4` calls `0xA1800` to build contact groups. The kind-five path calls `0x70C70`, while other shapes use `0xA11A0` after filtering. At `0xA1ACC`, `0xA0E40` consumes each 0x420-byte group. Its point count is at +0x410, normal at +0x2B0 and point arrays at +0x2F0 and +0x370. Each point becomes one row, with the second fixture as body A and the first as B. Exhausting the contact pool stops the walk.

### Measuring duplicates

Replay the same 13 starting fixture transforms on Checkerboard. In a separate headless Linux test profile, record every pair, group and point before the writer, check body IDs, point coordinates and normals against the raw rows at `0x75650`, then read the four impulse lanes after solving at `0x75696`. Count a repeat only within the same update. For repeated ordered fixture pairs, compare corresponding point indices within each group. Every repeated row matched the original two points, normal, both tangents and relative motion bit for bit. The same pair producing several distinct points on a face is legitimate.

| Run | Updates | Candidates | Repeated pairs | Rows | Extra identical rows | Extras with nonzero impulse |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Console 30 | 35 | 2,002 | 506 | 1,264 | 292 | 81 |
| Frame clock 120 | 136 | 5,863 | 1,169 | 4,003 | 798 | 337 |
| Uncapped | 4,096 | 130,322 | 17,083 | 76,158 | 9,172 | 3,426 |

The three captures covered 1.167, 1.133 and 0.684 seconds respectively. All repeated pairs were between the 13 ragdoll bodies. No pair had opposing normals after aligning body order (dot below −0.95). No point went missing between generation and preparation. Maximum occupancy was 48 of 2,048 rows. These findings apply to this scene.

### Removing only duplicates

For a second set of runs, solve each captured step twice in private copies of the pools. Keep all 12 joint rows and ten iterations. First keep all contact rows, then keep only the first occurrence of each byte-identical 96-byte contact input, retaining solver order. In the full controls all 13 body responses matched the live solve byte for byte over 50, 135 and 1,025 updates respectively. Measure mass-weighted vertical velocity after damping and caps, excluding the direct position change.

| First step | Rows removed | Original (m/s) | Unique (m/s) |
| --- | ---: | ---: | ---: |
| Console 33.333 ms | 12 of 48 | +0.3149 | +0.3077 |
| Frame clock 8.333 ms | 11 of 44 | +0.8169 | +0.8131 |
| Uncapped 0.198 ms | 11 of 42 | +1.9970 | +2.1153 |

Direct centre-of-mass lift remained 18.807 mm in all six first-step solves. The repeated rows can change the distribution of impulses across a finite number of solver passes. These are independent one-step comparisons, so they cannot establish the effect on a complete fall. Leave the live walk unchanged and retain both cases for replay.

## Replaying the same contact set

Use [the debugger capture and bPhysics](debug-http.md) for controlled comparisons. The tool uses the same preparation, solve and integration code as the runtime. The six controls came from two different steps each at console timing, 120 FPS and uncapped frame time. Their 108 active body results matched. Changing a single recorded angular response caused the reference check to fail.

The first console update contained 18 active bodies and the floor. Selecting the component of body 32 left the 13 linked bodies, 38 contacts and 12 joints. Preserve that starting pose, motion, contact geometry, row order and ten passes. Change only the target frequency with frame scaling. Each row below starts again at step zero. Speeds and kinetic energies use the stored motion after damping and speed limits. Direct changes to position are excluded.

| Hz | Vertical speed (m/s) | Linear energy (J) | Angular energy (J) | Final pass max linear change (m/s) |
| ---: | ---: | ---: | ---: | ---: |
| 30 | +0.315 | 237.46 | 26.24 | 0.344 |
| 60 | +0.505 | 313.87 | 31.05 | 0.146 |
| 120 | +0.873 | 513.22 | 38.84 | 0.253 |
| 240 | +1.158 | 865.77 | 49.47 | 2.248 |
| 5000 | +1.898 | 3672.00 | 63.12 | 23.530 |

Peak spin reached 6.75 rad/s at every rate. At 30 Hz, changing only the number of passes from 10 to 100 and 500 raised upward speed to 1.060 and 3.634 m/s. The largest linear component change on the last pass also rose to 0.920 and 2.352 m/s. Extra passes did not bring this contact set to rest.

At the recorded 30 Hz and ten passes, removing the 12 repeated contacts gave +0.308 m/s. Independent runs with friction zeroed, overlap correction zeroed or link rotation freed gave +0.054, +0.065 and +0.043 m/s respectively. Each change affects how other rows respond on subsequent passes. These results isolate coupling in the first update. They do not establish that any one of those constraints can be removed safely.

### Limits of repeated updates

Two runs of 10,000 updates produced identical JSON at every step for each frequency above and for a repeating 60, 240, 30, 120 Hz sequence on the same Linux build. Only the original update has a recorded reference. Later updates transport the captured material points with their bodies, hold contact normals fixed and recompute relative motion and joint coordinates. They do not discover new contacts, change the active set or supply later game forces. The first unmodified update uses the recorded rest decision. The replay accumulates its own rest phase from zero.

A body can roll off a recorded point and end up below the original floor. Use later steps to stress the solver and test repeatability. Use live collision detection for trajectories, sliding and time to rest.

## Matched motion with live contacts

**The high-rate rise survives equal starting velocity.** It also survives a perfectly regular clock. In contrast, a large turn during the fall at 30 Hz occurs even with the original solver. Use separate tests for these two effects.

Start the Checkerboard handoff offscreen as above, using the same 13 console fixture poses. Before pair generation at `0x7DAB3`, give each body the reference linear motion scaled by the ratio of step lengths. The three displacements at the console step were (0.00046887994, −0.027777780, 0.0069146156) m. Keep the separate impulse of one step of gravity and the original zero spin. Verify the incoming position and quaternion of every body byte for byte and velocity to within 0.000001 m/s. Leave the game's contact discovery, solving and rest decisions active. The largest starting overlap was 62.89 mm and the largest anchor gap was 224.74 mm in every run.

For the constant and mixed rates, supply controlled samples to the frame clock in an isolated test build. In a separate series use the normal elapsed clock with frame caps and then without a cap. Track peak mass-weighted rise in the first 250 ms so later snaps do not count as the initial rebound. Sum the Y position response up to that peak to separate direct correction from displacement due to motion.

| Clock | Initial ragdoll contacts | First vertical speed (m/s) | Rise (cm) | Time to peak (ms) | Direct part (cm) | Motion part (cm) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Console timing, 30 Hz | 38 | 0.315 | 3.44 | 100 | 2.36 | 1.09 |
| Native, 30 Hz | 38 | 0.315 | 3.44 | 100 | 2.36 | 1.09 |
| Native, 60 Hz | 36 | 0.505 | 5.54 | 133 | 2.18 | 3.36 |
| Native, 120 Hz | 34 | 0.873 | 9.55 | 158 | 2.08 | 7.47 |
| Native, 240 Hz | 34 | 1.158 | 16.03 | 188 | 2.05 | 13.98 |
| Native, repeating 120, 60, 240, 30 Hz | 34 | 0.873 | 6.64 | 133 | 2.11 | 4.53 |
| Native, uncapped, median 0.154 ms | 34 | 1.900 | 39.41 | 192 | 1.96 | 37.45 |

With ordinary caps of 30, 60, 120 and 240 FPS, the observed rises were 3.44, 5.54, 9.55 and 15.33 cm. The uncapped run began at 0.196 ms. These are individual runs. The direction of the change is consistent across both series. The direct correction decreased slightly while the motion contribution increased.

### Matching the retail interval

Even with identical initial states and an exact 30 Hz clock, solving the scaled anchor separation as `motion + (gap - motion) * 1` rounded a value a second time. On update three, the largest difference in centre position was only 0.000015 mm. On update 20 it reached 580 mm. At one full step [joint preparation](../src/fixes/JointPreparation.cpp) now keeps the original predicted gap. Shorter intervals retain the existing scaling.

Before separating pose correction from motion, the corrected native pass matched the console-timing trace for all 80 updates with twelve active links. The byte comparison covers the duration, contact count, largest overlap and anchor gap, all 13 incoming and integrated poses, linear and angular motion, impulse, inverse mass and all four response vectors. Both paths still turned fixture 2 by 158° on update six. The stored spin limit applies after the quaternion update. Matching the original calculation removes a source of divergence without curing that instability. This control compares the two paths under bRunner. The xemu measurements above use the original Veblensk level and different contacts.

## Separating pose recovery from motion

At the first handoff, the largest overlap was 62.89 mm and the largest anchor gap was 224.74 mm. The two repeated bone choices are present before bFoundry sees the poses. In the USA title, the table at `0x28B280` marks slots 2 and 3 specially. The paths at `0xDDDE8`, `0xDE198` and `0xDE21D` map them to bones 3 and 5, also used by slots 5 and 6. Changing those indices based on the overlap alone would change the animation rig.

Two placement trials help separate bad transfer from constraint response. Translating subtrees until the anchors agreed displaced one fixture by 17.23 cm and increased the worst overlap to 81.67 mm. Repeating collision detection and constraint projection forty times before the first visible update moved one fixture by 22.73 cm and turned it by 100.6°. Both trials introduced an immediate discontinuity. The live fix keeps the original handoff matrices.

With the frame clock active, [contact preparation](../src/fixes/ContactPreparation.cpp) allows a separated pair to close its free distance. Positive overlap drives only the fourth impulse lane. A body at rest can therefore be displaced and rotated out of contact without the correction generating friction, restitution or kinetic energy. [Joint preparation](../src/fixes/JointPreparation.cpp) projects relative motion and existing anchor error separately. The orientation correction is limited in joint coordinates before mass scaling. The [iteration loop](../src/fixes/ConstraintPass.cpp) uses the same axes, inverse inertia and link order for both sets of bounds. Velocity changes accumulate in `Linear` and `Angular`. Direct changes accumulate in `Position` and `Rotation`, which integration consumes once. Each link needs 96 extra host bytes. The title pools and number of bindings are unchanged.

A full gap correction in the handoff trial moved one fixture by 12.16 cm on a single 30 Hz update. Recovering half the error per retail interval reduced this to 6.59 cm in the trial. The integrated solver applies that rate to both contacts and joints, scaled by the frame share. This is a linear fraction of the current gap, so dividing a step changes the net recovery. The guest path under `--console-timing` remains the reference. For an offline comparison use [the replay tool](debug-http.md) with `--solver=original` and `--solver=split` on the same capture.

### Live comparison

Repeat the matched handoff described above on Checkerboard with fresh contacts every update. The starting positions and orientations matched bit for bit and the maximum difference in input speed was below 0.000001 in world units per second. The table covers the first 250 ms. Rise is the peak height gain of the centre of mass. Turn and translation are the largest single-update changes among all 13 fixtures.

| Clock | Coupled rise | Split rise | Split vertical speed after first step | Largest turn, coupled → split | Largest split translation |
| --- | ---: | ---: | ---: | ---: | ---: |
| 30 Hz | 3.44 cm | 1.42 cm | −0.086 m/s | 158.0° → 16.0° | 6.42 cm |
| 60 Hz | 5.54 cm | 1.18 cm | −0.090 m/s | 63.8° → 7.5° | 3.22 cm |
| 120 Hz | 9.55 cm | 1.19 cm | −0.095 m/s | 36.1° → 3.6° | 1.59 cm |
| 240 Hz | 16.03 cm | 1.38 cm | −0.142 m/s | 30.3° → 1.8° | 0.77 cm |
| Repeating 120, 60, 240, 30 Hz | 6.64 cm | 1.21 cm | −0.095 m/s | 65.2° → 13.4° | 5.13 cm |
| Uncapped, median 0.154 and 0.159 ms | 39.41 cm | 2.24 cm | −0.123 m/s | 45.9° → 0.9° | 0.40 cm |

The uncapped centre still rose slowly to 4.23 cm at 2.92 s. At 250 ms, direct displacement had raised it by 3.69 cm while motion lowered it by 1.46 cm. The original uncapped peak included 37.45 cm from motion alone. At one second the largest split anchor gaps were 14.9 mm at 30 FPS and 13.4 mm uncapped. The change reduces the initial launch but does not make settling independent of the step duration.

A separate 0.8 m cube dropped from 4 m reached 0.4580 m on its first bounce under console timing and 0.4584 m at 30 FPS with the split solver. It left the active list after 1.57 and 1.60 s respectively. At 120 FPS the cube settled within 0.003 mm of 0.4 m but was still active after 3.52 s.

For timing, repeatedly prepare and solve the same captured world with 48 contacts, 12 joints and ten iterations. Alternate order over 60 batches of 400 updates per path, with the same initial response reset. Median times were 8.22 µs coupled and 8.98 µs split on the test host. These measurements exclude guest calls, new collision detection and integration. Old and new captures reproduced the live response and integration fields exactly. Two split replays of 10,000 updates at each of 30, 60, 120, 240, 5000 and mixed Hz produced identical output at every step. The limits on contact reuse still apply.

## Angular limits at folded poses

Limiting the scalar residual alone is insufficient. The hinge row uses a cross product as its axis. If the axes are almost parallel, the projection shrinks in proportion to the axis length while the inverse effective mass grows with the reciprocal of its square. For a pair of unit bodies with a 0.1 radian step limit, a hinge at π/2 − 0.002 radians requested **24.98 radians** of relative pose correction after ten iterations. A cone facing exactly backwards had a zero cross product and generated non-finite motion.

In the split path [joint preparation](../src/fixes/JointPreparation.cpp) uses unit directions and measures the error along the rotation arc before applying the step limit. For a component lock the relative quaternion measures a half angle. With three locks at once the shortest rotation vector supplies the error, including at a half turn where the individual component derivatives lose rank. A vanishing cross product uses an orthogonal direction from the same joint frame. Swing and twist violations use the finite projection described in the earlier experiment. Unviolated limits still admit motion within the remaining range.

With the same two unit bodies the folded hinge and reversed cone each produced 0.04995 radians after ten passes and no stored spin. A separate sweep covered 30,000 normalized orientations per swing and twist combination, including 10,000 half turns per combination. All 360,000 solves produced finite pose corrections and zero stored spin. The sample tests isolated joint bounds with zero lever arms. They do not impose a bound on an entire assembly interacting with other constraints.

On the matched live handoff, peak turns in the first 250 ms were 13.41°, 3.13° and 0.77° at 30 FPS, 120 FPS and uncapped. The corresponding rises were 1.42, 1.16 and 2.32 cm. A second set with unmodified animation poses and incoming motion reached peak turns of 13.39°, 3.01° and 0.68° over the whole active trace. The uncapped centre still drifted up to 4.01 cm at 2.62 s in this second set.

The captured reference rows remained unchanged across 36,450 original and 45,660 frame-scaled comparisons. The offline tool replayed all 14 sampled updates across capture formats 1 to 3 with exact reference checks. It uses the recorded angular calculation for that check even when `--solver=split` requests the current math for a subsequent experiment.

## Friction and sleeping

Repeat the two-contact isolation using rows 20 and 22 from a matched uncapped handoff. Clear incoming motion, leave the surface separation in place and compare the 13-body centre. After ten passes the original rows generated 2.257 mm of upward motion with friction and 0.037 mm without it. The split rows generated exactly zero motion and zero spin in both cases, at both ten and 500 passes. They still applied direct pose recovery.

As a positive control place the 0.8 m Checkerboard cube at (0, 0.4, 0). At `0x7DAB3` give it 2 m/s along X by setting its initial displacement to twice the world step. With the original materials the largest observed X positions were 10.75 cm at console timing, 10.75 cm at 30 FPS with the fixes, 13.03 cm at 120 FPS and 13.80 cm uncapped. At 120 FPS with both friction coefficients cleared on the cube's contacts, the last active sample was at 1.223 m and still moving at 1.63 m/s. Console timing with the same change also retired the moving cube, at 1.214 m and 1.62 m/s. The test does not justify changing the retail threshold. A residual difference in sliding distance remains across step sizes.

### Why a stationary cube stayed awake

Capture the body before and after integration at `0x75696` and `0x7569D`. Record the step, threshold, weighted squared motion at body +0x9C, rest counter at +0xAC, and whether this update advances the rest clock. At `0x7C8D8` the active-list pass compares the counter with the world limit of 20. On the 4 m drop with a fixed 120 Hz clock one run reached 20 in 1.275 s and another stalled at four for the full 4.4 s. After 0.8 s the latter had no threshold resets. Its maximum linear speed was 0.000047 m/s and the height error was below 0.003 mm.

The remaining motion alternated between two small values. The counter advanced once per four updates but compared the motion with the immediately preceding update. In two of the four possible phases every check saw an increase. Replaying the same 528 samples in those phases gave final counts of four and six. Comparing successive **rest samples** instead reached 20 in every phase, between 1.56 and 1.78 s. The [integrator](../src/fixes/BodyIntegrator.cpp) now retains the comparison value until that same boundary. Excess motion still resets the counter and refreshes history immediately, even between samples. The existing squared rescale keeps both samples in the same units.

Four new in-game drops at fixed 120 Hz all reached 20 in 1.56–1.62 s. The observed height error stayed below 0.003 mm after 0.8 s. Separate 30 FPS and uncapped runs took 1.83 and 1.73 s. These are measurements of an isolated cube. A chain must also satisfy the title's connected-body activity checks.

## Per-frame movement checks

At 120 FPS on Checkerboard, the fixed-step build repeated the player position in 60 of 79 consecutive intervals during steady walking. The display camera moved every frame. The first-person draw list still used the player’s unblended frame. Its model origin reached 10.05 cm from the display camera in the first 200 sampled frames.

With per-frame dynamics, the player and camera advanced together in all 81 steady intervals at 120 FPS and all 5,278 steady intervals uncapped. Median forward speed was 4.499 m/s in both runs. The first-person origin stayed within 1.55 cm of the display camera throughout both walks, including the wall test. At `0x176F63`, the second field of the first viewmodel draw entry points to a transform. Compare its translation with the display camera’s local frame. The model has its own animated offset, so the two positions need not be identical.

In two nine-second Tivliz Asylum runs at a 120 FPS cap, the player moved in 283 of 1,074 intervals with fixed steps and 1,063 of 1,067 with per-frame dynamics. In the latter run all 1,068 sampled physics durations matched the level delta. The two visible living characters also changed position more often. Their paths differed between runs, so these measurements establish update cadence only.

## Deferred fixed-step experiment

The following measurements and implementation details describe bFoundry commit `48278ab`. The experiment improved contact repeatability but left first-person and living character motion out of sync with the interpolated camera. Revisit presentation for all three together before reintroducing the scheduler.

In the deferred build, the level update used the retail interval for one complete dynamics pass. Input and camera rotation, animation, scripting, the renderer and the other level callbacks continued to run at frame rate. This is separate from `--console-timing`, which bypasses the timing fixes and native solver.

### Where the clock belongs

- At `0xDD2EE` the loader reads the duration of the loading frame. One observed value was 17.89 ms. Supplying the title's own retail interval at `0xDD2F9` lets the loader derive the step, reciprocal and gravity displacement together at `0xDD319`–`0xDD357`.
- `0x1F126A` calls `0xE0AA0` after requested character motion and before the level consumes the results. The call synchronizes registered bodies, prepares the two ragdoll slots, runs `0x7DAB0` with fresh broad and narrow phase contacts, then writes back the results and publishes impacts. Advancing only the constraint rows would reuse stale contacts.
- Accumulate the level timer's delta in retail intervals. Keep the fractional remainder across frames and discard it when the world is initialized. The frame clock caps long frames at one retail interval, so a stall cannot burst through several updates with one input sample. On intermediate frames clear the impact count at system +0x8B00. Otherwise the consumers at `0x1780BD` and `0x16C5B8` see the previous hits again.
- Initialize a new ragdoll on its handoff frame even if the next solve is later. `0xE043A` seeds motion from the character. Waiting until the next solve lets `0xDDAFF` replace the actor origin first. The velocity measurement at `0x1DFE07` then includes the change of origin divided by a very short frame duration. One delayed handoff supplied (−492.14, 113.43, 13.72) metres per step before any contact was solved. Calling the original preparation with its own started flag preserves the one-time inheritance.

### Repeatability

The Linux release ran on an isolated display. The presentation API reported 1920 × 1080 during each fall, with render scale set to 100%. Each run on Checkerboard began with the same 13-body pose and inherited motion. The title computed live collision contacts. Over the first 44 updates (1.467 s), all 654 recorded words per update matched bit for bit at 30 FPS, 120 FPS and uncapped. The peak mass-weighted rise was **1.418 cm** and the largest single body turn was **13.41°** at all three rates. In separate offscreen runs, two unmodified handoffs sampled at 120 FPS and uncapped rose **1.548 and 1.555 cm**. Those starts differed, so the byte comparison applies only to the controlled run.

The 2 m/s cube slid 10.75 cm at both 30 FPS and uncapped. A separate 120 FPS drop reached 20 successive rest samples and retired after 51 ticks (1.70 s). A debugger capture in this build recorded one whole interval per solve. The variable-rate option in [bPhysics](debug-http.md) remains an offline experiment with the supplied contact set.

### Display poses

At `0x1F1295` the player has completed the floor correction. Retain the displacement from the start of that step to the grounded endpoint. Apply its interpolated offset only to the player's render view at `0xD2F85`. A placement outside the step invalidates the old displacement. At 120 FPS the unsmoothed view repeated 60 of 79 successive positions during steady walking. With interpolation it repeated none and advanced about 3.75 cm per frame. The collision proxy still moved 15 cm per tick.

The title rebuilds the ragdoll palette at `0x1F0957`, before this frame's solve. The experimental renderer used the phase at that point, the previous skin and the current completed skin. The USA remap addresses the root at index −1 and the highest bone at 24. Two aligned title buffers stay valid for deferred drawing. The mesh descriptor at `0x1C61C5` receives the blended palette and `0x1C5B55` supplies the matching model transform. The title retains its original matrices for gameplay, bounds, velocity sampling and the next solve. Other skeleton layouts and explicit model transform overrides keep their original paths.

In the first 43 intervals between captured draws at 120 FPS, the source root repeated 32 times and the submitted root never repeated. Across 770 uncapped intervals at 1080p the counts were 759 and zero. The largest observed root displacement in the sampled X/Y plane at 120 FPS fell from 4.78 to 1.20 cm per draw. The recorded simulation was identical with and without visual blending. Interpolation presents the interval between two completed poses, so translation can trail the simulation by up to one step. These checks cover the player view and active ragdoll skin. They do not establish smooth motion for other props or independent animation paths.

The USA and European images match all 26 checked sites for the solver, timing, debris and skin paths after applying the runner's release mapping. The European image (SHA-1 `796ad8369354e48aa15644d4707dd70bd3bc3b4c`) also loaded Checkerboard and produced a live capture with 48 contacts and 12 active joints. All 22 saved solver inputs, including the two European samples, matched the reference on replay.

### Character movement on the fixed clock

Three separate quantities must agree with the step.

1. The speed ramp adds to the controller's previous local vector at `0x1CC6AB`. Preview the level clock there and apply the original increment on the frame which will solve. Updating the ramp every render with fractional increments gave a partial first acceleration, dependent on the input's phase within a tick.
2. The title projects the local input onto the character axes at `0x1CC760` and `0x1CC78E`. After contact the solved axes differ from the view. On an intervening frame `0x1F0A4E` overwrites them. The same local input (−1.51342, 4.23787) then projected to (1.60669, 4.20340) instead of (1.22585, 4.32982) in one trace. Use the solved body axes for the player's unoffset fixture between updates. Preserve the title's own projection on the first frame after the solve.
3. `0x1F0AB5` converts speed to displacement for the proxy and `0x1DFE04` converts the completed movement back to speed. Use a full interval in both directions and keep the last measured velocity until the next solve. Using the render delta for the first conversion reduced walking to 1.12 m/s at 120 FPS. Characters moving directly bypass the proxy changes.

At 1080p the 120 FPS camera advanced at 4.50 m/s in the clear. The fitted wall speed from the physics samples was 1.081 m/s. On the uninterrupted wall the two lateral speeds were +1.083 and −0.954 m/s with console timing and +1.083 and −0.953 m/s uncapped. At 1.40 s all nine seam results below agreed to the displayed precision. The headings and stick inputs are those of the earlier angled seam test.

| Right box yaw | X from −1 m | X from +1 m | X from +0.25 m |
| --- | ---: | ---: | ---: |
| −3° | 0.627 | 0.293 | 0.553 |
| 0° | 0.569 | 0.276 | 0.355 |
| +3° | 0.515 | 0.258 | 0.259 |

At the Gulag frame, the two headings were −2.91752 and −2.91760 radians. With stick (−0.48, 1), the 1.70 s endpoints differed by about 0.5 mm. Both passed. With (−0.64, 1) both caught at Z = −263.622. At the closed rear doors both reached Z = −270.586 and the X difference was under 1 mm. On a repeat at 1080p, heading −2.91710, the open-frame difference was 6.5 mm, the catch was unchanged and the closed-door difference was 1.5 mm. These are individual passes. An earlier uncapped pass with render-rate acceleration differed by about 14 cm on the open frame.

On the upper stair rail at Naszran Town both runs reached (−27.878, 2.936, −162.278). **The reversal still occurs.** After a (−0.1465, −0.0322) m horizontal step, the next step was (+0.0539, +0.0708) m on the console timing path and (+0.0183, +0.0510) m uncapped. The lower rail stopped both at (−24.008, 1.536, −163.471). Matching the cadence removes the extra sustained slide speed. The original corner response remains sensitive to the exact contact point.

## Next checks

- Compare the same bone slots, local anchor frames and handoff pose on a known earlier build before attributing the initial overlap to a regression.
- Check the angular recovery on additional campaign animations, especially simultaneous contacts with walls and stairs.
- For the slide, follow the movement vector from `0x1CC6AB` into the character sweep. Capture the requested displacement, contact normal, remaining distance and tangent after each hit, starting with the uninterrupted wall. Repeat at the ±3° seam and on the upper stair edge. A change to collision resolution must preserve free walking and avoid opening the blocked corner.
