#include "Check.hpp"

#include "platform/Lifecycle.hpp"
#include <foundry/host/d3d/Format.hpp>
#include <foundry/host/render/RendererFactory.hpp>
#include <foundry/host/render/vulkan/FrameSubmission.hpp>
#include <foundry/host/render/vulkan/Presentation.hpp>
#include <foundry/host/render/vulkan/SwapchainSurface.hpp>

#include <foundry/host/platform/Window.hpp>
#include <foundry/host/render/PassObserver.hpp>
#include <foundry/host/render/Picture.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/host/render/vulkan/Pass.hpp>
#include <foundry/host/render/vulkan/Picture.hpp>

#include <array>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <print>
#include <string>
#include <string_view>

namespace foundry::host::tests
{
    namespace
    {
        /// Validate attachment roles before allocating the guest device or any of its resource headers.
        const TestCase SurfaceFormats("XDK colour and depth formats remain disjoint across surface layouts", []
        {
            using d3d::Format;
            for (const auto format : { Format::A1R5G5B5, Format::X1R5G5B5, Format::R5G6B5, Format::A8R8G8B8, Format::X8R8G8B8 })
            {
                for (const auto layout : { format, d3d::LinearFormat(format) })
                    RUNNER_CHECK(d3d::IsColorFormat(layout) && !d3d::IsDepthFormat(layout));
            }
            for (const auto format : { Format::D16, Format::F16, Format::D24S8, Format::F24S8 })
            {
                for (const auto layout : { format, d3d::LinearFormat(format) })
                {
                    RUNNER_CHECK(d3d::IsDepthFormat(layout) && !d3d::IsColorFormat(layout));
                    RUNNER_CHECK(d3d::BytesPerPixel(layout) == (format == Format::D16 || format == Format::F16 ? 2u : 4u));
                }
            }
            const auto unknown = static_cast<Format>(0xff);
            RUNNER_CHECK(!d3d::IsColorFormat(unknown) && !d3d::IsDepthFormat(unknown));
        });

        /// Exercises the drawing batch without a display or a Vulkan driver.
        const TestCase Submission("A frame shares both image transfers with the compute join and timeline", []
        {
            using namespace render::vulkan;
            // Unique identities only. No Vulkan calls use these handles.
            std::array<std::uint64_t, 6> storage = {};
            const auto handle = [&](std::size_t index)
            {
                return reinterpret_cast<VkSemaphore>(&storage[index]);
            };
            constexpr auto Consumers = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            constexpr std::uint64_t Point = 0x1'0000'0012;
            const std::array<VkCommandBufferSubmitInfo, 2> commands = {};
            PresentationSubmission extra = {};
            RUNNER_CHECK(extra.Completion.Wait() == VK_NOT_READY);
            FrameSubmission frame = { .Timeline = handle(0), .Value = Point, .Computed = handle(1), .Consumers = Consumers, .Acquired = handle(2), .Rendered = handle(3), .Presentation = &extra };
            extra.Acquired = handle(4);
            extra.Rendered = handle(5);
            FrameSemaphores semaphores;
            auto submit = semaphores.Prepare(frame, commands);
            RUNNER_CHECK(submit.commandBufferInfoCount == 2 && submit.pCommandBufferInfos == commands.data());
            RUNNER_CHECK(submit.waitSemaphoreInfoCount == 3 && submit.signalSemaphoreInfoCount == 3);
            RUNNER_CHECK(submit.pSignalSemaphoreInfos[0].semaphore == frame.Timeline && submit.pSignalSemaphoreInfos[0].value == Point);
            RUNNER_CHECK(submit.pWaitSemaphoreInfos[2].semaphore == frame.Computed && submit.pWaitSemaphoreInfos[2].stageMask == Consumers);
            for (unsigned index = 0; index < 2; ++index)
            {
                const auto& wait = submit.pWaitSemaphoreInfos[index];
                const auto& signal = submit.pSignalSemaphoreInfos[index + 1];
                RUNNER_CHECK(wait.semaphore == (index ? extra.Acquired : frame.Acquired));
                RUNNER_CHECK(signal.semaphore == (index ? extra.Rendered : frame.Rendered));
                RUNNER_CHECK(wait.stageMask == VK_PIPELINE_STAGE_2_TRANSFER_BIT && wait.value == 0 && signal.value == 0);
            }
            for (unsigned index = 0; index < submit.signalSemaphoreInfoCount; ++index)
                RUNNER_CHECK(submit.pSignalSemaphoreInfos[index].stageMask == VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT);

            // Serial compute needs both transfers but no join.
            frame.Consumers = 0;
            submit = semaphores.Prepare(frame, commands);
            RUNNER_CHECK(submit.waitSemaphoreInfoCount == 2 && submit.signalSemaphoreInfoCount == 3);
            RUNNER_CHECK(submit.pWaitSemaphoreInfos[1].semaphore == extra.Acquired);
            RUNNER_CHECK(submit.pSignalSemaphoreInfos[2].semaphore == extra.Rendered);

            // A missed second acquisition must leave no pending wait or signal.
            frame.Consumers = Consumers;
            extra = {};
            ++frame.Value;
            submit = semaphores.Prepare(frame, commands);
            RUNNER_CHECK(submit.waitSemaphoreInfoCount == 2 && submit.signalSemaphoreInfoCount == 2);
            RUNNER_CHECK(submit.pWaitSemaphoreInfos[1].semaphore == frame.Computed);
            RUNNER_CHECK(submit.pSignalSemaphoreInfos[0].value == Point + 1);
            frame.Consumers = 0;
            frame.Presentation = nullptr;
            submit = semaphores.Prepare(frame, commands);
            RUNNER_CHECK(submit.waitSemaphoreInfoCount == 1 && submit.signalSemaphoreInfoCount == 2);

            // Releasing an observer may submit a partial frame without presenting.
            frame.Acquired = VK_NULL_HANDLE;
            frame.Rendered = VK_NULL_HANDLE;
            submit = semaphores.Prepare(frame, commands);
            RUNNER_CHECK(!submit.waitSemaphoreInfoCount && submit.signalSemaphoreInfoCount == 1);
            frame.Consumers = Consumers;
            submit = semaphores.Prepare(frame, commands);
            RUNNER_CHECK(submit.waitSemaphoreInfoCount == 1 && submit.pWaitSemaphoreInfos[0].semaphore == frame.Computed);
            RUNNER_CHECK(submit.signalSemaphoreInfoCount == 1 && submit.pSignalSemaphoreInfos[0].semaphore == frame.Timeline);
        });

