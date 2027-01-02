# Native renderer and asset API

**Proposal for the vanilla branch.** BLACK and mods populate one persistent scene. They publish assets, create instances, update changed data and describe work on views. The renderer owns visibility processing, draw generation, scheduling and resource lifetime. The following sections describe the target API. The asset system is deferred.

**Implemented on the branch.** Mod ABI 71 adds [indexed batches](../include/foundry/host/render/DrawTypes.hpp) to the [recorder](../include/foundry/host/render/Renderer.hpp). Create vertex and index buffers once, upload their contents with UpdateBuffer and pass ordered sections to Draw. Each section specifies an index count, instance count, first index, signed vertex offset and first instance. The threaded recorder snapshots the ranges and shared state before returning. Vulkan validates the entire index range and binds once. Batches of eight or more ranges use one indexed indirect command when the device supports multi-draw, indirect base instances and the requested count. Commands share the coherent frame arena. Short runs, unsupported devices and failed reservations use ordered direct draws. An offscreen test combined two skinned and rigid views with repeated split triangles, a separate producer and nonzero first instances. All 4,096 pixels matched the expected result with both index widths and both playback modes. Split the batch at state changes and attachment feedback boundaries. DestroyBuffer schedules retirement after its last recorded use. Mod ABI 72 also supports persistent shader tables. Every session creates a [native frame surface](../include/foundry/host/render/FrameSurface.hpp) and no NV2A objects. The application recorder owns every draw, including the existing native HUD and overlays. The native renderer takes no push buffers. The XDK publishes fence progress immediately because native recording consumes all guest references before returning. A producer that defers a guest read would violate this contract.

### Current execution graph

```mermaid
flowchart TD
    Guest[Visibility, camera and effect inputs] --> Driver[SceneDriver and input hooks]
    Driver --> Title[SceneRenderer]
    Schedule[SceneSchedule] -->|native declarations| Graph[FrameGraph]
    Graph -->|ordered views, layers and resolves| Title
    Graph --> Filters
    Title -->|15 procedural views| Compose[Composition]
    Title --> Geometry[MeshRenderer]
    Geometry -->|9 mesh views| Compose
    Mods[Mod producers] -->|selected views| Compose
    Compose --> Prepare[Prepare instances]
    Prepare --> Seal[Seal transforms and history]
    Seal --> Record[Record ordered batches]
    Record --> Recorder[Renderer]
    Title --> Filters[FilterGraph]
    Mods --> Stack[FilterStack]
    Stack -->|named dependencies| Graph
    Stack -->|enabled outputs| Surface
    Stack -->|worker recording| Filters
    Filters -->|selected colour schedule| Recorder
    Title -->|finish scene| Surface
    Surface --> Canvas[Interface and overlay batches]
    Canvas --> Recorder
    Demand[Registered observers] -->|requested outputs| Surface[FrameSurface]
    Surface -->|scene targets and foreground| Recorder
    Recorder -->|bounded batches| Worker[Playback worker]
    Worker --> Vulkan[Vulkan]
    Worker -->|pass and scene callbacks| Observers[Observer programs]
```

[Composition](../src/graphics/Composition.cpp) orders BLACK and mod producers within each view and seals transforms once between preparation and recording. The interface has its own canvas recorder. The playback worker runs inline when synchronous playback is selected.

### Scene scheduling

[FrameGraph](../include/foundry/graphics/FrameGraph.hpp) compiles named operations into ordered spans. Each operation names its prerequisites and the stage where its inputs are live. Stages run in ascending order. Within a stage, dependencies come first and identifiers break ties. Missing names, cycles and dependencies on later stages reject the edit and leave the active plan intact. A mod can use this compiler for its own work and join the built-in views through the producer API. Provider registration and withdrawal rebuild the combined schedules outside frame submission.

[SceneSchedule](../src/display/SceneSchedule.cpp) declares two plans covering 24 views and five operations. Each declares when the full scene attachments are available. Under ABI 92, each `FramePass` can name the resources it reads and writes. Declare accesses in version order. A read depends on the latest writer or an imported value. An overwrite waits for prior writers and readers. An update names the same resource on both sides. Supplying final outputs keeps only their data and explicit prerequisites. Pure ordering edges do not keep obsolete writes alive. Validation covers even unused declarations, and a failed edit preserves the installed plan.

The main scene imports temporal glow history and selects foreground colour as its result. Its geometry, reflection, emission, history and display operations declare attachment access, including in-place updates. The compiler splices layer outputs into the incoming dependencies of later scene operations and orders worker jobs by first use. [SceneRenderer](../src/display/SceneRenderer.cpp) reads the screen effect once when visibility is ready to choose the weapon slot. The debugger can hide the weapon in either slot. Effects that have no work preserve the incoming colour.

| Live input | Recording order |
| --- | --- |
| Main camera | Sky, world, then the debugger's world guides |
| Visible geometry | Normal weapon, characters, translucent world |
| Reflected camera, when visible | Reflected sky, secondary lights, emissions, particles, reflection resolve |
| Restored camera | Water |
| Shadow receivers | Contact shadows |
| Visible grass unit | Ground cover, once per unit |
| Scene details | Decals, casings, late world |
| Effect queues | Glass, sparks, tracers, light volumes, particle glow, optional halo, glow resolve, particles, glow composite |
| Updated projection | Camera blur, muzzle flash |
| Foreground | Deferred weapon for screen effect one, screen tint, resolve to the interface |

[SceneDriver](../src/display/SceneDriver.cpp) checks the entry and resume signatures together before replacing four drawing regions. When the main, reflection and effects regions match, the driver omits the redundant list, particle, sky, decal, casing and tint hooks. On revisions missing a region the corresponding native function handlers remain available. BLACK retains visibility, camera changes, particle simulation and camera teardown. Each stage records while its inputs are valid. A reflected camera or a per-unit grass buffer can be overwritten as soon as recording returns. The renderer finishes the scene before HUD recording. Presentation and display correction stay with the frame surface and playback path.

In a USA Treneska run at 384 × 216, an external producer observed the weapon before characters normally and between muzzle flash and tint with screen effect one forced. Hiding it removed the view and restoring it returned the normal order. None of the eight instrumented original draw sites ran. The interface target was 1920 pixels wide at USA 0x1EEB49 in all four samples. The USA addresses in the conversion notes below identify the original operations, including sites the driver now skips.

The renderer advances mesh and image residency on admission of a scene, including pictures with empty display lists. A gap in scene pictures also releases the reflection and emission attachments and temporal glow history. The interface can retire unused images independently during a long run of menus. Resource owners queue destruction after the last command using each handle.

### Instance recording

BLACK and mod producers use [Provider::Draw](../src/graphics/Scene.cpp). The scene validates the complete section list and resolves instance ownership and motion history while the provider is live. A sealed view supplies a versioned 128-byte projection pair. The recorder shares this header between adjacent batches for the same view. Each ordered record carries three 32-bit geometry fields and four shader words, totalling 28 bytes.

[Renderer::DrawInstances](../src/host/render/Renderer.cpp) snapshots the records, state and optional visibility inputs before returning. Playback appends the shader words to the header and builds the indexed ranges in reusable batch scratch. Each new packed block is unversioned because two draws can share a header and have different instance data. Equal geometry merges only across adjacent instances without per-instance bounds. Synchronous mode performs the same packing inline. Guest addresses and provider callbacks stay on the recording side.

### Built-in mesh materials

Mod API 93 exposes the same four [mesh materials](../include/foundry/graphics/Mesh.hpp) used by BLACK's scene lists. Register a [producer](../include/foundry/graphics/Composition.hpp) for each desired view. Keep the vertex buffer, index buffer and texture resident across pictures. Spawn the instance through the view's provider in `Prepare`, update its pose when it moves and pass that same provider and instance to the draw in `Record`.

```cpp
#include <foundry/graphics/Mesh.hpp>
#include <foundry/graphics/Scene.hpp>

namespace graphics = foundry::graphics;
namespace render = foundry::host::render;

graphics::Result<void> DrawProp(graphics::Provider& owner, graphics::Instance object,
                               const graphics::MeshBuffers& buffers, render::TextureHandle image,
                               std::uint32_t indexCount)
{
    graphics::MeshMaterial material;
    material.Base.Texture = image;
    const graphics::Section sections[] = { { object, indexCount } };
    return owner.DrawMesh(0, buffers, material, sections);
}
```

The example uses `LitVertex`, neutral diffuse lighting, opaque blending, back-face culling and depth writes. A default `MeshBuffers` describes 16-bit triangle indices. Set `WideIndices` for 32-bit data and `Topology` for strips. A section's first index counts elements. Its base vertex is signed. Submit compatible sections together in draw order. Optional bounds follow the same visibility rules as custom draws.

| Shading | Interleaved stream | Inputs beyond position and diffuse UV |
| --- | --- | --- |
| `Diffuse` | `LitVertex` | Signed normalized 11/11/10 normal and world-space irradiance |
| `Skinned` | `SkinVertex` | Packed normal, four normalized byte weights, four joint row offsets and skin-space irradiance. Each offset is three times the joint index in the pose palette |
| `VertexColor` | `ColorVertex` | Normalized BGRA tint. RGB is multiplied by one half |
| `Lightmap` | `LightmapVertex` | Second UV and `Light` binding. RGB is subtracted from the base before multiplying by light alpha. `Scroll` offsets both base coordinates |

The runtime selects the offline shaders, fills camera, fog and instance data, and emits motion for views that request it. `State` controls blending, culling and depth writes. The fourth tint component sets the alpha cutoff for all modes except lightmaps. Release buffers and images through the recorder after the last submission. The runtime owns the programs. A standalone scene constructed without programs returns `Error::Unsupported` from `DrawMesh`. Use `Provider::Draw` for custom shaders and layouts.

### Indexed visibility

Mod ABI 90 adds optional [bounds](../include/foundry/host/render/DrawTypes.hpp) to indexed batches. Rebuild modules against this SDK. For a list whose visibility is already known, omit bounds. BLACK uses this path for its existing visible lists. Otherwise pass one world-space sphere per section to [Provider::Draw](../include/foundry/graphics/Scene.hpp). Include animation and displacement in the radius. A negative radius keeps a range unconditionally. The shared scene builds inward-facing planes from the sealed projection. The lower-level recorder also accepts a caller-supplied frustum. It snapshots the planes and bounds alongside the ranges for threaded playback.

[Visibility.comp](../assets/shaders/Visibility.comp) runs on the graphics queue for bounded batches of at least 128 ranges when the device supports compute and indirect base instances and can fit the batch. Each invocation rejects one sphere against six planes and can zero only its own instance count. The [Vulkan backend](../src/host/render/vulkan/VulkanVisibility.cpp) inserts a compute-write to indirect-read barrier over the command range. No visibility result crosses back to the CPU. Short runs and missing capabilities, kernels or storage use the same sphere test during playback with ordered direct draws. Eight and 128 are initial batching thresholds. They are not device-specific performance guarantees.

On an RX 7600 an offscreen test drew 193 overlapping ranges. A visible and a tangent sphere produced the expected halves of a 64 × 64 target. Every pixel matched with the kernel loaded and omitted, with 16-bit and 32-bit indices, and with inline and threaded playback.

### Registering scene filters

Use mod ABI 93 and rebuild modules with the matching SDK. Set `ModContext::Filters` to a [FilterProvider](../include/foundry/graphics/FilterStack.hpp) during startup. The runtime registers it independently of mesh and procedural producers. Return an ordered span of layers from `Describe`. Each layer supplies a vertex shader, named fragment passes, one uniquely named full-resolution result and an `After` dependency. Name a main scene colour producer or another registered output. Siblings run by ascending draw order and then registration order. A dependent branch follows its producer before the next sibling. Withdrawing a provider suspends branches that require its outputs until registration restores them. An invalid layer rejects the provider's entire registration. The runtime drains recording and withdraws the provider before Stop. Keep the shader handles alive until then.

The scene publishes colour after `Sky`, `World`, `Viewmodel`, `Characters`, `Translucent`, `Decals`, `Casings`, `LateWorld`, `Glass`, `Sparks`, `Tracers`, `Particles`, `CompositeGlow`, `CameraBlur`, `MuzzleFlash` and `ScreenTint`. A dependency on `Viewmodel` follows the weapon between the normal and focused schedules. Secondary cameras, reduced emission targets, conditional water and shadow work, repeated grass submissions and the interface have different attachment or execution lifetimes.

