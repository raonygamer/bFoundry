# Local debugger API

bFoundry serves one authenticated HTTP/1.1 request at a time on IPv4 loopback. It opens no socket by default. A normal launch with the endpoint enabled can inspect the game and manage translations. Add `--debugger` for instruction stops. That launch mode keeps the original instruction boundaries and disables translation optimizations.

## Connect

Use a fresh random token for each session. In a shell at the bRunner checkout, start the game and client with the same environment. The following session allows writes. Omit `--debug-write` for read-only inspection.

```sh
export BRUNNER_DEBUG_TOKEN="$(python3 -c 'import secrets; print(secrets.token_hex(32))')"
out/build/linux-release/bin/brunner.sh --debugger --gpu-threads=2 --debug-http=8765 --debug-write &
python3 tools/debug-client.py --port 8765 status
```

Wait for the listener log before the first request. Use a port from 1 to 65535 and a token of 32 to 256 printable non-space ASCII characters. A missing or invalid token or a bind failure leaves the game running without a listener. Keep the token private. Any local client with it can read guest data and, when granted writes, change game state and saved settings. Use a separate profile for experiments and unset the token afterwards.

Send `POST /v1/<command>` with `Authorization: Bearer <token>`, `Content-Type: application/json` and a byte-counted JSON object. Send `{}` for commands without parameters. Headers are limited to 4096 bytes, the body to 8192 bytes and nesting to six levels. The server rejects browser origins, upgrades and transfer encoding. It closes the connection after the response. The bundled Python client takes `key=value` pairs with JSON values, unquoted words or hexadecimal integers. The wire format uses decimal numbers.

## A stop from another terminal

Use the guest thread IDs returned by `threads`. Host TIDs in `system` belong to OS accounting. In this example 3 is the chosen guest thread.

```sh
python3 tools/debug-client.py --port 8765 threads
python3 tools/debug-client.py --port 8765 --wait pause thread=3
python3 tools/debug-client.py --port 8765 snapshot thread=3
python3 tools/debug-client.py --port 8765 --wait step thread=3 kind=into
python3 tools/debug-client.py --port 8765 resume
```

The client waits up to three seconds for a stop with `--wait`. After a pause without a thread ID, it reports the first paused thread it sees. Check `threads` for outstanding stops. Other clients and the window controls remain responsive during the wait. A wait timeout leaves the original request in effect.

### Host inspection

These operations run independently of title frames. The first system sample can return `{"sampling":true}`. Samples are collected on demand up to four times a second. Unavailable measurements are omitted.

| Command | Arguments and result |
| --- | --- |
| `status` | API version, runner version, instruction debugger and write grant |
| `commands` | Commands added by mods: `name`, whether it only `reads`, and a `summary` of its arguments and result |
| `system` | CPU percentages per logical core, resident bytes, host threads, CRT heap address and byte counts |
| `threads` | Guest thread ID, state, stop sequence and current host binding, zero outside a binding |
| `snapshot` | `thread` at a stop. Returns EIP, next fallthrough, stop reason, sequence, integer, SSE and x87 registers. XMM lanes are low to high. |
| `breakpoints` | Active instruction addresses and thread scopes, including points placed in the inspector |
| `code` | `address`, optional `count` from 1 to 128. Decodes forward from a guest instruction. |
| `memory` | `address`, optional `bytes` from 1 to 4096. Returns guest bytes in address order. |
| `functions` | Optional `query` and zero-based `first`. Returns the total and up to 128 entries with address, name, evidence and current cache state. |
| `function` | Guest `address`, optional `first`, `original` and `diff`. Returns up to 64 linked guest rows with AMD64 output and translation decisions. |
| `blocks` | Optional zero-based `first`. Returns up to 128 active translations and total count. The set can change between requests. |
| `rules` | Current T1 and T2 flags, debugger lock, rule IDs, names, owners and states |
| `physics` | Optional `ago`, zero for newest. Set `capture=true` for the full solver record described below. |

