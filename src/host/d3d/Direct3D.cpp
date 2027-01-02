#include <foundry/host/d3d/Direct3D.hpp>

#include <foundry/host/d3d/DrawFrame.hpp>

#include <foundry/host/d3d/Symbols.hpp>
#include <foundry/host/game/Bindings.hpp>

#include <runner/Log.hpp>

#include <algorithm>

namespace foundry::host::d3d
{
    using bjit::guest::CallFrame;
    using bjit::guest::CallingConvention;
    using bjit::guest::Register;

    /// @copydoc foundry::host::d3d::Direct3D::Bind
    template <typename Function>
    void Direct3D::Bind(bjit::guest::Address address, CallingConvention convention, std::uint32_t argumentCount, Function function)
    {
        machine.BindFunction(address, [this, function = std::move(function)](CallFrame& frame)
        {
            std::scoped_lock lock(mutex);
            function(frame);
        }, convention, argumentCount, game::LibraryTraits);
        bound.push_back(address);
    }

    Direct3D::Direct3D(bjit::guest::Machine& guestMachine, bkrnl::Kernel& kernel, Output output, bool paced) :
        machine(guestMachine),
        device(kernel, output, paced)
    {
        Bind(symbols::Direct3DCreateDevice, CallingConvention::Stdcall, 6, [this](CallFrame& frame)
        {
            frame.SetResult(device.Create(frame.GetArgument(4), frame.GetArgument(3), frame.GetArgument(5)));
        });
        if (device.GetFrameSurface())
        {
            // A missed producer must never return into an inline store through a null write cursor.
            const auto unexpectedWriter = [this](CallFrame& frame)
            {
                runner::LogLine("graphics: unsupported native command writer at {:#010x}", frame.GetReturnAddress());
                machine.RequestStop();
                frame.ExitThread();
            };
            Bind(symbols::D3DDeviceMakeSpace, CallingConvention::Cdecl, 0, unexpectedWriter);
            Bind(symbols::D3DMakeRequestedSpace, CallingConvention::Stdcall, 1, unexpectedWriter);
        }
        else
        {
            Bind(symbols::D3DDeviceMakeSpace, CallingConvention::Cdecl, 0, [this](CallFrame& frame)
            {
                frame.SetResult(device.MakeSpace(0));
            });
            Bind(symbols::D3DMakeRequestedSpace, CallingConvention::Stdcall, 1, [this](CallFrame& frame)
            {
                const std::uint32_t needed = frame.GetRegister(Register::EAX);
                frame.SetResult(device.MakeSpace(std::max(needed, frame.GetArgument(0))));
            });
        }
        Bind(symbols::CDeviceKickOff, CallingConvention::Cdecl, 0, [this](CallFrame&)
        {
            device.KickOff();
        });
        Bind(symbols::D3DBlockOnTime, CallingConvention::Stdcall, 2, [this](CallFrame& frame)
        {
            device.BlockOnTime(frame.GetArgument(0));
        });
        Bind(symbols::D3DDeviceSetRenderTarget, CallingConvention::Stdcall, 2, [this](CallFrame& frame)
        {
            device.SetRenderTarget(frame, frame.GetArgument(0), frame.GetArgument(1));
        });
        Bind(symbols::DrawVerticesSubmit, CallingConvention::Stdcall, 3, [this](CallFrame& frame)
        {
            DrawVerticesFrame::Restore(frame);
            device.DrawVertices(frame.GetArgument(0), frame.GetArgument(1), frame.GetArgument(2));
        });
        Bind(symbols::DrawIndexedVerticesSubmit, CallingConvention::Stdcall, 3, [this](CallFrame& frame)
        {
            DrawIndexedVerticesFrame::Restore(frame);
            device.DrawIndexedVertices(frame, frame.GetArgument(0), frame.GetArgument(1), frame.GetArgument(2));
        });
        Bind(symbols::DrawVerticesUPSubmit, CallingConvention::Stdcall, 4, [this](CallFrame& frame)
        {
            DrawVerticesUPFrame::Restore(frame);
            device.DrawVerticesUP(frame, frame.GetArgument(0), frame.GetArgument(1), frame.GetArgument(2), frame.GetArgument(3));
        });
        // The wait for the display is outside the lock, so that other threads' calls go on.
        machine.BindFunction(symbols::D3DDeviceSwap, [this](CallFrame& frame)
        {
            device.WaitToSwap();
            std::scoped_lock lock(mutex);
            frame.SetResult(device.Swap(frame.GetArgument(0)));
        }, CallingConvention::Stdcall, 1, game::LibraryTraits);
        bound.push_back(symbols::D3DDeviceSwap);
    }

    void Direct3D::MarkPass(render::PassObserver& observer, std::span<const std::byte> data)
    {
        const std::lock_guard lock(mutex);
        device.MarkPass(observer, data);
    }

    void Direct3D::SetInterface(bool drawing)
    {
        const std::lock_guard lock(mutex);
        device.SetInterface(drawing);
    }

    void Direct3D::RepeatFrame()
    {
        const std::lock_guard lock(mutex);
        device.RepeatFrame();
    }

    std::uint32_t Direct3D::CreateNativeImage(render::Extent size, nv2a::NativeEncoding encoding)
    {
        const std::lock_guard lock(mutex);
        return device.CreateNativeImage(size, encoding);
    }

    void Direct3D::UpdateNativeImage(std::uint32_t image, std::span<const std::byte> texels, std::uint32_t rowPitch)
    {
        const std::lock_guard lock(mutex);
        device.UpdateNativeImage(image, texels, rowPitch);
    }

    void Direct3D::DestroyNativeImage(std::uint32_t image)
    {
        const std::lock_guard lock(mutex);
        device.DestroyNativeImage(image);
    }

    void Direct3D::DrawNative(std::uint32_t image, std::span<const nv2a::NativeVertex> vertices, nv2a::NativeClip clip, nv2a::NativeDepth depthMode)
    {
        const std::lock_guard lock(mutex);
        device.DrawNative(image, vertices, clip, depthMode);
    }

    Direct3D::~Direct3D()
    {
        machine.RequestStop();
        static_cast<void>(machine.WaitForStop());
        for (const bjit::guest::Address address : bound)
        {
            static_cast<void>(machine.UnbindFunction(address));
        }
    }
}