A layer can import `SceneColor`, `SceneDepth` and `SceneVelocity`. Its selected result determines every intermediate draw and the required imports. Even a registered velocity reader incurs no motion cost if its result cannot reach the output. On hardware without motion support the runtime omits velocity readers from callback scheduling. Subsequent colour layers still see the incoming colour. A missing motion attachment at submission skips its reader before waiting for the recording worker. Depth and motion stay out of the replacement colour pass so shaders can sample them directly. The renderer restores both before continuing the scene. Vulkan transitions declared reads before opening dynamic rendering. Draws with late bindings still use the backend's per-draw dependency tracking.

Override `IsEnabled(picture, output)` to select a layer before attachment allocation. It runs on the scene thread. Disabled layers pass through incoming colour and request no resources or recording work. Independent observers can still require velocity. The index may repeat after a rejected picture. ABI 91 moves this decision out of `Record`, which now returns void.

For a dynamic layer, implement `Record` to populate the runtime-owned byte vectors of each reachable pass in dependency order. A single worker records the live draws, including shader selection, viewport, scissor, blend state and uniform bindings, while the title submits the scene. It publishes each layer independently. The recorder resolves live attachments and submits draws in dependency order. Recording falls back to inline execution if worker creation fails. Static layers use no worker. Use the supplied picture snapshot and thread-safe application data. Device commands and title memory stay on their owning threads. A provider that throws during recording loses that layer until re-registration.

For a standalone graph, call `Prepare` with explicit reference dimensions and empty `Inputs`. Keep uniform storage valid until `Submit` binds the imported images on the recording thread. Synchronize access to each graph. Each submit attempt consumes the prepared work, including failures such as a changed scene size. Use `Record` for immediate execution on the recording thread.

In a USA Treneska test an external module toggled a dynamic red tint after `ScreenTint` while the original HUD retained its colours. The module's unused motion reader was absent from its recording callback. With ABI 91 a second test placed the filter after `MuzzleFlash` and declared a live motion input. Motion was absent, present, present and absent across four samples as the filter switched off, on, on and off. The focused weapon retained its colour after the filtered world. Host tests check dependency selection, sharing between successive graphs and withdrawal during recording in both playback modes.

### Compiled colour filters

The SDK exposes [FilterGraph](../include/foundry/graphics/FilterGraph.hpp). BLACK uses it for [camera blur](../src/display/CameraFilter.cpp), reflections, scene blur and [glow accumulation](../src/display/SceneGlow.cpp). Each graph belongs to its recorder. Declare external colour inputs, named full-screen fragment passes with up to four sampled images, and the outputs that callers can request. Compile when installing the programs. Dependencies determine execution order, with stable identifiers breaking ties. A failed edit keeps the previous plan. Keep its shader handles alive until replacement succeeds.

Bind inputs and uniform blocks in declaration order. Record one selected result under the recording lock. Only its dependencies execute. A missing live input or an attempt to sample the final attachment in the terminal draw rejects the run. Use an explicit destination for persistent history or let the graph resume the scene with its depth and auxiliary targets. Input images are preserved by default. Supplying a reuse divisor allows the graph to overwrite a matching disposable image after its last read.

For example, the narrow glow result schedules only the quarter-resolution blur and accumulation. The wide result also filters the eighth-resolution halo and binds it to the same accumulation shader. Its second axis can overwrite the original halo. The optional screen blur schedules reduction, both blur axes and upsampling. Its quarter-resolution light input is disposable, so the graph can use that image immediately for reduction and again for the second axis. The frame surface lends scratch images to successive graphs in recording order. It separates overlapping reads and writes, replaces incompatible storage on resize or precision changes and retires images idle for more than 60 pictures. The recorder keeps responsibility for backend resource transitions. Simulation, scene geometry, presentation and persistent temporal state stay outside the filter graph.

### Startup and debugging

Mod ABI 84 removes the launch option that selected the renderer. Omit `--native-renderer` on this branch. A regular launch has one playback worker. `--gpu-threads=0` selects synchronous playback, as does `--headless`. The instruction panel checks whether independent playback is available, so `--debugger` alone is sufficient on a graphical desktop. HTTP debugging remains available in synchronous playback.

### Colour precision

Mod ABI 83 exposes the active attachment format in [PassInfo](../include/foundry/host/render/PassObserver.hpp). The recorder resolves the pipeline colour format when it records a draw, so BLACK and injected producers can reuse the same pipeline description across precision changes. A producer allocating an intermediate can read the active pass through `Renderer::GetCurrentPass()`.

The first draw of a new picture selects RGBA16 if the device supports it and the monitor settings request 16 bits per channel. Other pictures use BGRA8. Scene filters, glow history, camera blur and the foreground use that precision through composition. A repeated picture retains its original storage. Precision changes retire the old colour targets in submission order and reset glow history. The display shader dithers the conversion to 8-bit SDR. HDR10 output has its own capability and setting.

Mod ABI 85 binds the XDK device to a borrowed frame surface. `GetFrameSurface()` returns a reference. Record through `Direct3D::RecordFrame` when sharing a title frame. Use `FrameSurface::BeginInterface()` when starting foreground work. Native overlay vertices and clips live in `host::render`. The former interface switch and the ramp-compensating image API have been removed.

### Remaining guest rendering work

The host records native overlays, markers, repeats and target changes without submitting a guest method stream. Native target binds keep the title's resource references and size queries. They skip the XDK depth, surface, viewport and DXT state programs. Mod ABI 82 moves command storage out of the native device. The host no longer constructs a stock queue. The native device leaves the base, limit, cursor and threshold at zero. Both XDK space allocators and the three raw vertex draw entry points report the function and caller addresses and stop the session if reached. This catches unported producers before they write commands or silently omit geometry. Coverage beyond the tested scenes is still open.

At revision `9840c32`, in a USA Veblensk debugger run the guest cursor stayed fixed across 0x1EE94B → 0x1EE950 → 0x1EE981, which brackets both converted lists. At that camera, the following two lists still wrote 3,016 bytes. Sampling main-list entry to main-list entry gave 27,668 and 27,528 bytes in successive frames, down by 3,112 bytes each after removing the target setup calls. These are cursor deltas without a wrap, independent of Vulkan command sizes or frame time.

After converting the character pass, the cursor stayed fixed through 0x1EE999 in three samples with a mod drawing in all three views. The following list at 0x1EE9A5 wrote 728 bytes. The two complete frame intervals measured 25,184 and 24,976 bytes. Other scene and effect calls still account for most guest writes.

After converting the translucent pass, the cursor stayed fixed through 0x1EE9AA for three consecutive frames. A separate producer submitted a triangle in each of the four views. The interval from there to 0x1EEAB6 still wrote 8,080 bytes in each frame. Full-frame totals vary with the scene.

The ground-cover call between 0x1EE9F5 and 0x1EEA35 accounted for 6,072 of those bytes. Its native replacement advanced the cursor by zero bytes on both sampled frames. A mod submitted in all five views. The remaining total from 0x1EE9AA through 0x1EEAB6 was 1,692 bytes, including 724 from 0x1700B0. The other intervals in the frame still include guest rendering code.

The native fog setup removed the remaining 28-byte constant write between 0x1EE92D and 0x1EE93F. Two samples with an ABI 78 producer showed a stationary cursor from 0x1EE92D through 0x1EE9AA.

### RenderWare cameras

[Frame setup](../src/display/FrameSetup.cpp) lets RenderWare synchronize the camera hierarchy and calculate visibility planes. The device callback at USA 0x2B830 validates the raster and lens. At USA 0x16F770, `BuildCamera` builds the mirrored eye transform, perspective or parallel projection, logical viewport and packed frustum directly from that camera. The title can project points and perform culling before the renderer sees a draw. The presentation resolution stays independent of the title's screen coordinates.

For native producers the stable interface remains `graphics::View::Clip`. Code that reads the title's display layout directly now finds the three base transforms under `black::Display::View`. The separate object transform changes when a title routine selects local geometry.

The USA driver and view upload previously wrote 104 and 76 bytes per camera selection. The native world and interface camera captures matched the original eye, projection, combined transform, viewport and packed frustum values. In two Veblensk frames the guest cursor remained stationary from 0x1EE836 to 0x1EE9E5 with seven producer views enabled. One complete frame measured from 0x1EE836 back to the same point still advanced 14,916 bytes with the HUD panels visible. The first remaining interval ended at 0x1EE9F5.

Native interface drawing and HUD placement both use the 640 × 480 logical canvas defined by `FrameSurface::Canvas`.

### Display lists

BLACK initializes seven [display lists](../include/foundry/black/Display.hpp) and stores each list number at offset 0x10. The scene schedule selects each list by view in [MeshRenderer](../src/display/MeshRenderer.cpp). On a release requiring the individual list hook, USA 0x176F60 uses the same producer. Its nine views cover the seven lists, main light volumes and casings. It shares [programs and layouts](../src/display/ScenePrograms.cpp), textures and resident geometry with the procedural producer. Each shader module has one owner even when multiple pipelines use it. Every list has independent pose storage and a named subscription. An empty list still runs subscribed producers. A list with an invalid index reports a diagnostic. No list calls the original XDK draw loop.

| List | Direct submission | Ordering |
| --- | --- | --- |
| 0 | `graphics::World` | Material |
| 1 | `graphics::Characters` | Material |
| 2 | `graphics::Translucent` | Material and depth |
| 3 | `graphics::SecondaryLightVolumes` | Submission |
| 4 | `graphics::SecondaryEmissions` | Submission |
| 5 | `graphics::Viewmodel` | Submission |
| 6 | `graphics::LateWorld` | Submission |

The main effects pass reads list three directly into `graphics::LightVolumes`. The reflection stage submits lists three and four before its particle pass. Keeping the main glow view separate lets both cameras draw during the same frame. The late world list follows the casing pass.

In Veblensk, the seven indices matched the title list slots. A local ABI 82 test producer drew in the empty late world pass. A diagnostic replay then submitted one kind-ten mesh to each secondary list and one kind-four mesh to the late list. Both BLACK and the external producer recorded draws in all three views. This verifies routing with controlled entries.

### Water reflections

The [water plane](../include/foundry/black/Water.hpp) uses the camera BLACK prepares at USA 0x178D00. Between 0x17903F and 0x17941F, the [scene producer](../src/display/SceneRenderer.cpp) records `graphics::ReflectedSky`, `graphics::SecondaryLightVolumes`, `graphics::SecondaryEmissions` and `graphics::SecondaryParticles` into a quarter-resolution target with cleared depth. The two sky views have separate identifiers. Material fifteen uses the same shader pair and texture layout as material zero. [SceneGlow](../src/display/SceneGlow.cpp) blurs this picture independently of the main camera’s temporal history.

After the game restores the camera, selects the animated texture and updates fog, `graphics::Water` records the indexed plane meshes in the main scene. [Water.frag](../assets/shaders/Water.frag) combines the projected reflection and optional caustic layer in one pass. The reflection is consumed before the main glow reuses the attachments. A subscriber must copy any data it needs beyond that lifetime.

### First-person firing and ejected cases

The details stage submits [cartridges](../src/display/CasingBatch.cpp) to `graphics::Casings` from the live pool. Each live slot keeps its identity while attached to a weapon socket and after release. The three lists in each visible stationary group select models one, three and five. Both paths use the same indexed rigid surfaces and resident textures as the world. Kind four uses the same environment map and reflection mask as the first-person weapon.

After camera blur, `graphics::MuzzleFlash` uses the world camera. The [sprite](../src/display/MuzzleSprite.cpp) reads the current firing stage, variant, suppressor and socket, applies the local roll and submits four corners using [Muzzle.vert](../assets/shaders/Muzzle.vert) with the tracer fragment program. The simulation retains control of the timers. The native path never calls the immediate draw at USA 0x16B1E0. Both views also run when an independent producer subscribes and the title has no instances.

### Contact shadows

Subscribe to `graphics::ContactShadows` for the scene pass before ground cover. USA 0x1700B0 supplied up to eight contacts. [ContactShadows](../src/display/ContactShadows.cpp) batches the triangles returned by the title's sphere query and the tangent planes of moving surfaces. The [vertex shader](../assets/shaders/Shadow.vert) projects each footprint in XZ and applies the title's colour quantization. The [fragment shader](../assets/shaders/Shadow.frag) clips to the footprint and samples the level's SDT texture. Depth testing stays enabled with writes disabled. No title memory is borrowed during playback.

In two USA Veblensk frames with an ABI 78 mod drawing in all eight views, the cursor stayed fixed from 0x1EE836 through 0x1EEA35. The shadow interval alone previously advanced 500 bytes in the camera test. The first remaining writer was inside the call to 0x15AC90. A full frame advanced 14,220 bytes. Other effects vary between runs.

An offscreen Vulkan test compared a static receiver triangle with a plane covering the same footprint. Both playback modes produced the same 524,288 covered pixels at 2048 × 1024, including the expected half-opacity response on a half-alpha test mask. A second, occluded shadow left those pixels unchanged. A visual comparison against a moving in-game receiver remains open.