### Execution changes

Every operation in this table requires `--debug-write`. A returned `ok` reports whether the owner accepted the action. Check the stop sequence before reading the effect of a step. Threads inside host calls or kernel waits can remain pending until their next translated instruction. Pausing preserves kernel waits and suspensions.

| Command | Arguments |
| --- | --- |
| `pause`, `resume` | Optional `thread`. Omit for all threads. Resuming all releases the on-screen inspector. |
| `step` | Stopped `thread`, optional `kind` of `into`, `over` or `out` |
| `pace` | `thread` and `rate` in instructions per second from 1 through 1000000000. Resume to clear pacing. |
| `breakpoint` | Guest `address`, boolean `enabled` and optional `thread`. Use the same scope to remove it. |
| `rule` | `id` from `rules` and boolean `enabled` |
| `magnum` | Both `t1` and `t2` booleans on an ordinary run |
| `emitfunction` | Guest `address`. Emit reachable missing dispatch blocks without executing the guest. |
| `invalidatefunction` | Guest `address`. Retire dispatch and CallOriginal entries in the selected function walk. |
| `invalidate` | Existing block `entry` to retire |
| `rebuild` | `confirm=true` on an ordinary run. Retires all cached translations. Old code remains allocated until exit. |

Magnum and rule choices apply to new translations. Prefer invalidating one entry for repeated comparisons. An executing block can finish.

### Function lookup and translation history

```sh
python3 tools/debug-client.py --port 8765 functions query=FrontEnd
python3 tools/debug-client.py --port 8765 functions 'query=sig 55 8B EC ?'
```

Search accepts case-insensitive names, hexadecimal strings and libhat patterns prefixed with `sig `. Use `address` with the singular command to inspect an exact address. The index combines registered functions, the XBE entry, hook destinations and inferred relative call targets. Stripped code has no complete function table. Inferred targets can include data. A byte match can be inside an instruction. Check the code before requesting emission.

Pass `diff=true` to compare the block containing `address`. Edits appear on each owning row in `diff`. Each edit includes its `stage`, an instruction in `text`, a `sign` (`-` removed, `+` added, space unchanged) and a `host` address for live AMD64 lines. A zero host address denotes guest text or a reference instruction. T1 compares i386 input with its rewritten form. The other stages compare plain lowering after T1 with the cached bytes. A rule's first row owns its entire run. If the block has changed, read `diff_error` and request a fresh view. The service discards the comparison after the request.

The view follows direct branches and fallthrough, stopping at returns, known jump destinations belonging to other functions and unresolved indirect jumps. It leaves calls as links. `limited` indicates the 2048-instruction limit and blocks changes. `indirect` warns of unresolved branches. Cache operations affect only entries found by this walk. At most 128 missing blocks are emitted per request. Errors include the count already changed. Live gameplay can recompile a retired block immediately.

Each row includes the guest address, bytes, disassembly, direct target if known, translation entry and emitted host instructions. For a multi-instruction rule, use `owner` to locate the first row of the shared emission. A zero block means there is no cached mapping. `original=true` prefers a cached CallOriginal block at a binding. A binding alone dispatches to the host. Snapshot flags and changes describe the code at emission time. Numbered hooks show current registration state. Linked host destinations can change after sampling.

## Frame-bound operations

The following commands share F7's title-thread services. Send them while the game is running. A command is claimed at a frame boundary. The listener never asks the title to service its own resume. Calls that are still queued after 300 ms are cancelled. Game objects and slot numbers can change on the next frame. Refresh the relevant list before using an ID.

| Read command | Result |
| --- | --- |
| `mission` | Logical `level`, disc `resource_level`, `ready`, stage, difficulty, player, camera, recording and loop state where available |
| `missions`, `films` | Names and actual IDs. Use the level ID, which can differ from campaign position. |
| `pages` | Current and loaded front end pages and native replacement bypass |
| `settings` | Root entries, or rows and available commands for a `path` array of indices |
| `hooks` | Registration IDs, addresses, kinds, owner, state and editability |
| `enemies`, `spawns` | AI slots, states and targets, or independent source records from this mission |
| `scene` | Platform state, box handles and poses, current one-based `unit`, total `units`, streaming `slots`, the `retention` flag, earlier units in `retained` (resident number, sectors and props), and `available_props` in car, metal order. A nonzero `generation` identifies the same load across both lists. |

