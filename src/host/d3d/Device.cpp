#include <foundry/host/d3d/Device.hpp>

#include <foundry/host/d3d/SurfaceShape.hpp>
#include <foundry/host/d3d/Symbols.hpp>
#include <runner/Log.hpp>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>
#include <thread>
#include <utility>

namespace foundry::host::d3d
{
    /// XDK device constants, surface decoding and register-preserving calls into the library.
    namespace
    {
        /// HRESULT indicating successful device creation.
        constexpr std::uint32_t OK = 0;
        /// HRESULT for invalid parameters or an already created device.
        constexpr std::uint32_t InvalidCall = 0x8876086C;
        /// HRESULT when the kernel cannot allocate device storage.
        constexpr std::uint32_t OutOfMemory = 0x8007000E;

        /// Contiguous memory is mapped at 0x80000000 plus its physical address.
        constexpr bjit::guest::Address PhysicalWindow = 0x80000000;
        /// Rows of render targets start at multiples of 64 bytes.
        constexpr auto PitchAlignment = SurfaceShape::PitchAlignment;
        /// Linear 2D surface with one level in DMA context A. The format occupies bits 8 to 15.
        constexpr std::uint32_t SurfaceFormatBits = 0x00010021;
        /// Bytes reserved for the GPU time and adjacent library data.
        constexpr std::uint32_t GPUTimeBlock = 0x60;
        /// D3DCREATE_PUREDEVICE bit retained in the device flags.
        ///
        /// @note Direct3D_CreateDevice masks BehaviorFlags at 0x26C656 to 0x26C672.
        constexpr std::uint32_t PureDevice = 0x10;

        /// Converts the presentation interval into a display wait.
        ///
        /// D3DPRESENT_INTERVAL_ONE, TWO, THREE and FOUR are the bits 1, 2, 4 and 8. D3DPRESENT_INTERVAL_IMMEDIATE
        /// (0x80000000) may join them so a frame already past its blank can go straight to the display.
        ///
        /// @param interval D3DRS_PRESENTATIONINTERVAL read at swap time.
        /// @return Blanks per frame, zero for immediate alone and one for the default or unrecognized
        ///         combinations.
        std::uint32_t VerticalBlanksOf(std::uint32_t interval)
        {
            constexpr std::uint32_t Immediate = 0x80000000;
            switch (interval & ~Immediate)
            {
            case 0:
                return interval & Immediate ? 0 : 1;
            case 2:
                return 2;
            case 4:
                return 3;
            case 8:
                return 4;
            default:
                return 1;
            }
        }

        /// Flags used when the caller passes zero to Swap.
        ///
        /// @note D3DSWAP_DEFAULT combines D3DSWAP_COPY and D3DSWAP_FINISH at 0x2773CA.
        constexpr std::uint32_t SwapDefault = 0x5;
        /// Flag that closes the frame and shows the back buffer.
        ///
        /// @note D3DDevice_Swap handles D3DSWAP_FINISH at 0x277415 to 0x27744B.
        constexpr std::uint32_t SwapFinish = 0x4;

        /// Decodes a linear surface's packed size or a swizzled surface's power-of-two dimensions.
        ///
        /// @param surface Title's surface header.
        /// @return Pixel extent and pitch, using tightly packed rows for a swizzled level.
        SurfaceShape ShapeOf(const layout::Surface& surface)
        {
            if (surface.Size == 0)
            {
                // A swizzled surface, such as a level of a swizzled texture: rows are as
                // wide as the surface.
                const std::uint32_t width = 1u << (surface.Format >> 20 & 0xF);
                const std::uint32_t height = 1u << (surface.Format >> 24 & 0xF);
                return { width, height, width * BytesPerPixel(static_cast<Format>(surface.Format >> 8 & 0xFF)) };
            }
            return SurfaceShape::Linear(surface.Size);
        }
    }

    Device::Device(bkrnl::Kernel& guestKernel, render::FrameSurface& output, bool pacing) :
        kernel(guestKernel),
        native(output),
        paced(pacing),
        verticalBlank(guestKernel)
    {
    }

    Device::~Device()
    {
        for (const bjit::guest::Address surface : surfaces)
        {
            DestroySurface(surface);
        }
        if (gpuTime)
        {
            kernel.FreePool(gpuTime);
        }
    }