### Impact decals

Subscribe to `graphics::Decals` for the impact pass after ground cover. [DecalBatch](../src/display/DecalBatch.cpp) keeps the 3,456 original 32-byte records in a 108 KiB vertex storage buffer. The eight world rings share a transform. Twelve rigid and eight component rings select current attachment poses through their base vertex. Each range draws instances of the same six indices. A changed ring uploads the interval between its first and last edits. Changes remain pending across skipped frames. Moving a prop updates the uniform block alone.

The [vertex shader](../assets/shaders/Decal.vert) tests range and facing in the receiver's local frame before constructing a tangent quad and selecting a cell of the four by eight atlas. The [fragment shader](../assets/shaders/Decal.frag) combines the texture, tint and scene fog. The depth offset and blend state are local to the draw. USA 0x164850 now resolves the atlas without filling temporary vertices. The hooks at 0x15AC90, 0x16C510, 0x16C4C0 and 0x16C440 gather one ordered batch for the shared view.

In two Veblensk frames with a mod drawing in nine views, the cursor stayed fixed from 0x1EE836 through 0x1EEAFB. The previous capture advanced 1,284 bytes across setup and decal submission. The new full frame advanced 13,612 bytes with the first remaining writes inside the effects pass. The other intervals vary between frames.

An offscreen comparison replayed seven captured world marks against the original 28 vertices using the same diagnostic projection, test atlas and fragment shader. All 3,594 covered pixels matched in both Vulkan playback modes. The host tests exercise attachment changes and ring edits. A visual comparison of moving components with stock gameplay remains open.

### Sky

Subscribe to `graphics::Sky` for the camera background. [SkyDome](../src/display/SkyDome.cpp) records one draw before world geometry. The [vertex shader](../assets/shaders/Sky.vert) generates 32 sectors from one 84-byte index buffer and removes camera translation. The [fragment shader](../assets/shaders/Sky.frag) samples the gradient and the selected cylindrical or planar cloud layer directly. The title's middle band pass only writes intermediate alpha. Cloud alpha controls the final RGB mix, so the native shader needs just the two colour columns of the gradient.

This replaces USA 0x173B80, 0x1EC010 and 0x1EB080. In Veblensk the six guest slots for the original geometry, gradient surface and saved targets stayed zero. The cursor did not advance from 0x1EE8CF through 0x1EE9AA in either sampled frame with a mod drawing in all seven views. At the same stationary camera, 1,646 of 1,647 RGB values in a clear 61 × 9 region matched the stock cylindrical sky before post-processing. One differed by one 8-bit step. The planar shader was exercised in both playback modes with a test texture, pending a reference scene.

### Spark trails

Subscribe to `graphics::Sparks` to draw alongside spark effects in the scene camera. The native producer replaces USA 0x16FC40, including all CPU expansion in 0x16C9B0. [SparkTrails](../src/display/SparkTrails.cpp) samples the camera on simulation ticks, including skipped pictures. Each visible trajectory takes 80 bytes. One page can hold 160 trajectories and the entire 32-sample history within the 16 KiB uniform limit. Consecutive instances with the same segment interval share a draw. The [vertex shader](../assets/shaders/Sparks.vert) evaluates both endpoints and expands the ribbon using a persistent index buffer. The [fragment shader](../assets/shaders/Sparks.frag) modulates the sprite before additive blending.

A Veblensk capture contained 29 quads. With a uniform test texture, replaying the recorded positions and running the procedural shader produced identical 2048 × 1024 images in both playback modes, covering 914 pixels. A separate debugger run with a mod drawing in six views measured zero guest bytes from 0x178C93 to 0x178C9E in two consecutive frames.

### Breakable glass

Subscribe to `graphics::Glass` after impact decals and before sparks. [GlassBatch](../src/display/GlassBatch.cpp) reads the unit groups and shard lists at USA 0x16FD60. Each streamed pane table stays in vertex storage. Breaking a window changes a bit in the per-view visibility mask. The title still simulates the shards. All active materials share one bounded pose and geometry upload for moving pieces. No title pointers cross to playback.

[Glass.vert](../assets/shaders/Glass.vert) applies the shard pose, projects the reflection and computes the angle-dependent opacity and highlight from the full-precision plane normal. The projected coordinates cancel perspective correction for the reflection. Plain surfaces retain their authored UVs. [Glass.frag](../assets/shaders/Glass.frag) combines the texture and highlight before source-alpha blending with depth writes disabled.

### Additive light volumes

Subscribe to `graphics::LightVolumes` after tracers. The main effects producer submits display list three into the quarter-resolution glow target. Set the viewport and scissor from the supplied view and use its depth attachment. Material ten uses a 28-byte stream with packed normals and BGRA tint, without a texture. [LightVolume.vert](../assets/shaders/LightVolume.vert) computes the fourth-power angular response and range fade before interpolation. [LightVolume.frag](../assets/shaders/LightVolume.frag) applies the material’s alpha threshold. The target setup at USA 0x171134 disables scene fog via 0x0CD25E.

For a scene draw, set 1 binding 0 holds the view and instance block and binding 2 holds transforms. The material block in `DrawCall::FragmentUniforms` at set 1 binding 1 is now readable in both shader stages. Use a common layout or explicit member offsets. Both stages read the same upload. The light volume program reads surface parameters at byte zero in the vertex stage and the alpha threshold at byte 48 in the fragment stage.

### Particle views

The main scene submits glass, sparks, tracers and emission layers together at USA 0x178C80. The following views run in order. Set viewport and scissor from `View::Size` on each callback. A 373 × 210 scene, for instance, uses 93 × 52 and 46 × 26 glow targets. The secondary camera has its own `graphics::SecondaryParticles` list.

| View | Attachment | Contents |
| --- | --- | --- |
| `graphics::LightVolumes` | Quarter resolution | Light meshes against sampled scene depth |
| `graphics::ParticleGlow` | Same colour and depth as light volumes | Particle list one |
| `graphics::ParticleHalo` | Eighth resolution | Particle list two, omitted when empty unless another producer subscribes |
| `graphics::Particles` | Full scene | Particle list zero before the additive glow |

[ParticleBatch](../src/display/ParticleBatch.cpp) returns the submitted lists to the simulation even on skipped frames. The renderer copies 48 bytes per live seed into pages of up to 320 instances and reuses one indexed quad across all materials. [Particle.vert](../assets/shaders/Particle.vert) evaluates travel, spin, size, distance fade and the eight billboard lighting and orientation modes. [Particle.frag](../assets/shaders/Particle.frag) samples the material sprite and rejects transparent fragments.

[SceneGlow](../src/display/SceneGlow.cpp) samples scene depth directly in [ScaleDepth.frag](../assets/shaders/ScaleDepth.frag), avoiding the original depth reinterpretation at USA 0x1728F0. [GlowBlur.frag](../assets/shaders/GlowBlur.frag) samples three points 7/6 texel apart per axis. The second quarter-resolution pass also upsamples the halo and accumulates 60% new light with 40% history. A resolution change, a gap in scene submissions or a transition between early and deferred weapon drawing replaces the previous history. [GlowScale.frag](../assets/shaders/GlowScale.frag) adds the result over the full scene. Modes other than zero and four can reuse the quarter-resolution buffers for the subsequent screen blur.

For custom offscreen passes, `FrameSurface::GetFilterVertex()` returns the session’s borrowed triangle shader. Bind your own target through the recorder, use a count of three and compute UVs from the fragment coordinates and destination extent. Resume the main scene with `FrameSurface::Begin()` before drawing into it. Keep reduced-view submissions on the supplied attachment.

### Projectile tracers and sights

Subscribe to `graphics::Tracers` for the additive beam pass. [TracerBatch](../src/display/TracerBatch.cpp) keeps two endpoints per segment. The USA initialization hook at 0x165890 resolves the three textures, the builder at 0x165450 captures the endpoints and 0x159AA0 advances the timers. The title still chooses the projectile slot and sound. The first sprite draws at zero remaining ticks and the second expires one tick earlier. Sight requests last one picture, including a dropped picture.

The [vertex shader](../assets/shaders/Tracer.vert) constructs crossed planes and scrolls the UVs from the remaining lifetime. The single-plane sight uses the second half of the same index buffer. [Fragment shading](../assets/shaders/Tracer.frag) modulates the sprite with the beam tint. At most three batches are recorded, each with one texture and up to eighteen segments.

Two Veblensk samples with live shots and a test mod in ten views showed zero cursor movement across 0x178C9E to 0x178CA9. The original 4,608-byte projectile vertex area remained zero. Replaying two captured projectile types under a diagnostic projection with a test texture matched all 67,111 covered pixels of the expanded reference in both Vulkan modes. Host tests cover the laser ranges and consumption. A live laser comparison is pending.

### Screen filters

Subscribe to `graphics::ScreenTint` for the picture after the viewmodel and before the HUD. BLACK records its [tint](../src/display/TintFilter.cpp) at order zero. A negative order filters the source first. A positive order receives the result. Use the native surface borrowed from `Host.Direct3D->GetFrameSurface()` during startup. In the producer’s `Record` callback, call `surface->ApplyFilter(fragment, parameters, inputs)` directly under the existing recording lock. A false return leaves the colour target unchanged.

Supply an offline fragment module that writes every pixel. [Tint.frag](../assets/shaders/Tint.frag) shows how to read the scene with `texelFetch` at set 0 binding 2. Optional images start at binding 3. Fragment uniforms use set 1 binding 1. The shared [full-screen triangle](../assets/shaders/Display.vert) needs no vertex stream. The surface alternates two colour attachments, allocating the second only on the first filter. Subsequent draws retain scene depth. Do not retain either colour handle across filters or sample the active depth buffer.

BLACK’s filter replaces USA 0x16FF20. It derives hue and saturation from the environment and applies the scripted override before frame admission. The shader uses the scene’s green channel to modulate both ordered layers, rounding once per layer in the original eight-bit colour space. Inactive layers require no additional passes.

### Native canvas (mod ABI 79)

The exported [GameCanvas](../include/foundry/interface/GameCanvas.hpp) layout changed in ABI 79. In a title-thread UI handler, use `GetRuntime().GetFeatures().GetInterface().GetCanvas()` and pair each successful `Begin()` with `End()`. Coordinates span 480 lines and `GetWidth()` units across. Adjacent triangles using one image share a draw. Switching images, entering or leaving a clip, or drawing a runtime font preserves submission order. Nested rectangles intersect in the scissor without touching scene depth.

Bitmap text reads BLACK’s glyph metrics and normalizes horizontal placement for the display aspect. The first glyph’s left bearing cancels, matching USA 0xD9695. The prompt atlas and bitmap fonts share [material image](../src/display/MaterialImages.cpp) residency with the scene. Plain canvas headers carry no palette metadata. The static overlay shaders sample direct-colour and alpha images with clamped linear filtering.

For a device texture already owned by a mod, use `FrameSurface::DrawTexture` under the recording lock. Supply a live two-dimensional texture handle, a triangle span of `render::NativeVertex` and a clip in logical 640 × 480 pixels. The recorder consumes the vertices immediately. Schedule texture destruction after its final draw. In a producer’s `Record` callback the lock is already held. Outside recording use `Host.Direct3D->RecordFrame` and avoid calling the higher-level canvas inside that callback.

### Title interface (mod ABI 80)

The runtime constructs the scene renderer before HUD placement and artwork so those hooks wrap the native [interface batch](../src/display/InterfaceBatch.cpp). The scene texture cache outlives the canvas and its consumers.

BLACK queues its original 24-byte vertices. The [vertex shader](../assets/shaders/Interface.vert) transforms the logical position and converts packed tint to RGBA. The [fragment shader](../assets/shaders/Interface.frag) modulates the image or emits the solid tint. Quad runs share 384 indices for up to 64 rectangles. Strips, triangle lists and lines use the recorded vertex stream directly. Scissors and runtime overlays use the same logical pixels. Depth masks have a separate attachment allocated on demand so they cannot overwrite scene depth.

A raw palette selection at USA 0x26B530 copies the descriptor for the selected stage. Indexed images share a cached upload when the texture, physical palette offset and palette length agree. The worker receives no guest pointers. Mod ABI 86 replaces shader writers with [canvas materials](../include/foundry/host/render/DrawTypes.hpp). A material may select a packaged fragment shader, an image and four floating-point parameters. The fragment receives UV at location 0 and colour at location 1. The sampler is set 0 binding 2 and the parameter block is set 1 binding 1. Use `FrameSurface::DrawMaterial` during recording for a custom overlay. The recorder snapshots the parameters at draw time.

