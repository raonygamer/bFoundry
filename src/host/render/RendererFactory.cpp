#include <foundry/host/render/RendererFactory.hpp>

#include <foundry/host/render/null/NullRenderer.hpp>
#include <foundry/host/render/vulkan/VulkanRenderer.hpp>
#include <runner/Log.hpp>

#include <string>

namespace foundry::host::render
{
    std::unique_ptr<Backend> CreateNullBackend(Format titleColor)
    {
        return std::make_unique<NullRenderer>(titleColor);
    }

    std::unique_ptr<Backend> CreateVulkanBackend(platform::Window* window, bool paced, std::string& failure)
    {
        return VulkanRenderer::Create(window, paced, failure);
    }

    std::unique_ptr<Renderer> CreateRenderer(platform::Window* window, bool paced, bool threaded)
    {
        std::string failure;
        if (auto vulkan = CreateVulkanBackend(window, paced, failure))
        {
            runner::LogLine("graphics: Vulkan, {}{}", vulkan->GetCapabilities().DeviceName, vulkan->Presents() ? "" : ", offscreen");
            auto renderer = std::make_unique<Renderer>(std::move(vulkan), threaded);
            renderer->SetVerticalSync(paced);
            return renderer;
        }
        runner::LogLine("graphics: Vulkan unavailable: {}", failure);
        runner::LogLine("graphics: null renderer");
        auto renderer = std::make_unique<Renderer>(CreateNullBackend(), threaded);
        renderer->SetVerticalSync(paced);
        return renderer;
    }
}
