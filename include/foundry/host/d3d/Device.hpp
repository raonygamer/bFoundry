#pragma once

#include <foundry/Export.hpp>

#include <foundry/host/d3d/D3DLayout.hpp>
#include <foundry/host/d3d/Format.hpp>
#include <foundry/host/d3d/VerticalBlank.hpp>
#include <foundry/host/render/FrameSurface.hpp>

#include <bjit/guest/HostCall.hpp>
#include <bjit/guest/Memory.hpp>
#include <bkrnl/Kernel.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <span>
#include <vector>

namespace foundry::host::d3d
{
    /// Maintains the XDK surface references, presentation interval and guest resource lifetimes.
    /// Native producers snapshot guest inputs before returning to the title.
    class FOUNDRY_API Device
    {
    public:
        /// Attaches the device to the guest kernel and selected output without allocating title memory.
        ///
        /// @param guestKernel Kernel providing storage and events for the lifetime of the device.
        /// @param output Graphics destination, borrowed for the device's lifetime.
        /// @param pacing Whether swaps wait for the presentation interval.
        Device(bkrnl::Kernel& guestKernel, render::FrameSurface& output, bool pacing);

        /// @return Frame surface borrowed for the lifetime of this device.
        render::FrameSurface& GetFrameSurface() const noexcept
        {
            return native;
        }

        /// Releases frame surfaces and GPU time storage once the title has stopped using them.
        ~Device();
        /// Prevents sharing ownership of the frame buffers and clock.
        Device(const Device&) = delete;
        /// Keeps the device tied to its original kernel and frame surface.
        Device& operator=(const Device&) = delete;

        /// Configures presentation pacing before the title runs.
        ///
        /// @param enabled True to wait for the requested number of display intervals.
        void SetPaced(bool enabled) noexcept
        {
            paced = enabled;
        }

        /// Sets the maximum swap rate from any thread.
        ///
        /// @param framesPerSecond Maximum frames per second, zero to disable the limit.
        void SetFrameLimit(std::uint32_t framesPerSecond) noexcept
        {
            frameLimit.store(framesPerSecond, std::memory_order_relaxed);
        }

        /// Sets, from any thread, the most of its time the GPU spends on the title's frames: swaps wait so that
        /// each frame takes at least its GPU time divided by this share, as the renderer last measured it. Both
        /// this and SetFrameLimit apply.
        ///
        /// @param percent Share of the GPU's time, 1 to 100, or zero for no budget.
        void SetFrameBudget(std::uint32_t percent) noexcept
        {
            frameBudget.store(std::min(percent, 100u), std::memory_order_relaxed);
        }

        /// Initializes the XDK's static CDevice, allocates its surfaces and starts the display clock.
        ///
        /// @param presentParameters Address of the title's D3DPRESENT_PARAMETERS.
        /// @param behaviorFlags Creation flags, of which the device retains D3DCREATE_PUREDEVICE.
        /// @param returnedDevice Optional address receiving the static device pointer on success and zero on
        ///        failure.
        /// @return Success, InvalidCall for a second creation, missing parameters or unsupported buffer format,
        ///         or OutOfMemory on allocation failure.
        std::uint32_t Create(bjit::guest::Address presentParameters, std::uint32_t behaviorFlags, bjit::guest::Address returnedDevice);

        /// Publish the latest resource time after all preceding guest reads.
        void CompleteWork();
        /// Closes the active render pass and delivers a marker to a registered observer on playback.
        ///
        /// @param observer Recipient registered through the renderer until all submitted work has drained.
        /// @param data Opaque value bytes copied before returning. No marker is sent outside a pass.
        void MarkPass(render::PassObserver& observer, std::span<const std::byte> data);
        /// Keeps the previous frame on display instead of showing the one being drawn.
        ///
        /// @note Call on the drawing thread.
        void RepeatFrame();
        /// Reserves an image for native drawing on the drawing thread.
        ///
        /// @param size Image dimensions in pixels.
        /// @return A new nonzero image number, or zero before device creation or for an empty extent.
        std::uint32_t CreateNativeImage(render::Extent size);
        /// Replaces all texels of a native image on the drawing thread.
        ///
        /// @param image Live image number returned by CreateNativeImage.
        /// @param texels BGRA8 rows, copied before the call returns.
        /// @param rowPitch Bytes between the starts of successive rows.
        void UpdateNativeImage(std::uint32_t image, std::span<const std::byte> texels, std::uint32_t rowPitch);
        /// Retires a native image on the drawing thread after its last use.
        ///
        /// @param image Image number that subsequent draws must no longer use.
        void DestroyNativeImage(std::uint32_t image);
        /// Blends textured triangles over the current target.
        ///
        /// @note Call on the drawing thread in order with title draws.
        /// @param image Live image number to sample.
        /// @param vertices Three vertices per triangle, copied before return.
        /// @param clip Clipping rectangle in target pixels.
        /// @param depthMode Depth policy for this batch.
        void DrawNative(std::uint32_t image, std::span<const render::NativeVertex> vertices, render::NativeClip clip, render::NativeDepth depthMode = render::NativeDepth::Overlay);