[CanvasFilters](../src/display/CanvasFilters.cpp) associates an immutable mip chain with the texel offset of a BLACK image. Workers publish completed atlases. The recording thread uploads only on first use and retires replacements in order. Changing filter strength reuses the resident image. [Glyph.frag](../assets/shaders/Glyph.frag) samples cached coverage where available and integrates quadratic contours at other scales. [Icon.frag](../assets/shaders/Icon.frag) selects the level from the pixel footprint. The original bitmap and alpha artwork remain usable while atlases are being built or when filters are disabled. Runtime fonts continue to use their own atlas.

### Linear interface textures

BLACK selects a film image at USA 0x121A90 before it restores the 2D state. The restore invalidates only the applied material. The next batch still samples the selected image. [Interface.vert](../assets/shaders/Interface.vert) normalizes pixel coordinates using the visible dimensions. Row pitch includes padding and affects uploads only.

The opening films alternate two 640 × 480 BGRA images with a pitch of 2,560 bytes. The native cache retains both across the intervening frame and tracks writes to each allocation. [Shape::Upload](../src/host/texture/Shape.cpp) submits whole-texel BGRA rows directly to the recorder, which snapshots the bytes for asynchronous playback. This avoids CPU pixel conversion. The title still decodes the film.

### Foreground resolution (mod ABI 81)

ABI 81 changed the [FrameSurface](../include/foundry/host/render/FrameSurface.hpp) layout. The first draw samples the render scale and drawable size. The scene uses the render scale. The title interface and canvas call `BeginInterface()` when drawing starts. A menu can start directly at the fitted display size. An existing scene at or above that size keeps its attachments.

For a smaller scene, the recorder publishes `BeforeInterface` and offers the colour transfer to `PassObserver::ResolveScene`. An observer that fills the destination returns true. Otherwise a bilinear draw fills the foreground. The interface always follows in a separate pass. Colour filters operate on the active picture. Call `BeginInterface()` to resume foreground drawing after a custom pass. A subsequent `Begin()` requests depth at that resolution. The first depth-aware draw resamples scene depth once with nearest filtering, or clears depth on interface-only pictures. Presentation applies the display curve to the composite.

### RenderWare material state

At USA 0x2DF30 the native [material adapter](../src/display/MaterialState.cpp) initializes the values used by the RenderWare getters and title material writers. Presentation and sampling defaults come from the title’s device request. At 0x29EF0 it commits the four texture selections and retires queued render and sampler changes. These are title data. The renderer accepts draw descriptions with explicit pipeline and image bindings. Opening or committing this cache records no GPU work. RenderWare program selection at 0x2F400 and 0x2F430 keeps the vertex identifier for the getter at 0x2F420 and publishes the selected pixel program’s stage field to the title. Each native pipeline binds its own packaged modules.

### Camera blur

[CameraFilter](../include/foundry/display/CameraFilter.hpp) takes the current surface, projected centre, two scale factors, intensity and normalized vertical bounds. BLACK advances the camera sample at USA 0x168A30 on every effects update. Above 1/128 intensity the [vertex shader](../assets/shaders/CameraBlur.vert) computes radial sample positions, clipping the first pass at the viewport edges before interpolation. A [four-tap pass](../assets/shaders/CameraReduce.frag) writes half-resolution colour. A [three-tap pass](../assets/shaders/CameraComposite.frag) blends it over the original RGB at the title’s byte opacity. Neither pass writes scene depth. The intermediate target is reused across frames.

### Measured guest writes

The cursor stayed fixed from 0x1EE836 to 0x1EEB49 in two sampled Veblensk frames, including the main effects block that previously wrote 2,976 bytes. The next scene began 2,888 bytes later in one sample. The interface setup accounted for 148 bytes, a further 24 preceded 0x1EEF3B and the remaining 2,716 preceded the next scene. The native renderer does not consume those commands. The camera blur and textured quad routines at 0x173C30 and 0x16B1E0 were inactive in these samples. The separate secondary camera path at 0x179041 still sets up its own title targets.

The native canvas removed the 1,608 bytes written by bFoundry’s own frame-end handlers between USA 0x20F8BF and 0x20F8C4. A Veblensk sample with a mod drawing clipped rectangles, bitmap text, a triangle and three prompts measured 1,280 bytes from 0x1EE836 to the next visit. Of these, 1,028 occurred in BLACK’s interface layer at 0x20BBFF and 80 in the front end at 0x20BC0A. The other 172 preceded 0x1EEF3B. These are cursor deltas for one camera and HUD configuration.

After moving BLACK’s 2D batches to the recorder, the two remaining eight-byte writes came from the HUD selecting its palette at USA 0xD9502. With native palette binding the cursor stayed fixed from 0x1EE836 to its next visit in a capture without any additional mods and across four consecutive frame intervals with threaded playback and an ABI 80 mod. The primary objective, reticle and lower mission hint appeared in native captures. This test covers one Veblensk camera. A stationary cursor there says nothing about startup, menus or unobserved effects.

A separate trace from device creation through the front end and Veblensk with intro films skipped recorded 1,360 bytes at startup, 8 more during the menu and 4,752 over two loading frames. After replacing material initialization and commit, the startup and menu counts were zero. The two loading frames still wrote 1,748 bytes each, including camera blur at 0x173C30 and program selection called from 0xCD0C4. The sampled gameplay frames that followed added zero bytes. Moving camera blur to the two native passes left 212 bytes from the vertex program selected at 0xCD0BF on one loading frame.

With native program selection, the startup, front end and Veblensk trace showed no further cursor movement. After removing the allocation, the debugger read zero for all four fields at USA 0x1EE836 on four consecutive frames in each of levels 0, 1, 4 and 8. Level 1 used synchronous playback. The others used the playback worker. The same Veblensk check passed with an independent ABI 82 producer. The stock control retained an allocated range and an advancing cursor. These samples cover the mission starts, leaving other cameras, weapons and effect variants to check.

### Threaded playback (mod ABI 76)

The native path records on the title thread. The playback worker owns Vulkan submissions. Before starting a picture the surface calls `Renderer::TryBeginFrame` once. Two presentation slots include the picture currently executing. Four queued partial batches also close admission to a new frame. Saturation permits up to one 30 Hz simulation tick of backpressure. A zero budget polls immediately. Once admitted, presentation transfers the batch and returns. Stock callers still use implicit frames.

A rejected picture has zero extent until its swap. It allocates no attachments, records no scene draws and never advances the recorder's frame index. Title pool progress includes skipped boundaries because they retain no title inputs. Persistent overlay updates keep only the latest contents per image and upload on next use. The normal path copies directly into command storage. Observer withdrawal, explicit drains and shutdown still wait for outstanding references to retire. Admission bounds the number of pictures, not the size of an individual producer's resource upload.

### Native output (mod ABI 75)

[Frame setup](../src/display/FrameSetup.cpp) calls the title's camera selection routine directly and snapshots the display gains, brightness and fade. The [output shader](../assets/shaders/Display.frag) evaluates the curve before the accessibility matrix in the same fullscreen draw. It works in the title's display colour space. For each normalized channel the expression is `clamp(pow(channel, 1.2) * 2.2 * (1 + brightness) * gain / 255 * fade, 0, 1)`. Observers receive the coefficients in `PresentInfo::Curve` before optional HDR encoding. A native frame uses no guest gamma table, ramp upload or swap parity. The streaming code reads native frame progress from the surface.

A 256-step Vulkan grey gradient in both playback modes differed from the USA Veblensk ramp by at most one eight-bit step per channel. The title truncates to a byte when building its lookup. The shader retains fractions until target conversion.

### Resident shader data

Check `Capabilities::MaxVertexStorageBytes` before creating a table. Zero means unavailable. Allocate with `Renderer::CreateBuffer(bytes, BufferUsage::VertexStorage)`, upload only changed ranges and set `DrawCall::VertexStorage` to the handle. The entire allocation is visible to the vertex stage at set 1, binding 2. Programs that read that binding must supply the table and stay within its bounds. For example, a row-major affine transform takes three consecutive vectors.

```glsl
layout(set = 1, binding = 2, std430) readonly buffer Transforms
{
    vec4 rows[];
};

vec3 transformPosition(uint first, vec3 position)
{
    vec4 point = vec4(position, 1.0);
    return vec3(dot(rows[first], point), dot(rows[first + 1], point), dot(rows[first + 2], point));
}
```

The table participates in descriptor caching. Replacing bytes between draws orders the transfer after earlier shader reads and before subsequent ones. Binding another table leaves existing descriptors intact for submitted commands.

### Shared scene entry points

[Scene.hpp](../include/foundry/graphics/Scene.hpp) and [Scene.glsl](../include/foundry/graphics/Scene.glsl) implement the ordered path. A scene borrows one recorder and reserves a bounded arena of affine matrices. Give the title and each mod a separate provider on that scene. Providers own their instances. The caller currently supplies resident geometry, the pipeline and the ordered section list.

1. Create instances with `Provider::Spawn`. Each consumes a contiguous world matrix followed by its joint matrices. Use `Update` only for changed poses. Recreate the instance if its joint count changes.
2. Call `Scene::Seal` once with stable camera slots. It uploads adjacent dirty poses together. With history enabled it keeps two banks, switching each changed pose independently. Static objects keep their bank. A change in history demand rebuilds the table. If the two-bank table exceeds device limits, retry without history.
3. Inside a pass call `Provider::Draw` for each run sharing state and bindings. Consecutive equal sections without individual bounds become instances. Runs over 512 references split in order. Each page carries two projections and a 16-byte reference per section. The vertex shader uses `FoundryObject()` to read the reference and `FoundryPosition` to transform rigid or skinned geometry. For velocity, use both matrix indices and projections. Check `History` before using the previous result.
4. Call `Scene::EndFrame` after the last view. Release an instance with `Destroy` during editing. Destroying a provider withdraws all its remaining instances while previously recorded draws retain their snapshots.

### Motion vectors

Mod ABI 87 adds one shared velocity target for the scene. The recorder samples demand at the start of each picture. An observer requests velocity on registration and withdraws the request by removing itself. Multiple consumers share one image. Keep the observer alive until removal returns and change registration only on the recording side.

```cpp
using namespace foundry::host::render;
renderer.AddObserver(observer, SceneOutput::Velocity);
// At shutdown, outside callbacks
renderer.RemoveObserver(observer);
```

Check `Capabilities::Velocity` and the actual `SceneInfo::Velocity` handle. On capable devices, [BeforeInterface](../include/foundry/host/render/PassObserver.hpp) publishes scene colour, depth and motion together, including at native resolution or on a picture without a HUD. The attachment follows scene depth across colour filters. It is cleared on each new scene and withdrawn before foreground draws. A Vulkan observer can read the velocity handle through [Pass::Read](../include/foundry/host/render/vulkan/Pass.hpp) during that callback. Sampling directly from a completed pass also works through `Pass::Open` and `Pass::Velocity`. Keep borrowed views within the callback.

The image is RGBA16Float at scene resolution. XY holds previous UV minus current UV with top-left origin and positive Y down. Z is one for a valid previous projection and zero for invalid or unsupported samples. W marks reactive surfaces. Use depth or other rejection tests for occlusion between objects. A 1920 × 1080 image occupies 15.82 MiB before device-specific alignment. When the last consumer leaves, the next picture retires the target. Unchanged poses keep their bank. Views without any instances defer allocating the transform table.

BLACK and mod providers use the same [DrawCall](../include/foundry/host/render/DrawTypes.hpp). Set `Velocity.Vertex` and `Velocity.Fragment` to an offline shader pair using the same bindings as the ordinary program. The recorder switches variants for motion passes. The view retains previous camera, transform and joint data automatically. Preserve a stable instance identity, set `Pose::Teleport` for a discontinuity and recreate the instance for a new skeleton. On a camera cut set `View::Cut`. A newly visible instance, resize, unsupported second bank or missing previous projection invalidates history.

* Include [Velocity.glsl](../include/foundry/graphics/Velocity.glsl) after the scene declarations. After assigning `gl_Position`, pass the previous local position to `FoundryVelocity`. For a rigid mesh this is its ordinary local position. [Character.vert](../assets/shaders/Character.vert) shows the previous joint palette for skinning.
* Include [VelocityOutput.glsl](../include/foundry/graphics/VelocityOutput.glsl) in the fragment stage. Call `FoundryWriteVelocity` with reactivity from zero to one after any cutout test. The pair uses varying locations two and three and fragment output two. Compile with `FOUNDRY_VELOCITY=1` for this variant.
* A fragment-only variant can call [FoundryReactive](../include/foundry/graphics/Reactive.glsl) for effects without a matching previous position. Water, ground cover, glass, particles, sparks and tracers use this path. Without a variant the draw preserves the underlying motion, as for projected shadows and decals. The sky currently has no valid motion.