### Title changes

Use `--debug-write` for these commands. Positions and half extents take three numbers in metres with Y up. Headings are in radians.

| Command | Arguments |
| --- | --- |
| `start` | `level` from the ready mission list (9 for Checkerboard) and optional `difficulty` from 0 to 3 |
| `scenario` | `level`, optional `unit`, `difficulty`, `position` with `heading`, `pitch`, and booleans `hud`, `viewmodel`, `enemies`, `freeze`, `ignore`, `invulnerable`, `endless` and `restart`. See Reach a test position, below. |
| `film` | `action=play` with `id`, `skip`, `restart`, `stop` or `loop` with `enabled` |
| `page` | Loaded page `name` or boolean `bypassed` |
| `hook` | Editable registration `id` and boolean `enabled` |
| `option` | Page `path`, up to 32 `changes` and optional `command` of `apply` or `defaults` |
| `camera` | Boolean `flying`, `speed` in metres per second, or `spin` in radians per second of game time, which turns the view steadily until set to 0 |
| `player` | `action=weapon`, `weapon=BG1_HVY` (M249) and optional `rounds` (default 30). Streams missing first-person files from other missions. Poll `mission.player.weapon` and `mission.player.switching` until drawn. Carried weapons retain their rounds. |
| `player` | `action=health` with `fraction` above zero and at most 1. Use `mark`, `recall` or `move` with `position` and `heading` in radians. |
| `player` | `action=heal`, `move_to_camera`, `invulnerable`, `endless` or `viewmodel`. Last three take `enabled`. `viewmodel` draws or hides the item in the player's hands. |
| `enemy` | `action=spawn` with `source` and optional pair of `position` and `heading`. Returns the assigned slot. |
| `enemy` | `slot` with `action=move` and both pose fields, `bring`, `visit`, `heal`, `remove`, `carry`, `freeze` with `enabled` or `target` with a target slot, -1 to clear or -2 for the player |
| `enemy` | `action=release`, `ignore`, `freeze_all` or `block_spawns`. Last three take `enabled`. `block_spawns` refuses the enemies the mission creates, not the squad or `spawn`. |
| `record` | Boolean `enabled` for the 240-step physics recorder. Optional `capture=true` and `min_joints` arm one solver capture. |
| `experiment` | `action=start`, `reset` or `clear`. Clear removes test fixtures and returns the player in a campaign mission. Checkerboard retains its ground. |
| `experiment` | `action=prop` with `model` 0 for car or 1 for metal, and `position` at the contact point. `clear_props` releases the placed instances. Checkerboard only. |
| `experiment` | `action=pickup` with `position`, zero-based `variant` and `kind` (0 health, 1 ammo, 2 equipment, 3 objective, 4 attachment). Availability depends on the catalog. |
| `experiment` | `action=load`, `unload`, `teleport` or `travel` with a one-based `unit`. A successful load or unload queues work. Check `scene.slots` for completion. Teleport also accepts [retained units](unit-residency.md) and keeps mission progress. Travel restarts the mission at the requested unit. |
| `experiment` | `action=add` with `position`, `half` and optional `fixed` and `heading`. Half extents are local. Heading defaults to zero radians and turns +Z towards +X about the vertical axis. Use returned `id` with `move` and `position`, or with `remove`. |

To navigate settings, start at `settings`. The first entry in `path` is a root index. Each later entry is a child row index. Check the returned label, availability and step support. Direction -1 steps left, 1 steps right and 0 confirms. For example, if root 3 is Display and row 2 is FPS Counter, toggle it with the following command.