        const TestCase SurfaceReview("Repeated surface advisories preserve a matching swapchain", []
        {
            constexpr auto Identity = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
            const render::vulkan::SwapchainSurface surface{ { 1560, 720 }, { 1280, 720 }, Identity, true };
            RUNNER_CHECK(surface.Matches({ 1280, 720 }, Identity, false));
            RUNNER_CHECK(!surface.Matches({ 1560, 720 }, Identity, false));
            RUNNER_CHECK(!surface.Matches({ 1280, 800 }, Identity, false));
            RUNNER_CHECK(!surface.Matches({ 1280, 720 }, VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR, false));
            RUNNER_CHECK(!surface.Matches({ 1280, 720 }, Identity, true));
        });

        const TestCase Raster("Scene raster matches the fitted picture at the requested height", []
        {
            using render::SceneSample;
            constexpr render::Extent Native{ 640, 480 };
            constexpr render::Extent Full{ 1920, 1080 };
            constexpr render::Extent Quality{ 1280, 720 };
            constexpr render::Extent Classic{ 1440, 1080 };
            RUNNER_CHECK(SceneSample::RasterSize(Native, 1080, Full) == Full);
            RUNNER_CHECK(SceneSample::RasterSize(Native, 720, Full) == Quality);
            RUNNER_CHECK(SceneSample::RasterSize(Native, 1080, Classic) == Classic);
            RUNNER_CHECK(SceneSample::RasterSize(Native, 1080, {}) == Classic);
            RUNNER_CHECK(SceneSample::RasterSize(Native, 0, Full) == Native);
            RUNNER_CHECK(SceneSample::RasterSize({}, 720, Full) == render::Extent{});
        });

        const TestCase Fit("A fitted picture keeps whole rows and columns at matching display ratios", []
        {
            constexpr float Wide = 16.f / 9.f;
            constexpr render::Extent HD = { 1280, 720 };
            constexpr render::Extent FullHD = { 1920, 1080 };
            RUNNER_CHECK(render::FitPicture(HD, Wide) == HD);
            RUNNER_CHECK(render::FitPicture(FullHD, Wide) == FullHD);
            RUNNER_CHECK(render::FitPicture({ 1280, 960 }, Wide) == HD);
            RUNNER_CHECK(render::FitPicture({ 2560, 1080 }, Wide) == FullHD);
            RUNNER_CHECK(render::FitPicture({}, Wide).Height == 0);
        });