A local Vulkan comparison combined horizontal object translation, vertical camera motion and an optional independently animated joint. All 65,536 motion pixels matched the reference on each of five frames in both playback modes for rigid and skinned geometry. The sequence included first use, a camera cut and a teleport. In a separate Veblensk run a mod enabled velocity during gameplay. GPU readback at 384 × 216 gave zero valid samples on the first picture, then 71,746 and 71,747 on the next two captures, two frames apart. All values were finite. These readbacks were excluded from timing runs.

### View fog (mod ABI 78)

Each `graphics::View` includes a `Fog` snapshot that also follows `RelativeTo`. In a fragment shader, include [Fog.glsl](../include/foundry/graphics/Fog.glsl) and declare a `FoundryFog` member in the std140 fragment block at set 1, binding 1. Copy `view.Fog` into the matching 32 bytes of fragment uniforms. After lighting, call `FoundryApplyFog(fog, color.rgb)` for geometry using a zero-to-one depth viewport. Particle or overlay shaders may choose their own blend.

The USA fog function at 0x16FAB0 receives RGB, density and view distance. [SceneFog](../src/display/SceneView.cpp) computes the linear ramp starting at 1% of this distance. The shader recovers pre-divide clip Z from fragment depth and reciprocal W and clamps the blend to the opacity at the distance limit. The native path uses full-precision RGB. It needs neither a separate depth texture nor an extra fullscreen pass.

At the USA Veblensk test camera the title selected a start distance of 1, a ramp end of 361 and a distance limit of 100. A 256-pixel offscreen Vulkan sweep of clip depth against the packaged fragment program differed by at most one eight-bit step across 768 channel samples in both playback modes.

### Registering a producer (introduced in mod ABI 77)

Implement [graphics::Producer](../include/foundry/graphics/Composition.hpp) and assign its address to `context.Graphics` in `Start`. The loader attaches it once startup succeeds. The object must live until `Stop` begins. Choose `context.DrawOrder` during startup. Negative orders run before BLACK, positive orders after it, and equal priorities follow startup order. BLACK registers first at zero. A mod needs no dependency on another graphics mod.

Set `context.DrawViews` to a span of stable camera identifiers before returning from `Start`. An empty span selects only `graphics::Viewmodel`. To subscribe to the primary and first-person views, declare `static constexpr std::array Views = { graphics::World, graphics::Viewmodel };` and assign `context.DrawViews = Views;`. The loader consumes the span during registration. Each camera has an independent scene, provider and history. Keep separate instance handles for each camera. A registration may request at most 32 distinct identifiers. Unsubmitted cameras receive no callbacks.

The runtime performs the seal and end steps above. It calls every producer's `Prepare` before sealing, then every producer's `Record` in the same order. Check `view.ID == graphics::Viewmodel.Value` for the first-person pass. Use `owner.Draw(0, ...)` with the provided camera extent, BGRA8 color and Depth24Stencil8 depth. The title's [producer](../src/display/SceneRenderer.cpp) uses this same contract. In this pass the camera includes the common weapon parent when present. History is off until a consumer requests it.

Both callbacks execute synchronously on the recording thread under the device lock. Do not call title code, reenter Direct3D or change registrations. Keep per-frame references local to callbacks. The loader withdraws a producer and releases its instance slots before calling `Stop`, including during live disable. The mod owns its buffers and shaders. A callback exception disables that producer for the affected view until reload.

The higher-level examples below cover proposed pass scheduling, velocity images and future assets.

### Opaque and translucent world

The main list at USA 0x1EE94B goes through `graphics::World`. It shares the title producer, physical write tracking, material images and strip buffers with the viewmodel. The producer caches the order by material kind and unsigned key, following the main comparator at 0x156D80. Ordering changes leave geometry resident. Each distinct transform gets an instance. [MeshCache](../src/display/MeshCache.cpp) packs each mesh’s 16-bit index ranges in strip order and binds a shared vertex window starting at the smallest referenced index. A single provider submission carries all valid sections. Strips retain separate primitive boundaries and the recorder can split large lists at the instance block limit. The cache tracks index writes per strip and vertex changes per window. Water uses the same cache for direct indexed batches. Submission replaces the whole guest list. Unimplemented material kinds are absent.

[World.vert](../assets/shaders/World.vert) consumes the 28-byte position and two UV pairs used by material kind one. [World.frag](../assets/shaders/World.frag) applies the light map's subtractive colour and intensity to the surface detail. USA 0x1714F0 binds these programs and the two images. The second material method at USA 0x16EA90 uses a signed byte at parameter offset 0x20 and the unsigned title frame count. [WorldScroll](../include/foundry/display/Surface.hpp) takes the signed remainder using the exact binary scale from 0x295CA8. The vertex shader adds it to both detail axes. Light map coordinates stay fixed. All stationary strips in a run share one uniform upload.

All 206 kind-one strips at the Veblensk test position were stationary. A local 256 × 256 Vulkan comparison used a moving two-axis gradient and an independent fixed light map. All 65,536 pixels matched the CPU reference in each playback mode across eight stationary and moving bands. The [host test](../tests/host/SkinningTest.cpp) checks all 256 signed rates including counter values on both sides of the high bit.

Material eight at USA 0x171350 uses the 36-byte [GlossVertex](../include/foundry/black/DrawMesh.hpp) layout at 0x289DB4. [Gloss.vert](../assets/shaders/Gloss.vert) projects the local view direction and attenuates the highlight with distance before interpolation, following the program at 0x2A8398. [Gloss.frag](../assets/shaders/Gloss.frag) uses base alpha to mask the third, clamped image and adds the highlight to the diffuse result before fog.

A local 256 × 256 Vulkan test compared 64 patches with varying base and light map alpha against a CPU projection and blend. Maximum channel error was under one 8-bit step in all four runs at distances two and ten with synchronous and worker playback. The first opaque submission grew from 364 to 372 meshes in Vratska Dockyard and from 309 to 326 in Naszran Foundry.

The list at USA 0x1EE9A5 uses `graphics::Translucent`. Its comparator at 0x156DA0 breaks ties on descending signed depth. The two world views have independent transform handles. Both take the original packed 24-byte stream for [vertex colour](../assets/shaders/Color.vert) or [lit surfaces](../assets/shaders/Surface.vert). The material flags select depth writes, face rejection and alpha, additive or reverse subtractive blending. The colour and diffuse lighting shaders apply the cutout threshold to texture alpha. Each indexed image and palette pair remains independently resident, so a second draw can select a different palette in the same frame.

[Surface lighting](../src/display/Surface.cpp) expands the nine signed coefficients from the title's lighting sample into a world-space quadratic. [Surface.frag](../assets/shaders/Surface.frag) evaluates it using the interpolated normal for rigid material two. The skinned programs rotate it into local coordinates before shading.

### Ground cover

Subscribe to `graphics::GroundCover` for the unit ground-cover pass. The title can submit more than one unit in a frame. The [title producer](../src/display/SceneRenderer.cpp) calls the CPU visibility and wind update at USA 0x1764B0. It replaces the outer setup and the inner submission, including the per-patch constant uploads. The new draw uses the current wind direction. The original setup read the direction before the update.

Inside `Record`, procedural geometry can use the shared recorder's `Draw` with its own vertex storage and uniforms. [GroundCover](../src/display/GroundCover.cpp) keeps up to 64 KiB of packed placement words per resident strip. Distance sorting changes the order of the small instance records. Each instance references its original placement slot. [GroundCover.vert](../assets/shaders/GroundCover.vert) unpacks XYZ and brightness, bends unanchored vertices and fades out the last placements. A batch draws the mesh's index prefixes in descending distance order. Only consecutive identical prefixes merge into one instanced draw. The Veblensk rubble capture used 13 patches in one batch.

### Character and first-person skin input

The character list at USA 0x1EE994 uses `graphics::Characters`. The character and first-person lists share the [skinning functions](../include/foundry/display/Skinning.glsl), base texture sampling and geometry residency. They retain distinct camera, ordering and animation state. Character transforms remain in world space. Pose handles follow the remap, bind matrices and parent when draw order changes. The active skeleton pointer participates in sharing within a frame. It can alternate between animation buffers without changing the instance. The character captured at Veblensk uses a signed joint offset of -1, so the input window includes the transform immediately before the skeleton base. Both [Character.vert](../assets/shaders/Character.vert) for kind five and [Skin.vert](../assets/shaders/Skin.vert) for kind seven build one weighted matrix per vertex. Positions include translation and normals use only the linear part. USA 0x173257 copies the mesh transform through 0x15D570. The material-five shader setup at 0x16F2D0 rotates the irradiance into that basis and applies the firing override at 0x16F394. Character vertices evaluate the polynomial on the weighted local normal, preserving shortening at blended joints. The colour fragment program handles the cutout, fog and optional velocity. Material kind selects the skin program independently of the view. A half-length normal under unit directional light gave channel value 127 on every pixel of a 64 × 64 Vulkan target in both playback modes.

The first BLACK-specific pieces are [the display records](../include/foundry/black/DrawMesh.hpp), [the palette conversion](../src/display/Skinning.cpp) and [the vertex input](../include/foundry/display/Skinning.glsl). The shared scene has no dependency on those pieces. On the verified kind-seven path, pass the skeleton, joint remap and inverse binds to `BuildSkinPalette`. The entry transform is separate. Use `SceneTransform` for it. The result and palette form the same `graphics::Pose` that a mod supplies.

The material selects the rigid or animated path for each sorted entry. Treneska and Dockyard can add a rigid kind-four attachment after the first kind-seven weapon submission. Both types share the same list and keep their original order. Fold the common parent into the view only for purely animated first-person lists. Rigid attachments use their object matrices for lighting. The mixed-list playback test inserts and removes an attachment between two animated sections.

The input shader takes the existing 36-byte stream. Joint references count matrix rows. A palette index therefore equals the encoded offset divided by three. Each weight is an unsigned normalized byte. The title shader accumulates four influences directly. Re-normalizing the sum changes vertices where quantization left the total below 255.

A local USA Veblensk debugger capture at the first-person list call (0x1EE97C) and the first strip submission (0x173279) supplied two strips with 5,905 and 2,927 indices and a 44-joint palette. All 528 affine components matched the title's palette. An offline side projection of the captured geometry at 256 × 256 covered the same 12,172 pixels in the independent CPU reference and in both Vulkan playback modes on an RX 7600. This checks stream layout, skinning and triangle assembly. The test used a diagnostic projection and solid colour. The capture remains local.

[SceneView](../src/display/SceneView.cpp) snapshots the active display projection at the start of each view. The title stores row-vector matrices. Using their memory order as columns and inverting clip Y reproduces the camera's top-left viewport fractions. For first-person sections sharing a parent, call `view.RelativeTo(parent)` and supply poses relative to that parent. Give this view its own stable ID. A second Veblensk capture compared the projection and weapon transform from before list submission with BLACK's combined matrix immediately before the first indexed draw. With a 1920 × 1080 target the two Vulkan recording modes matched the combined-matrix replay on all pixels, including 76,592 covered pixels. Applying the world and projection transforms separately per vertex changed seven edge pixels on this capture. The native runtime now replaces the unsorted first-person list and shares a single palette between entries with identical pose inputs. The vertex and index buffers track changes in physical memory, falling back to hashes without write tracking. [Material images](../src/display/MaterialImages.cpp) retain compressed mip chains on capable devices and decode unsupported formats on upload. Palette writes and pixel writes invalidate independently.

### Reflective surfaces

Weapon effect setup resolves `GunReflectMap` once per level. [Reflect.frag](../assets/shaders/Reflect.frag) uses base RGB for diffuse colour and base alpha as the mask for the environment sample. It applies fog after combining the two and writes opaque alpha. A missing map leaves diffuse lighting intact.

The [shared vertex functions](../include/foundry/display/Reflection.glsl) evaluate lighting and project the reflected ray before interpolation. Kind seven rotates the lighting coefficients into the weapon frame. BLACK substitutes `1 - x² - y²` for `z²` before skinning, which matters when blending joints shortens the normal. The firing flag adds the muzzle light to the same coefficients.

[Reflect.vert](../assets/shaders/Reflect.vert) uses world-space lighting for rigid kind-four meshes. The native draw derives its reflection frame from the current camera. The captured title draw retained the last weapon orientation in constants 14–16, so rigid highlights can differ during recoil.

