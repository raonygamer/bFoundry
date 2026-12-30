# Unit prop addresses and lifetimes

BLACK USA, default.xbe SHA-1 `c5bfed25449c8212d7a976f15246e87ead57713f`. All code addresses and field offsets below are hexadecimal guest virtual addresses and byte offsets. Recheck signatures on another release.

**Change the native arrays before the count pass at 1D62F9.** Earlier still, at 1D6204, the completed stream holds file offsets. A layout can supply more placements there and let BLACK construct everything. After relocation, each placement, prop and embedded spatial node has an address that must stay valid through teardown. Even the same addresses can refer to different objects on the next load.

## Standalone placements

Use [Props](../include/foundry/assets/Props.hpp) to place a prop from another unit without changing the destination's native arrays. Include `<foundry/assets/Loader.hpp>` and `<foundry/assets/Props.hpp>`. Both steps run on the title thread.

1. During loading, call `GetRuntime().GetAssets().GetProps().Prepare(source, placements)` once with the zero-based placement indices you need. For example, `foundry::assets::Source{ 3, 1, 1 }` selects Naszran Foundry unit 1, where placement 143 supplies an explosive oil drum. The middle field selects a stage for other assets. Props read the spatial unit file directly.
2. After the destination unit activates, call `props.Place(world, unit, source, 143, key, matrix)` with the service from step 1. Use the one-based destination unit, a unique nonzero 64-bit instance key and three axes followed by a translation. Supply four floats per row, with zero in the last lane. A retained unit also accepts new placements.

Preparation loads the selected models and referenced textures into a private dictionary. A repeated request for models already prepared in that source does no disc I/O. A missing placement, malformed record, unavailable resource or model requiring its original unit's script or chain tables fails the batch. Existing preparations remain valid. Placement never reads the disc. Check its result before using the borrowed pointer. Physics admission can fail even when there is room for another object.

Each added instance has its own stable placement, damage state and collision storage. The compact and compound constructors use the prepared model even when another resident dictionary contains the same key. A compound uses its own physics assembly when the title requires one. The original unit's scripts, linked events and instance key stay in the source mission. The caller supplies the new key to `Find`, `Move` and `Remove`. Moving resets damage. Removal invalidates the borrowed pointer and lets the same model reuse the record.

An instance follows its destination unit through handovers. Releasing that unit removes its additions. Prepare again after a restart, including a cached restart. The debug [PropDirector](../include/foundry/debug/PropDirector.hpp) uses the same service for edits involving resident props.

### Temporary selections

`Prepare` keeps models available until mission exit. For a shorter lifetime, use `auto ticket = props.Acquire(source, placements)` at the same loading boundary. An empty ticket indicates failure. Keep the move-only ticket while you need to create instances. Let it go out of scope or call `ticket.Release()` when finished. Release can run on any thread. Acquiring, placing and editing belong on the title thread.

Overlapping tickets share models. A model stays available for new instances while any ticket or mission preparation selects it. Each object already in the world keeps its own model live, even after all tickets expire. Mission exit invalidates all tickets. Releasing an old ticket after a restart cannot affect the new mission.

New models requested together share an archive and retire together. Group models with similar lifetimes. The title thread frees unused archives and their spare object pages after the last detachment and queued draws. Three finished swaps cover the two title frames that can still refer to an object and the NV2A layer's one queued presentation. The collector also checks device bindings and outstanding resource fences. It never waits for a draw. If pages are still busy or the physical window is full, a new acquisition can fail. Keep existing selections and retry at the next loading boundary.

## Roots

- `W` is the world pointer at 2D45D4. The two unit slots are at `W + 49D0 + bank * 880`. Use the resident unit and state to resolve the bank. The current bank can change during streaming.
- `S` is one slot. `S+C` points to the relocated unit `U`, `S+10` to its stage, `S+14` to sectors. `S+18` and `S+1C` point to the compact and compound arrays. Their 32-bit counts are at `S+30` and `S+34`. `S+38` is active and `S+39` selects the bank. A released slot can contain old bases.
- `U+2C` points to placements. `U+92` is their 16-bit count. A placement is 0x50 bytes (80 decimal), including a matrix at 0, model key at 40/44 and instance key at 48/4C. See [UnitFile.hpp](../include/foundry/black/UnitFile.hpp).
- `P` is an individual object. Compact objects have stride 1D0, compound objects 200. The two arrays preserve relative order within each class. The original placement index is not a pool index. `P+8/C` is the instance key, `P+110` the stage binding, `P+114` the placement and `P+118` the model.