        /// Update the title's surface references and dimensions for its next camera.
        ///
        /// @note D3DDevice_SetRenderTarget acquires the new color reference first at 0x26A443 to 0x26A4EB,
        ///       preserving a target bound again.
        /// @param frame Active call frame used to run the title's bookkeeping routines.
        /// @param target New color surface address, zero to keep the current one.
        /// @param depth New depth and stencil surface address, zero to detach.
        void SetRenderTarget(bjit::guest::CallFrame& frame, bjit::guest::Address target, bjit::guest::Address depth);

        /// Waits for a hold to be released, the frame limit and any remaining display intervals.
        ///
        /// @note Called by the thread that swaps, outside the replacement's lock, before Swap.
        void WaitToSwap();
        /// Submits the pending work and presents the back buffer when the swap finishes.
        ///
        /// @param flags D3DSWAP flags, with zero selecting a copy and finish.
        /// @return Title's count of completed swaps.
        std::uint32_t Swap(std::uint32_t flags);

        /// Pauses or releases the swapping thread at its next wait.
        ///
        /// @note May be called from any thread. Release the hold before stopping the title.
        /// @param holding True to hold swaps, false to wake the swapping thread.
        void Hold(bool holding) noexcept
        {
            held.store(holding);
            held.notify_all();
        }

        /// Reads the host swap count from any thread.
        ///
        /// @return Number of swap calls so far, including calls that did not finish a frame.
        std::uint64_t GetSwaps() const noexcept
        {
            return swaps.load(std::memory_order_relaxed);
        }

    private:
        /// Sleeps until the next scheduled swap, restarting the schedule after long stalls as Blackout Legacy
        /// paced presents.
        void LimitFrames();

        /// Accesses CDevice in the loaded title's memory.
        ///
        /// @return A mutable view valid while the title remains mapped.
        layout::Device& GetState() const noexcept
        {
            return *bjit::guest::ToPointer<layout::Device>(layout::Device::Instance);
        }

        /// Takes a device reference, retaining the parent texture on the first reference to a surface.
        ///
        /// @param resource Nonzero title address of the surface header.
        void AddInternalReference(bjit::guest::Address resource);
        /// Marks the owning resource with the device time and returns a reference to the library.
        ///
        /// @note Texture levels mark their parent at 0x26A477 to 0x26A483.
        /// @param frame Active frame for calling D3D_InternalRelease.
        /// @param resource Address of the outgoing surface, zero for none.
        void ReleaseInternalReference(bjit::guest::CallFrame& frame, bjit::guest::Address resource);
        /// Allocates a frame buffer with aligned rows and a library reference held for the device's lifetime.
        ///
        /// @param width Width in pixels.
        /// @param height Height in pixels.
        /// @param format Supported color or depth format to allocate in linear layout.
        /// @return Title address of the new header, zero if either allocation failed.
        bjit::guest::Address CreateSurface(std::uint32_t width, std::uint32_t height, Format format);
        /// Frees both the contiguous pixels and the header of a device-owned surface.
        ///
        /// @param surface Title address returned by CreateSurface.
        void DestroySurface(bjit::guest::Address surface);
        /// Initializes both miniport events as signalled notification events with empty wait lists.
        ///
        /// @note The library creates these events at 0x272F73 to 0x272F95.
        void InitializeEvents();

        bkrnl::Kernel& kernel;                      ///< Allocates the device's frame buffers and fence storage.
        render::FrameSurface& native;               ///< Native target for application draws and swap.
        bjit::guest::Address gpuTime = 0;           ///< Published guest resource time.
        std::vector<bjit::guest::Address> surfaces; ///< Device-owned frame buffer headers to free at shutdown.
        bool created = false;                       ///< Whether the title has successfully created its single device.
        bool paced;                                 ///< Whether the swapping thread honors the display interval.
        /// The vertical blank the last frame was shown after.
        std::uint64_t shownAt = 0;
        std::atomic<bool> held = { false };            ///< Pause request observed by the swapping thread.
        std::atomic<std::uint32_t> frameLimit = { 0 }; ///< Maximum swaps per second, zero for no rate cap.
        /// Most of the GPU's time, in percent, the title's frames take, zero for no budget.
        std::atomic<std::uint32_t> frameBudget = { 0 };
        /// When the next swap may go, under the frame limit. On the title's swapping thread.
        std::chrono::steady_clock::time_point nextSwap = {};
        std::atomic<std::uint64_t> swaps = { 0 }; ///< Host count of swap calls, readable across threads.
        /// Counts display intervals. Declared last so the clock stops before the other members are destroyed.
        VerticalBlank verticalBlank;
    };
}