```sh
python3 tools/debug-client.py --port 8765 settings 'path=[3]'
python3 tools/debug-client.py --port 8765 option 'path=[3]' 'changes=[{"row":2,"direction":0}]'
```

Send pending adjustments and `command=apply` together. The navigator opens and closes the page once per edit request. The response counts successful changes. A later refusal stops the batch and earlier actions can already have taken effect.

## Reach a test position

`scenario` takes the game from any menu or mission to a requested view. It assigns the first port to the player, runs the profile check, enters the mission directly at `unit`, applies the overrides and places the player. No input is simulated and no film plays. Send it as soon as the listener answers.

```sh
python3 tools/debug-client.py --port 8765 scenario level=4 unit=5 'position=[-320.075,10.203,-12.21]' heading=-1.571 pitch=0.105 hud=false viewmodel=false freeze=true invulnerable=true
python3 tools/debug-client.py --port 8765 mission
```

The command returns at once. `mission` reports `scenario.step` as `idle`, `front_end`, `loading`, `placing`, `ready` or `failed`, with a `reason` after a failure. A request fails after 90 seconds. A level that is already active stays loaded and only the stage changes, unless `restart=true`. Each request sets every override, so an omitted one returns to its default. They persist after arrival.

`position` is the player's feet and needs `heading`. Without them the player stays at the stage's spawn. `pitch` is the angle above the horizon, up to 1.5. `hud`, `viewmodel` and `enemies` default to true. Set them to false to hide the HUD, to hide the item in the player's hands, whose animation would otherwise change between captures, or to remove enemies and keep the mission from creating more. The other switches default to false. `freeze` stops the AI, and `ignore` only keeps it from targeting the player.

## Commands from mods

A mod can answer requests of its own. Construct a `ModCommand` in the mod's `Start`, keep it while the mod runs and destroy it in `Stop`. It is served at `/v1/<mod>.<name>` and listed by `commands`.

```cpp
#include <foundry/debug/http/ModCommand.hpp>

using namespace foundry::debug::http;

std::optional<ModCommand> measure;

bool Start(foundry::ModContext& context)
{
    foundry::Mod::Initialize(context);
    measure.emplace(context.ID, "measure", ModCommand::Effect::Read, "Returns the last `count` samples", [](const Command& command)
    {
        return JSON{ { "samples", Samples(command.Number("count")) } };
    });
    return true;
}
```

```sh
python3 tools/debug-client.py --port 8765 my-mod.measure count=4
```

The handler runs on the title thread at a frame boundary, so the frame waits for it. For work that takes several frames, return `{"pending":true}` and deliver the result to a later request. An `error` member becomes HTTP 409, and a missing or mistyped argument HTTP 400. Declare `Effect::Change` for anything that alters the game or the mod. Such a command needs `--debug-write`.

A mod needs none of this to use the runtime itself. It links bFoundry, so call the services behind these commands directly, such as `GetRuntime().GetMissionTools().GetScenario()`.

## Failure handling

- HTTP 400 indicates invalid input, 401 missing or invalid credentials, 403 a denied operation and 413 a size limit.
- HTTP 409 means the requested state is unavailable. Check the response and the launch flags.
- HTTP 503 means the queued operation was cancelled before dispatch. Resume the guest or wait for loading to finish.
- HTTP 202 means the title claimed the operation before the deadline. Check its effect before deciding whether to retry. A lost connection can also leave the outcome unknown.
- The client returns 0 on success, 3 for an already dispatched operation, and a nonzero status for errors or a refused action. It never automatically retries a change.

## Save a solver update

With recording enabled, a full capture waits for one matching solver update. Use it when the handoff would otherwise leave the 240-step history before the client can read it. Arm it before the event, then fetch it after the event.

```sh
python3 tools/debug-client.py --port 8765 record enabled=true capture=true min_joints=12
python3 tools/debug-client.py --port 8765 physics capture=true > handoff.json
python3 tools/debug-client.py --port 8765 record enabled=false
```