## Slot readers and writers

These are individual memory instructions, including repeated loads in the same function. **W** stores, **R** reads, **RW** modifies in place. Both columns were watched across Checkerboard → Veblensk → Checkerboard. The retail level built 214 compact and 42 compound objects. Watching only the flat level misses the key search and both conditional passes.

| Operation | S+18 compact base | S+1C compound base | S+30 compact count | S+34 compound count |
|---|---|---|---|---|
| Clear and classify | | | W 1C73CA, RW 1C7412 | W 1C73C7, RW 1C740D |
| Clear bases, size allocations | W 1D3622 | W 1D3625 | R 1D361A | R 1D365A |
| Publish storage | W 1D3657 | W 1D368D | | |
| Construct in placement order | R 1D3721 | R 1D3706 | | |
| Collect compound models with auxiliary data | | R 1C72C1, 1C7330 | | R 1C72B6, 1C7314, 1C739F |
| Derive flags from model parts | R 1CD590 | R 1CD57B | | |
| Resolve flagged placements | R 1CD610 | R 1CD663 | R 1CD604, 1CD641 | R 1CD64F, 1CD696 |
| Bind flagged instances | R 1C7120 | R 1C7200 | R 1C7101, 1C71CB | R 1C71E7, 1C726D |
| Supply stage builder | R 1DAF4D | R 1DAF46 | R 1DAF49 | R 1DAF43 |
| Reset, test and register | R 1EB4D0, 1EB4DB, 1EB4FA | R 1EB551, 1EB55C, 1EB57B | R 1EB4BC, 1EB532 | R 1EB544, 1EB5B3 |
| Find by instance key | R 015AF7 | R 015B21 | R 015AE9 | R 015B18 |
| Unregister | R 1EB2A0 | R 1EB2E0 | R 1EB293, 1EB2B8 | R 1EB2CA, 1EB2F8 |

In Spetriniv Gulag the second slot used the same classification, allocation and stage binding sites. Streaming units 2, 4 and 2 again, then travelling to unit 3, produced four builds with 10, 12, 10 and 12 compact objects respectively. Each build cleared S+1C at 1D3625. With S+34 zero, none published a compound base at 1D368D. A null compound base is valid in this state.

### Unit and placement pointers

| Field | Writers | Readers |
|---|---|---|
| S+C unit | 1D6212 stream, 1EB8C2 cache hit, 1EB8D5 miss, 1EB781 release | 1D621D, 1D6266, 1D6280, 1D62D9, 1C7489, 1C73C0, 1C73E0, 1C7415, 1D36A7, 1D36D0, 1D3743, 1CD4E3, 1CD510, 1CD5B0, 1D630F, 1D637D, 1D63A3, 1EBA98, 1D649A, 1D68E7, 1EB467, 1EB49B, 1EB64D, 0B44AF, 2038C7, 1D6C3C, 1D6D80, 1EB21B, 1EB24B, 1EB352 |
| U+2C placements | Stream contents, 1D3583 relocation | 1D357A, 1C73E3, 1D36D3, 1CD513 |
| U+92 placement count | Stream contents | 1C73CF, 1C7418, 1D36AA, 1D3751, 1CD4F1, 1CD5B7 |
| Compact P+114 | 1CFFA4, 1D0034 on the null path | 1CFFBE, 1CD620, 1DD81A, 1E405D |
| Compound P+114 | 1D1782 | 1CD673, 1D9C38, 1D9A8E |

The stream callback calls 1C73C0, 1D3610, 1C72B0 and 1CD4E0 in that order. 1F83E0 resolves a model. A model with byte 69 equal to one and byte CE of its first part at 48 at most one uses the compact pool. 1CFF50 receives the compact object in EBX and placement in EDX. 1D1770 receives the compound object in ESI, placement in EDX and the group on the stack.