        const TestCase PictureBlit("Presentation keeps native and generated pictures in the same rectangle", []
        {
            using render::vulkan::CoversOutput;
            using render::vulkan::PictureBlit;
            constexpr render::Extent Source{ 1280, 720 };
            const auto wide = PictureBlit(Source, { 1560, 720 }, 16.f / 9.f);
            RUNNER_CHECK(wide.srcOffsets[1].x == 1280 && wide.srcOffsets[1].y == 720);
            RUNNER_CHECK(wide.dstOffsets[0].x == 140 && wide.dstOffsets[1].x == 1420);
            RUNNER_CHECK(wide.dstOffsets[0].y == 0 && wide.dstOffsets[1].y == 720);
            const auto tall = PictureBlit(Source, { 1280, 961 }, 0);
            RUNNER_CHECK(tall.dstOffsets[0].y == 120 && tall.dstOffsets[1].y == 840);
            const auto anamorphic = PictureBlit({ 640, 480 }, { 1920, 1080 }, 16.f / 9.f);
            RUNNER_CHECK(!CoversOutput(wide, { 1560, 720 }));
            RUNNER_CHECK(!CoversOutput(tall, { 1280, 961 }));
            RUNNER_CHECK(!CoversOutput(PictureBlit(Source, { 1280, 721 }, 0), { 1280, 721 }));
            RUNNER_CHECK(CoversOutput(anamorphic, { 1920, 1080 }));
            RUNNER_CHECK(anamorphic.dstOffsets[0].x == 0 && anamorphic.dstOffsets[1].x == 1920);
            RUNNER_CHECK(anamorphic.dstOffsets[0].y == 0 && anamorphic.dstOffsets[1].y == 1080);
        });

        // Opens a window, so it runs only where asked to, on a display of its own:
        // RUNNER_TEST_WINDOW=1, inside a headless compositor.
        bool IsWindowRequested()
        {
            const char* value = std::getenv("RUNNER_TEST_WINDOW");
            return value && std::string_view(value) == "1";
        }

        /// Rejects the first swapchain request to exercise device fallback on a real window.
        struct Declined final : render::PassObserver, render::vulkan::Presentation
        {
            bool Requested = false;
            bool Opened = false;
            bool Distinct = false;

            unsigned Recordings = 0;
            unsigned Independent = 0;
            bool Valid = true;

            void PassEnd(render::Backend& backend, const render::PassInfo& ended) override
            {
                // Alternate occupied and unused submissions as the slots wrap.
                if (ended.Frame % 3 == 1)
                    return;
                auto pass = render::vulkan::Pass::Open(backend, ended);
                if (!pass)
                {
                    Valid = false;
                    return;
                }
                ++Recordings;
                const auto families = pass->GetQueueFamilies();
                const auto original = pass->Commands;
                Valid &= !pass->BeginAsync(0) && pass->Commands == original;
                const auto commands = pass->BeginAsync(VK_PIPELINE_STAGE_2_TRANSFER_BIT);
                if (commands)
                {
                    ++Independent;
                    const auto next = pass->Commands;
                    Valid &= next && next != original && commands != next && commands != original;
                    Valid &= commands == pass->BeginAsync(VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT) && next == pass->Commands;
                }
                else
                    Valid &= families[0] == families[1] && original == pass->Commands;
            }

            void FrameBegin(render::Backend& backend, const render::FrameInfo& frame) override
            {
                if (frame.Index == 2 && IsAvailable(backend))
                    Requested = Select(backend, *this, this);
            }

            VkSwapchainKHR Open(const VkSwapchainCreateInfoKHR&, const render::vulkan::PresentationQueues& queues, render::vulkan::SwapchainFunctions&) noexcept override
            {
                Opened = true;
                Distinct = queues.Drawing.Handle && queues.Presenting.Handle && queues.Acquisition.Handle && queues.Drawing.Handle != queues.Presenting.Handle && queues.Presenting.Handle != queues.Acquisition.Handle && queues.Drawing.Handle != queues.Acquisition.Handle;
                return VK_NULL_HANDLE;
            }

            void Prepare(VkCommandBuffer, const render::PresentInfo&) noexcept override
            {
            }

            void Drain() noexcept override
            {
            }

            void Close() noexcept override
            {
            }
        };

        // Renders on the GPU, so it runs only where asked to: RUNNER_TEST_GPU=1.
        bool IsGPURequested()
        {
            const char* value = std::getenv("RUNNER_TEST_GPU");
            return value && std::string_view(value) == "1";
        }