The optional `min_joints` is a lower bound on the world's link count, including sleeping links. Omit it for the next populated update. The read returns `{"pending":true}` until integration finishes. Repeat the read if pending. Stopping recording cancels an outstanding request and retains a completed one. Arming again replaces either result. The normal `physics` history remains available. The two extra observation sites are installed only for capture sessions and removed when recording stops.

The optional `rest_ticks` field in version 3 records how many whole console intervals elapsed toward sleep (0–6). If absent, replay uses the older `count_rest` boolean for zero or one interval. Version 3 records whether the joint limits used finite angles in `finite_rotation`. The optional `sample_rest` field in version 3 means that the previous motion sample advances with the sleep counter. Older records without it compare adjacent updates. Version 2 introduced `split_impulses` for separate pose correction. Version 1 always used the coupled solve. Replay reads all three formats and validates the first step using the recorded calculation. All versions store step length in seconds, frame scaling and rest decisions, gravity, body motion and material properties, ordered raw contact and joint inputs, the original accumulated responses and the post-integration states. Use each body's `id` to resolve an endpoint. The IDs are response slots and may be sparse. Only active bodies have integration data. The recorder holds one complete update independently of the history and serializes it on the debugger thread. It rejects incomplete lists or unsupported pool sizes rather than publishing partial solver inputs.

### Replay a capture offline

Build the optional `bPhysics` target from a configured bRunner checkout. On Linux, run the tool from the build tree so it can find the matching runtime. On Windows include the build's `mods/bundled/bfoundry@<version>` directory on the command's DLL search path. The tool uses the runtime's solver without launching the game.

```sh
cmake --build out/build/linux-release --target bPhysics
out/build/linux-release/bin/bPhysics handoff.json
out/build/linux-release/bin/bPhysics handoff.json --island=32 --body=32 --hz=30,60,120,240 --steps=10000 --every=100
```

Replace 32 with an active body ID in the file. Each invocation replays the unmodified first step and compares the four accumulated response vectors byte for byte and the integrated fields of every active body against the recording. A mismatch exits with status 2 before the experiment starts. Invalid input or a failed run exits with status 1. Diagnostics go to standard error. Standard output contains one JSON object per sampled step.

| Option | Effect |
| --- | --- |
| `--hz=30,60,...` | Cycle through rates from 5 to 1,000,000 Hz, one per step, using frame scaling. For example, `--hz=30,12,8,5,60` tests a slowdown and recovery. Omit to preserve recorded timing and scaling. For a constant rate pass one number. |
| `--steps=N`, `--every=N` | Run N updates or sample every Nth update respectively. Both default to 1. Always emit step zero and the final step. |
| `--iterations=N` | Override passes per solve, from 1 to 4096. |
| `--island=ID` | Keep the connected component of an active body before filtering rows. A shared static floor does not connect two bodies. |
| `--body=ID` | Include one body's position, orientation, per-step motion and rest count. |
| `--contacts=I,J`, `--joints=I,J` | Keep zero-based rows of the original arrays in original order. Use `none` for an empty selection. |
| `--unique` | Keep only the first of each set of byte-identical ordered contact inputs. |
| `--friction=F`, `--damping=F` | Multiply the friction coefficients or damping fractions by F, from 0 to 100. Damping saturates at a loss of 1. |
| `--solver=original`, `--solver=split` | Use the coupled solver or the current split solver with finite rotation after validating the recording. The default follows the capture. Frame timing remains independent of this choice. |
| `--penetration=F` | Retain a fraction from 0 to 1 of positive overlap correction. The split solver applies this only to direct displacement. |
| `--no-angular-limits` | Free the rotational axes of the links while retaining the anchor constraints. |

The solver reports overlap and anchor gap before solving, the largest absolute change in a linear and angular velocity component on the final pass, and energy, mass-weighted height and vertical speed and peak spin after integration. See [physics timing](physics-timing.md) for the limits of repeated steps with the original contact set.