A local 256 × 256 Vulkan test used 64 packed normal directions, two joint weights, four mask values and a gradient environment map. With the captured idle and firing constants from Veblensk, threaded and synchronous playback produced identical images. Each channel differed by at most one 8-bit step from an independent CPU evaluation. This checks the weapon shader in isolation.

### Offline shader builds

The native path loads SPIR-V from `assets/shaders`. Display filtering and the optional HDR10 encoder share a fullscreen vertex module. The native canvas and the debugger share an overlay pair. The runtime contains no NV2A decoder or shader translator. Vulkan still creates device pipelines from the packaged modules.

Run `bash tools/shaders.sh` after changing GLSL or its includes. Run `bash tools/shaders.sh --check` with the same glslang version to validate and byte-compare each module. Add new modules to the runtime package in CMakeLists.txt. Deploy the compiled modules alongside the other runtime assets. Neither glslang nor SPIRV-Tools is needed to play.

## What a caller writes

A weapon is one model instance. Its mesh sections, materials, skeleton and local attachments come from the asset. Create it on equip, submit a pose when it changes and destroy it on unequip. Persistent scenery needs no per-frame transform update.

```cpp
namespace example
{
    using namespace foundry::graphics;

    Result<Instance> Equip(Provider& owner, Identifier model, const Affine& world)
    {
        auto asset = owner.Assets.Request<Model>(model);
        if (!asset)
            return std::unexpected(asset.error());

        return owner.Scene.Spawn({ .Source = asset->Get(), .World = world, .Space = ObjectSpace::Viewmodel });
    }

    Result<void> Animate(Provider& owner, Instance weapon, const Affine& world,
                         std::span<const Affine> skin)
    {
        return owner.Scene.Update(weapon, { .World = world, .Skin = skin });
    }
}
```

BLACK can call `Equip(title, Identifier("foundry:rifle"), world)`. A mod can call `Equip(mod, mod.Identify("carbine"), world)`. The names are illustrative. Both calls use the same implementation, validation, visibility and history. The graphics service has no concept of a weapon ID, XBE address or mod-specific file format.

The runtime supplies the same owner-bound `Provider` to the built-in title adapter and each loaded mod. It derives a scope from the [loader identity](../include/foundry/ModIdentity.hpp) and a unique load generation. Only the runtime opens and seals frames, selects the presentation target and submits work to the device.

## What changes each frame

| Frequency | Public operation | Renderer work |
|---|---|---|
| Package load or level stream | Request, publish or replace typed assets | Validate dependencies, prepare immutable revisions and schedule uploads |
| Spawn or destruction | Create or release an instance, attach parts, set material overrides | Allocate or invalidate a stable slot and update section membership |
| Animation or movement | Update a transform, skin palette, bounds or material parameters | Coalesce dirty ranges and upload only changed data |
| Visibility | Supply a camera and optional candidate ranges for that view | Cull eligible objects, select LOD and generate commands |
| Effects and UI | Fill transient vertex, index or instance spans in frame storage | Consume bounded streams in the requested order |
| Feature or layout change | Register passes, declare outputs or update view configuration | Compile a new schedule and warm compatible pipelines |

**Unchanged objects need no scene edits.** BLACK can still provide an ordered visibility list every frame. A single `Update` is convenient for a sight. For a crowd, an owner reserves contiguous transform and pose spans, writes them directly and commits once. The public operations must have identical semantics in both forms. A producer with existing arrays can use the bulk overload directly. A producer evaluating poses can fill the reservation in place.

```cpp
namespace example
{
    template<class Evaluate>
    Result<void> UpdateSquad(Provider& owner, std::span<const Instance> actors, Evaluate&& evaluate)
    {
        auto edits = owner.Scene.ReservePoses(actors);
        if (!edits)
            return std::unexpected(edits.error());

        if (!evaluate(actors, edits->GetWorlds(), edits->GetJointOffsets(), edits->GetSkin()))
            return std::unexpected(Error::InvalidData);

        return edits->Commit();
    }
}
```

The evaluator writes one world transform per instance, with skin matrices concatenated in the same order. The reservation exposes one joint offset per actor and a final end offset. Reject duplicate or foreign instances, stale handles and incompatible skeleton revisions before publication. Rigid instances contribute zero joints. Calling `Commit` consumes the reservation. Returning early abandons it.

### Views and order

* A view has a stable identity, a role, a camera, an extent and a cut flag. Roles include main, viewmodel, auxiliary, shadow and overlay. BLACK and mods can add views. Sharing an instance between two views never duplicates its mesh or overwrites either camera's history.
* Each view can include an owner's persistent population automatically or accept an explicit candidate list for selected groups. Entries refer to instances and section ranges. An omitted explicit group is empty for that frame. Mod-owned objects remain eligible when BLACK supplies a list for its own group.
* The default for authored lists is exact order. A producer may opt runs into opaque reordering. Preserve stencil dependencies, transparency, feedback, UI order and the placement of the weapon before or after effects. Use stable compaction or direct draws for ordered runs. Never sort across a barrier.
* BLACK's adapter maps [display entries](../include/foundry/black/Display.hpp) to instances during collection, before sorting loses owner information. Carry the original row index through sorting. Handle inline attachments and direct callers too. A row without a stable owner can submit transient geometry with invalid history. Guessing identity from a reused address causes ghosting.
* A title list can cross the guest boundary once per list or run. Its visibility is authoritative where game logic depends on it. Skip redundant culling for already visible rows. Use the transient writer for procedural meshes and debug lines. Repeated geometry such as particle quads can use indexed instances with a shared buffer.

### GPU scene and command generation

Keep device-resident tables for meshes, sections, materials, instances, transforms, poses and texture descriptors. Separate frequently updated fields from bounds and stable section data. Store vertices **and indices** in persistent ranges. Keep CPU handle generations and owner checks out of the shader's inner loop. Resolve live handles to dense indices while sealing the frame.

For GPU-driven drawing, group compatible sections by pipeline, vertex layout, index type and geometry page. A compute pass can cull, compact visible references and emit indexed indirect commands and counts. The vertex stage resolves each visible instance through the draw or instance index. Schedule upload → cull → indirect and shader reads through declared dependencies. Never read the visible count back to the CPU.

For bindless textures, prefer bounded descriptor arrays per frame slot. Update only idle slots, or use supported descriptor update features with explicit lifetime tracking. Check descriptor limits, non-uniform indexing, draw parameter access, indirect count and multi-draw support separately. With limited features, bind smaller material tables and build direct or instanced commands from the same scene. Small or already sorted lists may be cheaper this way even on a high-end GPU. Select the path per run from measured costs. The null backend still advances frame and retirement state.

The current [Vulkan backend](../src/host/render/vulkan/VulkanRenderer.cpp) already uses dynamic rendering, synchronization2 and timeline semaphores. Extend [capabilities](../include/foundry/host/render/RenderTypes.hpp) for the new paths. Keep API-specific descriptors and command buffers inside the backend. No mandatory new graphics API, shader compiler dependency or second renderer.

## A mod contributes a pass

A pass can declare a transformation of a named output. The graph supplies the incoming version and publishes a fresh version for following consumers. An independent temporal effect can run on a scene with either provider's models.

```cpp
namespace example
{
    Result<Registration> AddTemporalFilter(Provider& owner)
    {
        auto program = owner.Assets.Request<ComputeShader>(owner.Identify("temporal_filter"));
        if (!program)
            return std::unexpected(program.error());

        constexpr std::array Inputs = { Image::Depth, Image::Velocity, Image::HistoryValidity };
        return owner.Graph.Transform({
            .Name = owner.Identify("temporal_resolve"),
            .View = ViewRole::Main,
            .At = Anchor::BeforeOverlay,
            .Target = Image::SceneColour,
            .Reads = Inputs,
            .Kernel = program->Get(),
            .History = HistoryMode::PreviousOutput,
        });
    }
}
```

This shorthand describes a full-image compute pass. Dispatch dimensions come from the output extent and validated workgroup size. The shader reads the incoming colour, the three named inputs and an optional previous output. It writes a distinct colour version. The runtime binds neutral history and marks it invalid on a first frame or cut. Missing compute support or an unready program leaves the input connected to the next consumer. Keep the returned move-only registration alive to retain the pass.

### General graph API

| Operation | Contract |
|---|---|
| `Graph.Add` | Declare raster, compute or transfer work with typed image and buffer inputs, outputs, subresource ranges, access modes, extent rules and the views it accepts. |
| `Graph.Transform` | Insert a filter on one versioned output. Chain filters in declared order. |
| `Graph.Replace` | Supply an alternative producer for a replaceable slot. Preserve required outputs, formats, depth convention and scheduling constraints. |
| `Graph.Export` | Publish a named optional output for other passes. A handle is valid for its declared view and frame only. |
| `Graph.History` | Request the last valid output for a view. Keep previous and current versions distinct across frames in flight. |

Pass authors can supply a shader and bindings, or a recording callback for custom work. Call the setup function when compiling the graph. Call a recording callback once per scheduled pass and view, with a restricted encoder and a snapshot of its declared inputs. The encoder supports drawing scene ranges, dispatch, copies and indirect execution. It cannot access guest memory, mutate the graph, submit a queue or retain borrowed resources. A material extension can select a pipeline or bind a parameter block without a callback per draw.

1. Resolve typed slots and explicit before/after constraints. Use stable namespaced IDs to order otherwise independent filters. One producer owns each version. Conflicting exclusive replacements require an explicit selection. Never pick one by load order.
2. Start at presentation, requested captures, exports with live consumers and declared side effects. Remove unreachable work. Ask scene producers for exactly the live outputs. Reject missing required producers, cycles and incompatible formats, samples or extents. A previous-frame read creates no same-frame cycle.
3. Compute resource lifetimes and transitions. Alias transient memory only for compatible non-overlapping uses with proven completion across queues. Preserve a previous image when the game samples the target it is writing. Use separate logical versions even when guest addresses overlap.
4. Compile immutable schedules off the critical path and cache by view configuration, capabilities, feature set and layout revisions. Change camera constants and transforms without recompiling. Swap schedules at frame boundaries. Keep the last valid plan on a failed edit, excluding any owner being unloaded. Always keep a valid built-in schedule for each supported configuration.

With the filter enabled, the main view uses these dependencies.

```text
scene data → visible instances → opaque → ordered effects → scene colour v1
                                   └─ depth, velocity, validity ─┐
scene colour v1 + previous output ────────────────────────────────┴→ temporal filter
                                                                      ↓
                                                             scene colour v2
                                                                      ↓
                                                               overlay → present
```

Real views can have different order. An auxiliary view sampled by the main view precedes that read. A weapon composited after a temporal filter cannot contribute to its inputs. Give it a separate view and history if a later consumer needs weapon velocity.

### Motion and materials

Standard shader inputs include view constants, dense instance and material indices, transform and skin tables, texture bindings and a parameter block validated against a versioned layout. Author shaders offline and ship validated SPIR-V variants. The template declares supported outputs and deformation behavior. A variant key includes pass, layout, supported features, attachment formats and sample count. Matrices, colours and timestamps are data.

Use unjittered projections for velocity. Define it as **previous UV minus current UV**, with top-left origin, +Y down and normalized coordinates in the same view. Expose jitter separately. Depth metadata includes projection, range and reverse-Z. Scene colour before output encoding is linear, with colour space and exposure recorded in its description.

When velocity is requested, use current and previous camera, object and skin data for each visible part. Advance history once per rendered scene frame, independently of repeated presents, generated frames and additional passes. Reset validity on first use, generation or skeleton changes, camera cuts, teleportation, missing prior visibility and incompatible resizes. Custom deformation must provide previous positions or declare invalid history. Transparent or unsupported pixels get a validity or reactive mask. Without consumers, omit velocity attachments, history-only shader work and extra history storage.

## Standard asset API

An asset has a public name where needed, a typed live handle and immutable content revisions. Two soldiers can share one model and material while retaining independent poses and motion. Graph targets are frame resources, outside the asset catalog.

### Package, disc and procedural inputs