    std::uint32_t Device::Create(bjit::guest::Address presentParameters, std::uint32_t behaviorFlags, bjit::guest::Address returnedDevice)
    {
        if (returnedDevice)
        {
            bjit::guest::Store<std::uint32_t>(returnedDevice, 0);
        }
        if (created || !presentParameters)
        {
            return InvalidCall;
        }
        const auto parameters = bjit::guest::Load<layout::PresentParameters>(presentParameters);
        const auto backFormat = static_cast<Format>(parameters.BackBufferFormat);
        const auto depthFormat = static_cast<Format>(parameters.AutoDepthStencilFormat);
        const std::uint32_t width = parameters.BackBufferWidth ? parameters.BackBufferWidth : 640;
        const std::uint32_t height = parameters.BackBufferHeight ? parameters.BackBufferHeight : 480;
        runner::LogLine("d3d: device {}x{}, format {:#x}, {} back buffers, multisample {:#x}, depth {:#x}, flags {:#x}, interval {:#x}", width, height, parameters.BackBufferFormat, parameters.BackBufferCount, parameters.MultiSampleType, parameters.EnableAutoDepthStencil ? parameters.AutoDepthStencilFormat : 0, parameters.Flags, parameters.FullScreenPresentationInterval);
        if (!IsColorFormat(backFormat) || (parameters.EnableAutoDepthStencil && !IsDepthFormat(depthFormat)))
        {
            return InvalidCall;
        }

        std::memset(&GetState(), 0, sizeof(layout::Device));
        layout::Device& device = GetState();
        bjit::guest::Store<bjit::guest::Address>(layout::Device::InstancePointer, layout::Device::Instance);
        device.Flags = behaviorFlags & PureDevice;
        device.VertexShader = layout::Device::FVFShader;

        gpuTime = kernel.AllocatePool(GPUTimeBlock);
        if (!gpuTime)
        {
            return OutOfMemory;
        }
        std::memset(bjit::guest::ToPointer<void>(gpuTime), 0, GPUTimeBlock);
        bjit::guest::WriteMarks::Note(gpuTime, GPUTimeBlock);
        device.GPUTime = gpuTime;

        // A front buffer and the back buffers; the first back buffer is drawn into first.
        const bjit::guest::Address front = CreateSurface(width, height, backFormat);
        const bjit::guest::Address back = CreateSurface(width, height, backFormat);
        const bjit::guest::Address depth = parameters.EnableAutoDepthStencil ? CreateSurface(width, height, depthFormat) : 0;
        if (!front || !back || (parameters.EnableAutoDepthStencil && !depth))
        {
            return OutOfMemory;
        }
        device.FrontBuffer = front;
        device.BackBuffer = back;
        device.RenderTarget = back;
        device.AutoDepth = depth;
        device.DepthStencil = depth;
        // Title coordinates remain independent of the picture's raster scale.
        device.TargetWidth = width;
        device.TargetHeight = height;
        device.SampleScaleX = 1.0f;
        device.SampleScaleY = 1.0f;
        device.BackBufferScaleX = 1.0f;
        device.BackBufferScaleY = 1.0f;
        if (depth)
        {
            device.DepthScale = BytesPerPixel(depthFormat) == 2 ? 65535.0f : 16777215.0f;
            device.DepthPitch = ShapeOf(bjit::guest::Load<layout::Surface>(depth)).Pitch;
        }
        // The render target and the depth buffer each hold a device reference, which
        // D3DDevice_SetRenderTarget gives back when it sets others (0x26A4B6).
        for (const bjit::guest::Address bound : { back, depth })
        {
            if (bound)
            {
                bjit::guest::Store(bound, bjit::guest::Load<std::uint32_t>(bound) + layout::Surface::DeviceReference);
            }
        }

        InitializeEvents();
        // D3DPRESENT_INTERVAL_DEFAULT is one vertical blank.
        // The swaps read it from the render state, which the title may change.
        bjit::guest::Store(layout::RenderState::PresentationInterval, parameters.FullScreenPresentationInterval);
        created = true;
        verticalBlank.StartClock(VerticalBlank::ConsolePeriod);
        if (returnedDevice)
        {
            bjit::guest::Store<bjit::guest::Address>(returnedDevice, layout::Device::Instance);
        }
        return OK;
    }