        const TestCase Timing("Offscreen frames report the GPU time they take", []
        {
            if (!IsGPURequested())
            {
                std::println("skip: set RUNNER_TEST_GPU=1 to render");
                return;
            }
            std::string failure;
            auto backend = render::CreateVulkanBackend(nullptr, false, failure);
            if (!backend)
            {
                std::println("skip: no Vulkan device: {}", failure);
                return;
            }
            const auto renderer = std::make_unique<render::Renderer>(std::move(backend));
            const render::Extent size{ 640, 480 };
            const render::TargetHandle target = renderer->CreateTarget({ .Size = size, .PixelFormat = render::Format::BGRA8 });
            RUNNER_CHECK(renderer->GetFrameTime().count() == 0);
            // Slots are measured as they are reused, so more frames than are in flight.
            for (int frame = 0; frame < 8; frame++)
            {
                renderer->BeginPass(target, {}, size, true);
                renderer->Clear({ .Color = true, .ColorValue = { 0.0f, 0.5f, 1.0f, 1.0f }, .Area = { 0, 0, size.Width, size.Height } });
                renderer->Present(target, size, render::Format::BGRA8);
            }
            renderer->Finish();
            if (renderer->GetCapabilities().FrameTiming)
            {
                const auto measured = renderer->GetFrameTime();
                std::println("GPU frame time: {} ns", measured.count());
                RUNNER_CHECK(measured.count() > 0 && measured < std::chrono::milliseconds(100));
            }
            else
            {
                std::println("skip: the device keeps no timestamps");
            }
            renderer->DestroyTarget(target);
        });

        const TestCase Resume("Vulkan resumes on a replacement surface of the same size", []
        {
            if (!IsWindowRequested())
                return;
            auto window = platform::Window::Create("bRunner resume", { 800, 600 });
            RUNNER_CHECK(window);
            if (!window)
                return;
            std::string failure;
            auto backend = render::CreateVulkanBackend(window.get(), true, failure);
            RUNNER_CHECK(backend && backend->Presents());
            if (!backend)
                return;
            const auto* device = backend.get();
            render::Renderer renderer(std::move(backend));
            const render::Extent size{ 640, 480 };
            const auto target = renderer.CreateTarget({ .Size = size, .PixelFormat = render::Format::BGRA8 });
            const auto draw = [&]
            {
                renderer.BeginPass(target, {}, size, true);
                renderer.Clear({ .Color = true, .ColorValue = { 0.f, 0.5f, 1.f, 1.f }, .Area = { 0, 0, size.Width, size.Height } });
                renderer.Present(target, size, render::Format::BGRA8);
                renderer.Finish();
            };
            draw();
            const auto pixels = window->GetPixelSize();
            for (bool drawWhilePaused : { true, false, true })
            {
                const auto initial = window->GetSurfaceGeneration();
                RUNNER_CHECK(platformevents::SetForeground(false));
                RUNNER_CHECK(!window->HasSurface());
                if (drawWhilePaused)
                {
                    draw();
                    RUNNER_CHECK(!device->Presents());
                }
                RUNNER_CHECK(platformevents::SetForeground(true));
                RUNNER_CHECK(window->HasSurface() && window->GetSurfaceGeneration() != initial);
                RUNNER_CHECK(window->GetPixelSize() == pixels);
                draw();
                RUNNER_CHECK(device->Presents());
            }
            RUNNER_CHECK(device->GetFrameIndex() == 6);
            renderer.DestroyTarget(target);
        });

        const TestCase Present("Frames are presented into a window", []
        {
            if (!IsWindowRequested())
            {
                std::println("skip: set RUNNER_TEST_WINDOW=1 to open a window");
                return;
            }
            auto window = platform::Window::Create("bRunner test", { 800, 600 });
            RUNNER_CHECK(window);
            if (!window)
            {
                return;
            }
            std::string failure;
            auto backend = render::CreateVulkanBackend(window.get(), true, failure);
            RUNNER_CHECK(backend && backend->Presents());
            if (!backend)
            {
                return;
            }
            const auto renderer = std::make_unique<render::Renderer>(std::move(backend));
            Declined observer;
            renderer->AddObserver(observer);
            const render::Extent size{ 640, 480 };
            const render::TargetHandle target = renderer->CreateTarget({ .Size = size, .PixelFormat = render::Format::BGRA8 });
            RUNNER_CHECK(target);
            // More frames than are in flight, so that frame slots and swapchain images are
            // reused.
            for (int frame = 0; frame < 8; frame++)
            {
                renderer->BeginPass(target, {}, size, true);
                renderer->Clear({ .Color = true, .ColorValue = { 1.0f, 0.5f, 0.0f, 1.0f }, .Area = { 0, 0, size.Width, size.Height } });
                renderer->Present(target, size, render::Format::BGRA8);
            }
            renderer->Finish();
            RUNNER_CHECK(renderer->GetBackend().GetFrameIndex() == 8);
            renderer->RemoveObserver(observer);
            RUNNER_CHECK(observer.Valid && observer.Recordings >= 5);
            std::println("asynchronous recordings: {} of {}", observer.Independent, observer.Recordings);
            RUNNER_CHECK(observer.Requested == observer.Opened);
            RUNNER_CHECK(!observer.Opened || observer.Distinct);
            std::println("presentation queues: {}", observer.Distinct ? "independent" : "single");
            renderer->DestroyTarget(target);
        });
    }
}