Use [Identifier](../include/foundry/Identifier.hpp) and the manifest namespace for public names. Resolve names outside frame submission. Keep canonical strings for collision checks at registration. Use [package paths](https://github.com/raonygamer/bRunner/blob/dev/include/runner/package/Path.hpp) rooted at `ModContext::Directory` for both loose files and archives. A package can include an optional `assets/catalog.json` like this one for `range:carbine`.

```json
{
  "schema_version": 1,
  "assets": [
    { "name": "body", "type": "mesh", "source": "meshes/body.mesh" },
    { "name": "finish", "type": "texture", "source": "textures/finish.texture" },
    {
      "name": "metal",
      "type": "material",
      "template": "foundry:opaque",
      "textures": { "base_colour": "range:finish" },
      "parameters": { "roughness": 0.35 }
    },
    {
      "name": "carbine",
      "type": "model",
      "parts": [
        { "mesh": "range:body", "section": 0, "material": "range:metal" }
      ]
    }
  ]
}
```

The paths are catalog-relative. File suffixes are illustrative. Keep metadata readable and bulk data in binary ranges. An offline importer can turn an artist's scene into the same descriptions that BLACK publishes from a streamed unit. Avoid requiring runtime parsing of authoring formats or repackaging the disc. The asset API defines the following typed payloads independently of their file formats.

| Type | Required contract |
|---|---|
| Mesh | Vertex formats, strides, bytes, optional 16/32-bit indices, sections, topology, LOD ranges, conservative bounds and optional joint remap |
| Texture | Dimension, extent, layers, faces, format, colour space, mip ranges and pitches. Samplers are separate. |
| Skeleton | Stable joint order, parent indices, bind and inverse bind transforms. Validate remaps and reject cycles. |
| Shader | SPIR-V, stage, entry point, binding layout version, required features and permutations |
| Material template | Vertex requirements, texture and parameter schemas, raster/depth/blend state, phases and output variants |
| Material | Template, texture and sampler bindings, immutable defaults and optional per-instance parameters |
| Model | Nodes, local transforms, mesh sections, materials, optional skin bindings and named attachment sockets |

Use metres, Y up, +Z forward and row-major 3×4 affine transforms multiplying column points. The world transform maps model to world. Skin matrices include the inverse bind and map bind space into posed model space. A missing skin update preserves the current pose. Supply explicit reset commands for bind pose and discontinuities. An animated model must supply bounds covering the pose or disable bounds-based rejection.

### Publish the same model from memory

BLACK can publish a model when its unit loads. A mod that generates geometry uses the same operation. Here the input mesh and surface are already registered. The caller keeps the returned lease with the level or package. The model retains both dependencies and copies the part descriptions before returning.

```cpp
namespace example
{
    Result<foundry::assets::Lease<Model>> PublishModel(Provider& owner, std::string_view name,
                                                       std::span<const ModelPart> parts)
    {
        return owner.Assets.Publish<Model>(owner.Identify(name), { .Parts = parts });
    }
}
```

`Request<Model>` finds the published asset by the same name. Publishing a duplicate is an error. A package catalog and an importer are alternative sources for the same definition.

### Lifecycle

1. **Declare.** `Mount` publishes a package catalog. `Publish<T>` accepts validated data from any owner, including a BLACK importer or a procedural mod. Copy borrowed bytes before returning or transfer an owned allocation. Unnamed unit data can use load-scoped handles. Only expose a public name where the source identity is stable. A guest address alone is insufficient.
2. **Stream.** `Request<T>` returns a move-only lease on a typed asset without waiting. A wrong type or unknown name fails immediately. Coalesce pending work. Follow dependencies on workers, upload through bounded staging, and report progress through `GetState` and `GetError`. Include the owner, dependency chain and failure reason. Reject escaping paths, duplicate names, cycles, invalid ranges, excessive decoded sizes and incompatible shader bindings.
3. **Use.** A lease pins the asset until the lease expires. Spawn and pass registration take independent pins on success. A temporary lease can then go out of scope, even while streaming continues. Failure leaves no new pin. A pending model can already have a transform and animation state. Draw a declared compatible proxy or skip the optional instance until ready. An essential title asset must pass a readiness check at its loading boundary. Never wait for IO or shader compilation inside frame submission.
4. **Replace.** Bind material overrides to a specific instance or register a reversible replacement of a public asset. Validate the full dependency set before publishing at a frame boundary. Apply the same exclusive conflict policy as pass replacements. Retain the previous revision on failure. Incompatible layouts need a new handle, rebinding and history reset. Compatible revisions keep the logical handle.
5. **Retire.** Drop pins when a unit leaves, a registration ends or its owner stops. Keep a revision alive while a worker, recorded frame or GPU submission references it. Recycle slots with incremented generations, reserving zero for invalid handles and retiring exhausted slots. Evict unpinned content to stay inside resident, staging and in-flight budgets. Stream coarse mips first where possible. Cancel or defer work before exhausting a budget.

The asset library can serve additional types without depending on graphics. The first consumers are meshes, textures and materials. Audio, scripts and gameplay definitions keep their existing owners.

## Ownership and threading

* Only scoped services can mutate their owner's instances. A mod attaches to another provider through an explicitly published socket or override point. Reject attachment cycles. Detach safely when a parent disappears. Read-only scene queries return stable handles or immutable snapshots.
* Apply scene edits on the title thread. Workers can produce data in disjoint reservations and hand completed ranges to the owner. Seal a snapshot for playback. Coalesce multiple updates to one instance, retain the preceding rendered state for history and pass immutable frame data to the existing recorder. Avoid an intermediate queue of decoded GPU commands. Keep guest pointers out of recorded frames.
* Span parameters are borrowed through the call. A move-only reservation exposes writable spans until commit or cancellation. Commit publishes the completed ranges atomically. Abandonment publishes nothing. Validate scope, generation, counts, byte budgets and layout compatibility. Split oversized batches or report capacity failure without partial publication.
* Stage registrations until startup succeeds. The [loader](../src/mods/ModManager.cpp) can discard a failed start without calling Stop. On live disable, prevent new callbacks, withdraw future work and drain existing CPU callbacks **before** Stop can destroy their state. Release module-owned deleters before closing its library. Deferred GPU destruction uses runtime-owned data only. A GPU fence alone cannot guarantee callback safety.
* Preserve debugger inspection of active owners, schedules, resources, skipped passes, upload volume and history invalidations. Dynamic pass installation should never require a device-wide idle during ordinary play.

## Performance and acceptance

### Veblensk scene timing

A Linux USA comparison at `429110b6` used the same Release binary (`-O1 -DNDEBUG`) with and without `--native-renderer`. Both paths used Vulkan on an RX 7600, `--gpu-threads=2`, 8-bit colour, an 800 × 600 headless display, 35% render scale, vsync off and a 30 FPS cap. Each process started with a fresh profile. The debugger placed the player in unit one at (-72.4, -3.698, 33.92) with heading -1.18, pitch zero, HUD and weapon enabled.

An independent timing mod measured elapsed time on the title thread from USA 0x1EE836 to 0x1EEB49. It read the renderer's smoothed GPU timer at the end of that interval. Each sample window began one second after scenario readiness and lasted six seconds (180 scenes). Neither native window registered a skipped frame.

| Run order | Title median (ms) | Title p95 (ms) | Title p99 (ms) | Median smoothed GPU time (ms) |
| --- | ---: | ---: | ---: | ---: |
| Stock 1 | 1.053 | 1.774 | 2.239 | 0.258 |
| Native 1 | 0.350 | 0.490 | 0.656 | 0.200 |
| Native 2 | 0.383 | 0.491 | 0.598 | 0.219 |
| Stock 2 | 0.854 | 1.107 | 1.307 | 0.261 |

The title interval covers scene submission. It excludes later interface work, presentation and asynchronous CPU playback. The GPU timer covers the frame and weights each new reading by one eighth. The two paths still differ in effect coverage. These measurements do not establish full-frame parity or uncapped throughput.

A separate diagnostic run instrumented all three RenderWare draw wrappers (USA 0x2ABC0, 0x2ABE0 and 0x2AC00) and the corresponding indexed, sequential and inline XDK entries (0x269F10, 0x269E40 and 0x269C90). The stock control reached the indexed and inline pairs over 500 times each. No probe at these six sites fired during native startup through the title screen, Veblensk gameplay or automatic fire in Tivliz. Both mission runs crossed the scene start and end probes at least 501 times each. These probes measure draw entry coverage only. In this build the intro film quads reached the interface batch without a texture. Other sequences and inline command writers still require coverage.

### Uncapped 20% runs

Linux USA, Ryzen 5 9600X, Radeon RX 7600 with RADV, Release with `-O1 -DNDEBUG`, 8-bit colour and dummy SDL audio. These measurements include the native water pass. The first series at `1700f148` skipped material kind eight, which was present in Dockyard. The launch used `--uncapped`, VSync off, debug HTTP for placement, no instruction debugger and a private headless Gamescope display. At 1920 × 1080, `BeforeInterface` reported 384 × 216 and the presentation source was 1920 × 1080. At 800 × 600 these were 213 × 120 and 800 × 450.

An independent mod sampled the same scene boundaries as above, the title frame counter and recorder totals. A pass observer timestamped playback start, presentation and frame end in memory. Each window lasted eight seconds after a three-second warm-up for Veblensk or twelve seconds for other levels. Veblensk used the position above. The other views used the first unit spawn. The rate counts completed backend presentations. The 1% low is the reciprocal of the mean of the slowest 1% of frame intervals. No sampled window had a skipped or repeated picture. These are short gameplay samples, independent of physical display refresh.

| Scene | Playback | FPS | 1% low | Title CPU ms/frame | Playback worker CPU ms/frame | Mean smoothed GPU ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Veblensk | Worker | 1,592 | 751 | 0.623 | 0.255 | 0.318 |
| Veblensk, 240 Hz display | Worker | 1,570 | 747 | 0.629 | 0.253 | 0.320 |
| Veblensk | Synchronous | 993 | 572 | 0.962 | — | 0.324 |
| Veblensk, 800 × 600 | Worker | 1,491 | 693 | 0.662 | 0.256 | 0.215 |
| Vratska Dockyard | Worker | 2,083 | 814 | 0.473 | 0.308 | 0.354 |
| Graznei Bridge | Worker | 2,137 | 932 | 0.464 | 0.242 | 0.291 |

The other runs used a 1,000 Hz virtual refresh. CPU times are per-thread scheduled runtime from Linux `schedstat` divided by completed frames. They overlap each other and the GPU. In the first run the title thread consumed 99.1% of one core. Scene submission averaged 0.111 ms of elapsed time within that thread. The main event thread used 0.021 ms CPU per frame, SDL audio 0.007 ms and the remaining 19 threads combined 0.001 ms. Total CPU time was 0.907 ms per frame across 1.44 cores. The corresponding synchronous run used 0.992 ms per frame across 0.98 cores.

#### With projected highlights

The repeat covered all eight missions at 1920 × 1080 with a 1,000 Hz virtual display and the same placement and timing procedure. CPU columns measure scheduled time per completed frame. The p99 column measures the 99th percentile of elapsed intervals between backend presentations.

| Scene | FPS | 1% low | p99 ms | Title CPU ms | Worker CPU ms | Total CPU ms | Mean smoothed GPU ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Veblensk | 1,568 | 722 | 1.031 | 0.630 | 0.250 | 0.910 | 0.320 |
| Treneska Border Crossing | 2,568 | 1,087 | 0.688 | 0.377 | 0.295 | 0.694 | 0.344 |
| Naszran Foundry | 1,962 | 791 | 0.867 | 0.502 | 0.270 | 0.796 | 0.319 |
| Tivliz Asylum | 2,038 | 832 | 0.821 | 0.484 | 0.232 | 0.740 | 0.284 |
| Naszran Town | 2,726 | 1,015 | 0.673 | 0.362 | 0.186 | 0.571 | 0.284 |
| Vratska Dockyard | 1,980 | 831 | 0.873 | 0.499 | 0.312 | 0.835 | 0.359 |
| Graznei Bridge | 2,095 | 955 | 0.852 | 0.473 | 0.241 | 0.736 | 0.292 |
| Spetriniv Gulag | 2,944 | 1,148 | 0.587 | 0.335 | 0.196 | 0.553 | 0.262 |
| Veblensk, synchronous | 1,011 | 653 | 1.337 | 0.955 | — | 0.982 | 0.325 |

In Veblensk the worker run completed 12,560 frames in 8.010 seconds, 55% more frames per second than synchronous playback. Title scene submission took 0.105 ms on average. Worker playback averaged 0.278 ms of elapsed time including 0.080 ms from the presentation callback to frame end. Main thread, SDL audio and remaining CPU costs averaged 0.022, 0.007 and 0.001 ms per frame respectively. This measures the current scene coverage in short views. A full mission and visual parity with the original renderer remain unverified.

#### Cost of scene motion

A timing observer alternated velocity off and on within each process. The sequence was off, on, on, off, on, off, off, on. Each three-second window followed one second of settling. The observer verified the active raster, motion binding and publication with depth before the foreground. No window contained a skipped picture. The test measures production of the motion image alone. An upscaler or other consumer adds its own cost.

| Treneska scene | FPS off | FPS on | Smoothed GPU off | Smoothed GPU on | GPU difference |
| --- | ---: | ---: | ---: | ---: | ---: |
| 384 × 216 | 2,531 | 2,478 | 0.341 ms | 0.360 ms | +0.019 ms |
| 1920 × 1080 | 1,123 | 1,094 | 0.825 ms | 0.856 ms | +0.031 ms |

Both runs used the same 1080p output and the hardware above. An earlier pair before skipping unchanged pose uploads measured +0.023 ms and +0.036 ms respectively. The corresponding Veblensk samples measured +0.017 ms and +0.030 ms. Combat varied between windows there, so FPS alone could not isolate the GPU cost.

#### Mesh batching and compiled filters

The first opaque list in Treneska contained 283 strips in 243 mesh submissions. Dockyard had 394 in 372 and Veblensk had 461 in 460. These are CPU submissions. Independent strips still have distinct index ranges and the backend can split a batch to meet device limits.

The same Treneska 384 × 216 test above was repeated after batching, splitting the producers and moving the colour filters onto the graph. Each row combines four three-second windows. No sampled window skipped a picture.

| Version | Motion | FPS | 1% low | Submission | Playback | GPU |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Before | Off | 2,531 | 1,037 | 0.168 ms | 0.325 ms | 0.341 ms |
| Before | On | 2,478 | 944 | 0.174 ms | 0.328 ms | 0.360 ms |
| Compiled filters and mesh batches | Off | 2,621 | 1,058 | 0.160 ms | 0.297 ms | 0.322 ms |
| Compiled filters and mesh batches | On | 2,591 | 1,064 | 0.162 ms | 0.300 ms | 0.341 ms |
| Scene schedule | Off | 2,592 | 1,040 | 0.162 ms | 0.305 ms | 0.323 ms |
| Scene schedule | On | 2,540 | 946 | 0.167 ms | 0.310 ms | 0.341 ms |
| Scene schedule repeat | Off | 2,597 | 1,042 | 0.161 ms | 0.308 ms | 0.323 ms |
| Scene schedule repeat | On | 2,540 | 1,036 | 0.165 ms | 0.313 ms | 0.341 ms |
| ABI 90, c73e64b2 | Off | 2,771 | 1,482 | 0.144 ms | 0.288 ms | 0.321 ms |
| ABI 90, c73e64b2 | On | 2,735 | 1,470 | 0.146 ms | 0.290 ms | 0.338 ms |

Both scene schedule runs averaged roughly 1% fewer frames with motion off and 2% fewer with it on than the compiled filter run. The submission timer now includes the resolve to the full-size interface target before 0x1EEB49. GPU time was within 0.001 ms of the compiled filter run. Playback took about 0.01 ms longer. A separate Veblensk run moved from 1,666 to 1,633 FPS with motion off and from 1,645 to 1,726 with it on. Combat varies between runs.

The CPU and GPU intervals overlap. The 1% low with motion off varied from 925 to 1,063 FPS during the intermediate runs. These short samples characterize this camera and cannot isolate the contribution of each change.

#### ABI 90 thread costs

At `c73e64b2` the same observer sampled 108,871 published pictures across Treneska and Veblensk. No picture was skipped. Both runs used a 384 × 216 scene, 1920 × 1080 interface, threaded playback and no frame cap. The observer requested motion during the on windows. No dynamic filter was installed during timing. The external filter test above checks recording separately.

| Scene | Motion | FPS | 1% low | Title CPU | Render CPU | Main CPU | Audio CPU | All CPU | Smoothed GPU |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Treneska | Off | 2,771 | 1,482 | 0.358 | 0.269 | 0.016 | 0.002 | 0.645 | 0.321 |
| Treneska | On | 2,735 | 1,470 | 0.359 | 0.272 | 0.015 | 0.002 | 0.648 | 0.338 |
| Veblensk | Off | 1,739 | 1,012 | 0.572 | 0.219 | 0.015 | 0.006 | 0.812 | 0.312 |
| Veblensk | On | 1,816 | 1,135 | 0.548 | 0.216 | 0.015 | 0.004 | 0.784 | 0.323 |

Times are milliseconds per picture. CPU time sums scheduler runtime over the sampled intervals, divided by published pictures. All CPU includes all 23 process threads. The other 19 threads together used under 0.001 ms per picture in each case. CPU threads and GPU work overlap. Title CPU includes game logic. The title occupied about 99% of one core in Treneska. Veblensk combat varies enough to mask the cost of motion in FPS even though the GPU interval increased by 0.011 ms.

#### Playback-side instance packing

The same 384 × 216 observer compared the combined schedules at `c963e469` with packing moved to playback. All 109,022 pictures in the second sample were published. The figures below are milliseconds per published picture except FPS. Title submission and playback are overlapping intervals. Worker CPU measures scheduled CPU time, excluding waits.

| Scene | Motion | FPS before → after | Submission before → after | Playback before → after | Worker CPU before → after |
| --- | --- | ---: | ---: | ---: | ---: |
| Treneska | Off | 2,768 → 2,819 | 0.145 → 0.139 | 0.291 → 0.293 | 0.272 → 0.274 |
| Treneska | On | 2,679 → 2,718 | 0.150 → 0.146 | 0.301 → 0.301 | 0.280 → 0.281 |
| Veblensk | Off | 1,671 → 1,731 | 0.092 → 0.090 | 0.246 → 0.243 | 0.226 → 0.222 |
| Veblensk | On | 1,781 → 1,806 | 0.091 → 0.090 | 0.249 → 0.245 | 0.229 → 0.224 |

Submission fell in all four comparisons. Treneska playback CPU rose slightly and the title still occupied approximately one core. At this camera the motion-off 1% low fell from 1,536 to 1,517 FPS. The runs were sequential and Veblensk combat was variable. Differences this small need repeated measurements before attributing them to one change.

### Acceptance criteria

Linux x86-64, GCC, branch base `af7a040`. At that revision [DrawCall](../include/foundry/host/render/DrawTypes.hpp) measures 1,256 bytes before payloads. The [threaded recorder](../src/host/render/Renderer.cpp) copies this record and the indices. [Vulkan playback](../src/host/render/vulkan/VulkanDraw.cpp) streams those indices again. Adding a scene API above that same per-draw path would leave the main copying costs intact.

The proposed bulk command stores a range into prepared scene data. The common visible reference needs just two 32-bit indices, one instance and one section binding. Resolve generation checks before packing. The binding addresses a prepared mesh section and material including any overrides. Keep order in the array itself. Large tables can split into pages. Resolve one pipeline per compatible run. The recorder carries persistent index ranges through playback as a single batch. The indexed visibility section describes how the backend selects direct, indirect or compute-culled indirect commands without expanding each item to a queued `DrawCall`.

Historical Linux USA captures from `737e267` give sizing inputs. Counting nonzero title source modes between completed frame markers yields 2,935,766 title draws in 11,949 frames. Of 11,184 frames with title draws, the median was 311, p95 was 607 and the largest was 661. The largest single recorder pass had 526 title draws. For 607 entries, an eight-byte visible list occupies 4,856 bytes. This excludes tables, indirect commands, transforms and payloads, so comparing that number to full draw records would overstate the saving. Use these counts to size initial arenas and exercise overflow above them. They are neither hard limits nor measurements of the new renderer.

| Test | Evidence required |
|---|---|
| Parity | Replay equivalent BLACK and mod instances with the same data. Compare colour, depth, ordering, motion and invalidation through cuts, attachment changes, a second camera and both weapon orders. |
| Steady state | No per-item allocations, name lookups, callbacks or shader compilation. No repeat uploads for unchanged static meshes, indices or textures. No readback to learn draw counts. |
| Latency | Compare against uninstrumented `af7a040` on identical hardware, build flags, resolution, settings and scene. Alternate repeated runs. Record median, p95 and p99 title submission, playback, GPU and total frame times, stalls and queue depth. Separate cold loading and warm play. |
| Path selection | Compare direct, instanced and indirect runs with identical inputs. Measure active and idle mods, motion off/on, low and high draw counts, Veblensk, Bridge, Treneska unit 3, menus, films and HUD. Record bytes copied, bytes uploaded and peak memory. |
| Lifetime | Stream, reset, resize and unload a mod with frames in flight. Force stale handles, unsupported features, capacity exhaustion, failed startup and failed reload. Check bounded memory, working debug controls and null/offscreen operation. |

The target is equal or better frame time and latency. Treat a repeatable regression beyond baseline run-to-run variance as a blocker. Measure GPU work separately from CPU time. The proposed data layout alone establishes no speedup.

## First implementation

Build one offline replay with a static mesh, a skinned viewmodel, an independent attachment, an ordered translucent effect and two views. Run it through the same public providers as the game and mods. Start with persistent vertex/index ranges and a direct batched path. Add the indexed descriptor and indirect variants to the same backend abstraction and compare them on the same replay. Toggle a velocity consumer and unload its owner mid-run. Only then settle the SDK ABI. Use a separate reference executable for comparisons. The candidate owns every draw in its frame.

## C++23 sketch for the examples

These declarations illustrate client types and error handling. The sketch omits storage and shows only flat model parts. An exported SDK will need opaque storage, documented ownership and ABI review. Combine this block with the four usage examples above, declarations first, for a syntax check.

```cpp
#include <foundry/ModIdentity.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string_view>

namespace foundry
{
    enum class Error { Missing, TypeMismatch, InvalidData, Capacity, Stale, Unsupported, Conflict };
}

namespace foundry::assets
{
    template<class T>
    struct Asset
    {
        std::uint32_t Slot;
        std::uint32_t Generation;
    };

    template<class T>
    class Lease
    {
    public:
        Lease(Lease&&) noexcept;
        Lease& operator=(Lease&&) noexcept;
        ~Lease();
        Asset<T> Get() const noexcept;
    };

    enum class State { Pending, Uploading, Ready, Failed, Cancelled };

    class AssetLibrary
    {
    public:
        template<class T>
        std::expected<Lease<T>, Error> Request(Identifier name);
        template<class T>
        std::expected<Lease<T>, Error> Publish(Identifier name, const typename T::Description& data);
        template<class T>
        std::expected<State, Error> GetState(Asset<T> asset) const;
    };
}

namespace foundry::graphics
{
    using foundry::Error;
    using foundry::Identifier;
    template<class T> using Result = std::expected<T, Error>;

    struct Mesh;
    struct Material;

    struct ModelPart
    {
        assets::Asset<Mesh> Geometry;
        std::uint32_t Section;
        assets::Asset<Material> Surface;
    };

    struct Model
    {
        struct Description
        {
            std::span<const ModelPart> Parts;
        };
    };

    struct ComputeShader;
    struct Instance { std::uint32_t Slot, Generation; };
    struct Affine { float Rows[3][4]; };
    enum class ObjectSpace { World, Viewmodel, Overlay };

    struct ModelInstance
    {
        assets::Asset<Model> Source;
        Affine World;
        ObjectSpace Space = ObjectSpace::World;
    };

    struct Pose
    {
        Affine World;
        std::span<const Affine> Skin = {};
    };

    class PoseWriter
    {
    public:
        PoseWriter(PoseWriter&&) noexcept;
        PoseWriter& operator=(PoseWriter&&) noexcept;
        ~PoseWriter();
        std::span<Affine> GetWorlds() noexcept;
        std::span<Affine> GetSkin() noexcept;
        std::span<const std::uint32_t> GetJointOffsets() const noexcept;
        Result<void> Commit();
    };

    class SceneWriter
    {
    public:
        Result<Instance> Spawn(const ModelInstance& description);
        Result<void> Update(Instance part, const Pose& pose);
        Result<PoseWriter> ReservePoses(std::span<const Instance> parts);
        Result<void> Update(std::span<const Instance> parts, std::span<const Affine> worlds,
                            std::span<const Affine> palettes);
        Result<void> Destroy(Instance part);
    };

    class Registration
    {
    public:
        Registration(Registration&&) noexcept;
        Registration& operator=(Registration&&) noexcept;
        ~Registration();
    };

    enum class ViewRole { Main, Viewmodel, Auxiliary, Shadow, Overlay };
    enum class Anchor { AfterOpaque, BeforeOverlay, BeforePresent };
    enum class Image { SceneColour, Depth, Velocity, HistoryValidity };
    enum class HistoryMode { None, PreviousOutput };

    struct Filter
    {
        Identifier Name;
        ViewRole View;
        Anchor At;
        Image Target;
        std::span<const Image> Reads;
        assets::Asset<ComputeShader> Kernel;
        HistoryMode History = HistoryMode::None;
    };

    class GraphBuilder
    {
    public:
        Result<Registration> Transform(const Filter& description);
    };

    struct Provider
    {
        assets::AssetLibrary& Assets;
        SceneWriter& Scene;
        GraphBuilder& Graph;
        Identifier Identify(std::string_view localName) const noexcept;
    };
}
```