    void Device::MarkPass(render::PassObserver& observer, std::span<const std::byte> data)
    {
        if (!created)
            return;
        native.GetRenderer().MarkPass(observer, data);
    }

    void Device::RepeatFrame()
    {
        if (!created)
        {
            return;
        }
        native.RepeatFrame();
    }

    std::uint32_t Device::CreateNativeImage(render::Extent size)
    {
        if (!created || size.Width == 0 || size.Height == 0)
        {
            return 0;
        }
        return native.CreateImage(size);
    }

    void Device::UpdateNativeImage(std::uint32_t image, std::span<const std::byte> texels, std::uint32_t rowPitch)
    {
        if (created)
        {
            native.UpdateImage(image, texels, rowPitch);
        }
    }

    void Device::DestroyNativeImage(std::uint32_t image)
    {
        if (created)
        {
            native.DestroyImage(image);
        }
    }

    void Device::DrawNative(std::uint32_t image, std::span<const render::NativeVertex> vertices, render::NativeClip clip, render::NativeDepth depthMode)
    {
        if (!created)
        {
            return;
        }
        native.DrawImage(image, vertices, clip, depthMode);
    }

    void Device::LimitFrames()
    {
        using Clock = std::chrono::steady_clock;
        const std::uint32_t limit = frameLimit.load(std::memory_order_relaxed);
        const std::uint32_t budget = frameBudget.load(std::memory_order_relaxed);
        const Clock::time_point now = Clock::now();
        std::chrono::nanoseconds period(limit ? 1'000'000'000ull / limit : 0);
        // The GPU time of recent frames, stretched so that the GPU idles for the rest; none until measured.
        if (budget)
        {
            period = std::max(period, native.GetRenderer().GetFrameTime() * 100 / budget);
        }
        if (period.count() == 0)
        {
            nextSwap = now;
            return;
        }
        nextSwap += period;
        // After a stall, such as a load, from now rather than catching up.
        if (nextSwap < now - period)
        {
            nextSwap = now;
        }
        // Sleeps to the time. Where a sleep wakes late by about the same each time, as on
        // Linux by its timer slack, the frames keep their spacing, the schedule being
        // absolute; no core is spent waiting.
        std::this_thread::sleep_until(nextSwap);
    }

    void Device::WaitToSwap()
    {
        while (held.load())
        {
            held.wait(true);
        }
        LimitFrames();
        const std::uint32_t blanks = created && paced ? VerticalBlanksOf(bjit::guest::Load<std::uint32_t>(layout::RenderState::PresentationInterval)) : 0;
        if (blanks)
        {
            verticalBlank.WaitPast(shownAt + blanks - 1);
        }
    }

    std::uint32_t Device::Swap(std::uint32_t flags)
    {
        if (!flags)
            flags = SwapDefault;
        if (flags & SwapFinish)
        {
            native.Present();
            shownAt = verticalBlank.GetCount();
        }
        swaps.fetch_add(1, std::memory_order_relaxed);
        return native.GetSubmittedFrames();
    }

    void Device::CompleteWork()
    {
        if (gpuTime)
        {
            // Native draws own their snapshots by the time the guest regains control.
            std::atomic_ref(*bjit::guest::ToPointer<std::uint32_t>(gpuTime)).store(GetState().Time, std::memory_order_release);
            bjit::guest::WriteMarks::Note(gpuTime, sizeof(std::uint32_t));
        }
    }

    bjit::guest::Address Device::CreateSurface(std::uint32_t width, std::uint32_t height, Format format)
    {
        const std::uint32_t pitch = (width * BytesPerPixel(format) + PitchAlignment - 1) / PitchAlignment * PitchAlignment;
        const bjit::guest::Address data = kernel.AllocateContiguous(pitch * height);
        const bjit::guest::Address header = kernel.AllocatePool(sizeof(layout::Surface));
        if (!data || !header)
        {
            if (data)
            {
                kernel.FreeContiguous(data);
            }
            if (header)
            {
                kernel.FreePool(header);
            }
            return 0;
        }
        const layout::Surface surface{
            .Common = layout::Surface::CreatedByLibrary | layout::Surface::TypeSurface | 1,
            .Data = data - PhysicalWindow,
            .Lock = 0,
            .Format = SurfaceFormatBits | static_cast<std::uint32_t>(LinearFormat(format)) << 8,
            .Size = SurfaceShape{ width, height, pitch }.Pack(),
            .Parent = 0,
        };
        bjit::guest::Store(header, surface);
        surfaces.push_back(header);
        return header;
    }

    void Device::DestroySurface(bjit::guest::Address header)
    {
        const auto surface = bjit::guest::Load<layout::Surface>(header);
        kernel.FreeContiguous(surface.Data + PhysicalWindow);
        kernel.FreePool(header);
    }

    void Device::InitializeEvents()
    {
        for (const std::size_t offset : { offsetof(layout::Device, VerticalBlankEvent), offsetof(layout::Device, MiniportEvent) })
        {
            const bjit::guest::Address event = layout::Device::Instance + static_cast<bjit::guest::Address>(offset);
            // An empty wait list points at itself.
            const bjit::guest::Address list = event + offsetof(layout::KernelEvent, WaitListFlink);
            bjit::guest::Store(event, layout::KernelEvent{
                                          .Type = layout::KernelEvent::NotificationEvent,
                                          .Absolute = 0,
                                          .Size = sizeof(layout::KernelEvent) / 4,
                                          .Inserted = 0,
                                          .SignalState = 1,
                                          .WaitListFlink = list,
                                          .WaitListBlink = list,
                                      });
        }
    }

    void Device::SetRenderTarget(bjit::guest::CallFrame& frame, bjit::guest::Address target, bjit::guest::Address depth)
    {
        layout::Device& device = GetState();
        if (!target)
        {
            target = device.RenderTarget;
        }
        CompleteWork();

        // In the library's order (0x26A443 to 0x26A4EB): the new target's reference first, so
        // that setting the same target again does not destroy it.
        AddInternalReference(target);
        ReleaseInternalReference(frame, device.RenderTarget);
        device.RenderTarget = target;
        ReleaseInternalReference(frame, device.DepthStencil);
        device.DepthStencil = depth;
        if (depth)
            AddInternalReference(depth);
        // The title owns the surface references and can query their size. The native scene
        // selects its own attachments and viewport when it begins a pass.
        const auto shape = ShapeOf(bjit::guest::Load<layout::Surface>(target));
        device.TargetWidth = shape.Width;
        device.TargetHeight = shape.Height;
    }

    void Device::AddInternalReference(bjit::guest::Address resource)
    {
        const std::uint32_t common = bjit::guest::Load<std::uint32_t>(resource);
        const auto parent = bjit::guest::Load<bjit::guest::Address>(resource + offsetof(layout::Surface, Parent));
        if ((common & layout::Surface::DeviceReferenceMask) == 0 && (common & layout::Surface::TypeMask) == layout::Surface::TypeSurface && parent)
        {
            bjit::guest::Store(parent, bjit::guest::Load<std::uint32_t>(parent) + layout::Surface::DeviceReference);
        }
        bjit::guest::Store(resource, common + layout::Surface::DeviceReference);
    }

    void Device::ReleaseInternalReference(bjit::guest::CallFrame& frame, bjit::guest::Address resource)
    {
        if (!resource)
        {
            return;
        }
        // A surface of a texture marks the texture (0x26A477 to 0x26A483).
        const auto parent = bjit::guest::Load<bjit::guest::Address>(resource + offsetof(layout::Surface, Parent));
        const bjit::guest::Address owner = parent ? parent : resource;
        bjit::guest::Store(owner + offsetof(layout::Surface, Lock), GetState().Time);
        // D3D_InternalRelease takes the resource in ESI. The call restores all other
        // general registers except its two result registers.
        using bjit::guest::Register;
        const auto eax = frame.GetRegister(Register::EAX);
        const auto edx = frame.GetRegister(Register::EDX);
        const auto esi = std::exchange(frame.GetRegister(Register::ESI), resource);
        if (frame.Call(symbols::D3DInternalRelease, {}).Status == bjit::guest::CallStatus::Returned)
        {
            frame.GetRegister(Register::ESI) = esi;
            frame.GetRegister(Register::EAX) = eax;
            frame.GetRegister(Register::EDX) = edx;
        }
    }
}
