# BLACK host services

Use `ModContext::Host` or `foundry::GetHost()` for the [host context](../include/foundry/host/Context.hpp). Its services live through the last mod stop callback.

Link `bFoundry::Engine` and include headers under `foundry/host/`. The target supplies the shared bFoundry library, bRunner SDK, SDL3 and Vulkan headers. The public API includes the [frame recorder](../include/foundry/host/render/Renderer.hpp), [native frame surface](../include/foundry/host/render/FrameSurface.hpp), [null renderer](../include/foundry/host/render/null/NullRenderer.hpp) and [Vulkan backend](../include/foundry/host/render/vulkan/VulkanRenderer.hpp). Include backend headers only when working with that backend. The runtime owns the active session and shuts its services down after mods stop.

- the **window**, which shows the system's dialog for choosing a file, as the MODS page imports packages;
- its **`Presentation`** ([../include/foundry/host/Presentation.hpp](../include/foundry/host/Presentation.hpp)), below;
- its **`Sound`** ([../include/foundry/host/Sound.hpp](../include/foundry/host/Sound.hpp)), which plays the title's 5.1 mix in 5.1, folded to stereo or to mono, or as the device's speakers are. The output's stream changes its channels as it plays.
- `ModContext::Runner.Disc` ([runner::Disc](https://github.com/raonygamer/bRunner/blob/dev/include/runner/Disc.hpp)), which says which files the game's disc has, an image's or an extracted folder's alike, as the runtime asks for the languages the disc carries.

## Observer compute

A Vulkan [pass observer](../include/foundry/host/render/vulkan/Pass.hpp) can call `BeginAsync` to record work whose inputs are ready before this frame's submission. Supply the first drawing stages that consume its results. The renderer joins the queues at those stages and retires both recordings with the frame slot. The first successful call starts a new drawing batch. Continue recording through the updated `Commands` handle. Further requests share the independent recording.

Use `GetQueueFamilies` when allocating buffers shared by the two queues. Different family indices require concurrent sharing or explicit ownership transfers. If no spare compute queue is available after presentation reservations, or recording cannot start, `BeginAsync` returns null. Record that work on `Commands` with its ordinary pipeline barriers. Work that reads this frame's attachments or drawing uploads always belongs on the drawing queue.

## Presenting a second image

A [Vulkan presenter](../include/foundry/host/render/vulkan/Presentation.hpp) can pass a pointer to its own `PresentationSubmission` as the fourth argument to `Presentation::Select`. Keep the storage alive while selected. bFoundry clears it before each `Prepare`.

When an extra swapchain image is available, set `Acquired` to its binary acquisition semaphore and `Rendered` to a separate binary semaphore for presenting that image. Record the transfer on the supplied command buffer. The initial layout transition must include the transfer stage in its source scope to follow the acquisition wait. Recycle the acquire semaphore with the frame slot and the render semaphore with the image. Leave both fields empty when there is no second image.

bFoundry submits both transfers with the final drawing commands. In `Present`, copy `Completion` by value into any worker job. Its `Wait()` observes the exact frame timeline value accepted by the queue, even if the next frame has already started. Each presentation still waits on its own binary semaphore. Finish all worker waits in `Drain` before the renderer retires the swapchain.

## Material target

A mod can give a depth target's passes a second colour attachment with `Renderer::SetMaterialTarget`, for channels the title does not have, such as normals and roughness. The target matches the depth target's size and samples. Passes that begin afterwards with a colour target and that depth target bind it. Draws write it only where their `PipelineDescription::MaterialWriteMask` enables channels, so the title's own programs draw in those passes unchanged. `PassInfo::Material` names it, and a Vulkan pass observer reads it resolved as `Pass::Material`. Clear the association before destroying either target.

## Motion vectors

Register a [scene motion consumer](renderer-api.md#motion-vectors) through the recorder. Velocity has a separate attachment at fragment location two. The material target at location one remains available independently.

## Presentation

**Pausing.** Whether the game pauses while its window is in the background.

**Render resolution.** The requested height is a percentage of the window height. Width follows the fitted picture aspect, so a 1920×1080 picture at 100% renders at 1920×1080. Colour, depth and intermediate targets share the same scale on each axis.

**Colour precision.** The game's colour surfaces render with sixteen bits per channel where the device blends them as it does eight, so that blends and lighting do not round at each pass. They clamp as the console's do, and every eight-bit value is exact in them. The colour filter reduces the frame to eight bits once, with a fine dither, unless HDR10 encodes it.At zero the title keeps its original surface sizes.

**Interface.** The [frame surface](../include/foundry/host/render/FrameSurface.hpp) resolves the scene to the fitted picture on the first foreground draw. A later depth-tested draw can request a depth attachment at that resolution. Use `RepeatFrame()` to keep the last completed picture on screen during a menu transition.

**Canvas materials.** BLACK and overlays can use the same [static fragment programs](renderer-api.md). The recording thread can draw an image through `FrameSurface::DrawMaterial` with a shader and four float parameters. An empty shader selects ordinary linear sampling. Positions and clipping use the logical 640 by 480 canvas.

**Colour matrix.** Each frame is shown through a colour matrix, applied on the renderer's thread as it presents.

**Displays and the window.** The displays and their modes, and the window's placement on one of them: fullscreen at a mode, borderless or windowed, made on the main thread.

**Vertical sync.** Changing it makes the swapchain anew in the other present mode, on the renderer's thread.

**Frame limit.** A limit on the frames the title shows a second, the display's refresh rate among them, which its swaps wait for.

**HDR output.** Where the renderer and the display have it, each frame, once pass observers have seen it, is:

- encoded as HDR10, PQ over BT.2020, at the display's SDR white and peak as SDL reports them;
- with its highlights lifted toward the peak where asked;
- into a swapchain in the HDR10 colour space.

**Frame rate.** The frames shown a second.

**Ending and restarting.** Requests to end the run or to restart it. A restart ends the run as quitting does, then starts bRunner again with the same command line, in the process a launcher such as Steam follows:

- on Linux, by replacing the process's image;
- on Windows, through the first process restarted, which waits for each next run.
