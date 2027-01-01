#include <foundry/host/d3d/PushBuffer.hpp>

#include <runner/Log.hpp>

#include <algorithm>
#include <span>

namespace foundry::host::d3d
{
    PushBuffer::PushBuffer(bkrnl::Kernel& guestKernel, nv2a::GPUThread* gpuThread) :
        kernel(guestKernel),
        gpu(gpuThread)
    {
    }

    PushBuffer::~PushBuffer()
    {
        if (base)
        {
            kernel.FreeContiguous(base);
        }
    }

    bool PushBuffer::Allocate(std::uint32_t requested)
    {
        const std::uint32_t rounded = (std::max(requested, 2 * Slack) + 0xFFF) & ~0xFFFu;
        const bjit::guest::Address allocated = kernel.AllocateContiguous(rounded);
        if (!allocated)
        {
            return false;
        }
        if (base)
        {
            kernel.FreeContiguous(base);
        }
        base = allocated;
        size = rounded;
        read = allocated;
        return true;
    }

    void PushBuffer::Execute(bjit::guest::Address push)
    {
        if (push < read || push > GetLimit())
        {
            runner::LogLine("d3d: push pointer {:#010x} outside push buffer {:#010x}-{:#010x}", push, base, GetLimit());
            read = push;
            return;
        }
        if (gpu)
            gpu->Execute(std::span(bjit::guest::ToPointer<const std::uint32_t>(read), (push - read) / 4));
        read = push;
    }

    bjit::guest::Address PushBuffer::MakeSpace(bjit::guest::Address push, std::uint32_t bytes)
    {
        if (gpu)
        {
            Execute(push);
            gpu->Restart();
        }
        if (bytes > size - Slack && !Allocate(bytes + Slack))
        {
            runner::LogLine("d3d: push buffer allocation failed, {} bytes", bytes + Slack);
        }
        read = base;
        return base;
    }
}