1D3637 requests the compact array and 1D366D requests the compound array. Both pass the allocator at 2D12E8. 1D364E and 1D3684 call 0116C0 with the respective element constructors 016110 and 016120. The US virtual tables have these targets.

| Pool | Table | +00 | +10 | +48 reset | +60 physics test |
|---|---|---|---|---|---|
| Compact | 28ECA8 | 1E4050 | 1B7710 | 1DD810 | 013DD0 |
| Compound | 28ED98 | 1EA420 | 1D9A60 | 1D9BB0 | 015A10 |

1D3692 reads S+39. 1D3696 reads the physics manager at 2D45F4. 1D369F forms the group at manager + 28 + bank × 10. 1D36A3 clears its 16-bit count at E. The compound builder receives this group.

1F3FC0 selects an allocation path. Its arena branch uses the descriptor at +364 and advances the cursor at 1F401F. The conditional call to CRT malloc at 1F3FEB is a different path. A pool base alone gives no CRT ownership guarantee. Moving a live array would also leave all the references below pointing into the old array.

## Addresses retained outside the arrays

### Stage and model bindings

- 1DAF5E passes both bases and both counts to 1D77A0. Its binding context `B` begins at `S+40`. It clears the pointer table at B+94 and count at B+9C at 1D77C2 and 1D77BC and publishes storage at 1D786A.
- Each match against P+8/C writes P+110 at 1D83AC or 1D842C. 1D83C4 and 1D8444 read the table, 1D83BE and 1D843E read the count. **1D83CA and 1D844A store P itself**. 1D83CD and 1D844D increment the count. All 256 retail placements matched in the first Veblensk unit. The checkerboard script has no prop bindings.
- 1E226E and 1E2276 read the table and count. 1E2287/1E228D or 1E2293/1E2299 copy the pair into another owner at A0/20 or A4/22. 1BA847 and 1BA98F check the count, 1BA870 and 1BA876 fetch a prop, and 1B52FF compares the table during removal.
- 1CECD7 calls 015AE0 with S in EAX and two instance key words on the stack. 1CECDF caches the returned prop in an indexed array. 1C7399 also stores qualifying compound props in the bank rooted at 2D0D70. 1C717A writes P+11C and 1C7183 publishes the reverse reference for a flagged compact prop.

### World and physics

| Owner | Writers | Readers |
|---|---|---|
| W+5CB4 list head | 1E7E65 initial, 1CE211 prepend, 1BEB70 unlink | 1BE850, 1BEB40, 1BEC00, 1C755A, 1CE200, 1F1227, 1F126F |
| P+B0 next | 1C8476, 1CE207, 1BEB78 predecessor | 1BE87B, 1BEB56, 1BEB68, 1BEC36, 1C7605, 1F124B, 1F128B |
| P+B4 physics record | 1C8464, 1D9231, 0DF12E, 0DBBC8 | 0E0889, 1DE050, 1D9AE9, 1CE2A9, 1CE2BE |
| Physics record +30 owner | 0DF125, 0DBBCE | 0DF138, 0DF1F2, 0201C9, 0E0ACB, 020129, 020190, 0DBBC5 |
| P+54 spatial owner | 1CE245 | 1B7444 |
| P+34 next spatial node | 1C848B, 1CE24D, 0D0482, 0D03C2, 1BEB9A | 0CFF15, 0CC398, 0D047E, 0D0484, 0CFFD8, 0D007A, 0D014F, 0CC1C3, 0D14E8, 0CFE83, 0C4114, 0C4123 |
| P+38 previous spatial node | 1C8488, 1CE24F, 1CE256, 0D03C4, 0D03C9, 1BEB97 | 0D0475, 0D0486, 0C411E, 0C4126 |

1CE1F0 takes P in EAX and W on the stack. The link at W+4968 receives **P+34** at 1CE259. 1CE256 updates the adjacent node. The unlink branch at 1BEBA6 also splices adjacent nodes through their addresses. Records outside the pool contained pointers into P+70, P+12C and P+140 in the flat level. These interior addresses require their own lifetime checks.

The activation loops call virtual +48 with this in ECX, test P+139 and virtual +60, conditionally call 0E0820, then register in the world and set P+13B. Release calls 1CE270 at 1EB2AF and 1EB2EF with ESI = P, EDI = W and a stack flag of one. It checks P+13B, may remove the physics record via 0DBB60, calls 1BEB40 and clears P+13B at 1CE316.

### Model reads

The compact initializer writes P+118 at 1CFFC4. Observed reads during construction, activation, movement and reload follow.

1DD2C7, 1DD91B, 1DD961, 1DD992, 0DF1C2, 1CA5FB, 1CA6A5, 1CA714, 1CA82C.

The compound initializer writes P+118 at 1D17E2. Observed reads during construction, activation, movement and reload follow.

1D1831, 1D186F, 1D188F, 1D18AC, 1D18D1, 1D18E7, 1D1903, 1D19E3, 1D19FC, 1D1A22, 1B5F6D, 1BBF42, 1D1BB2, 1C72D0, 1C7333, 1D9BC3, 1D9D17, 1D9D80, 1D9DC7, 1D9DEA, 1D9E7A, 1D9E9E, 1D9EB0, 1D9EE2, 1CBCA2, 1CBCD5, 1CBCEC, 1D9F86, 1D9FA6, 1D9FC6, 1DA009, 1D1424, 1D1485, 1D149F, 1D14E9, 1D1540, 1D0A8D, 1D0891, 1D16F7, 1DA029, 1DA041, 1DA058, 1DA069, 1DA0A7, 0DF198, 1D0F9C, 1D1039, 1D1183, 1D1320, 1D1245.

The null compact constructor also clears P+118 at 1D003A. The compound pass at 1C72C4 starts a cursor at P+118 and reads through it at 1C72D0. Searching only for literal displacements misses these cases.

## Live editing on Checkerboard

[FlatUnit](../src/debug/FlatUnit.cpp) assigns the six extra placements distinct instance keys before relocation. [LevelRegistry](../src/debug/LevelRegistry.cpp) lets normal activation finish, then unregisters the extra objects. Placement reuses the same object and placement record, calls the reset method and uses the original physics and world insertion paths. Removal calls the original detach path. No pointer from one edit is kept for the next.

Only objects in the expected bank with matching placement keys and no script binding qualify. The original two props keep their keys. The layout uses four compact and four compound entries, including the original pair. Changing their configured capacity requires a fresh unit build. The offline file pair has no editor reserve.

A same-layout restart read the cached unit at 1EB8C2 and ran activation again without another classification or allocation. Switching layouts under ID 0 instead forces a reload at 1EB875 and 1EB988. Treat the cache and active world as two different lifetimes.

## Checking another change

1. Run an isolated bRunner with `--perf-map`. Use the current guest mapping and resolve the slot afresh. On Linux with native title addresses, an aligned eight-byte access watch at S+18 covers both bases. A second at S+30 covers both counts.
2. Watch U+2C and U+92 in another pass. Follow each object through initialization, activation, movement, cached restart, unload and a switch between layouts. Watch the fields above in batches. Include the loading thread as well as the title thread.
3. For an x86 data trap after an instruction, look up the byte before the reported host PC in the matching process's perf map. Confirm the guest instruction and effective address. Exclude native copies, access to previous occupants of the same memory and accesses after release.
4. Repeat with a retail unit containing script links. Check reference counts at B+9C and the two world traversals at 1F1227 and 1F126F.

This inventory combines access watches in Veblensk (first unit), Checkerboard and Spetriniv Gulag (second streaming slot) with static inspection of the adjacent branches. It covers the exercised paths and their identified aliases. It cannot establish that every script, damage state, other unit or release has the same references. For example, 1D0326 adds 1D0 to a cursor in a separate array with **1E0** stride. That is an occupancy byte in a different pool. A matching constant alone is insufficient evidence.

The same applies to watchpoints. In a cold load, 26B42E and 26B49D in the D3D section read the address later occupied by U+2C before unit relocation. After changing layouts, spatial operations at 1CE228, 1CE23C, 0CC6C9, 0CC314 and 0D0519 hit former placement-pointer addresses. They access different fields on the new occupants. The two array bases also changed when the sector count changed. Resolve pointers from the active slot each time.
