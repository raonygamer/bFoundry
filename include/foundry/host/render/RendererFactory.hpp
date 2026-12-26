#pragma once

#include <foundry/Export.hpp>

#include <foundry/host/platform/Window.hpp>
#include <foundry/host/render/Renderer.hpp>

#include <memory>
#include <string>

namespace foundry::host::render
{
    /// Creates a device without a display or GPU, retaining pass observation and recording.
    ///
    /// @param titleColor Maximum title color format reported to callers.
    /// @return A backend that discards submitted work.
    FOUNDRY_API std::unique_ptr<Backend> CreateNullBackend(Format titleColor = Format::BGRA8);

    /// Requests a Vulkan backend, retaining the reason for failure when unavailable.
    ///
    /// @param window Optional destination for presentation.
    /// @param paced Whether to wait for vertical blank.
    /// @param failure Diagnostic returned if device creation fails.
    /// @return Device or null. An offscreen device reports false from Backend::Presents.
    FOUNDRY_API std::unique_ptr<Backend> CreateVulkanBackend(platform::Window* window, bool paced, std::string& failure);

    /// Chooses the best available renderer, falling back to a null backend so the title can run without graphics.
    ///
    /// Vulkan can also render offscreen if it cannot present to the window. The OpenGL backend is reserved for a
    /// future fallback between Vulkan and the null backend.
    ///
    /// @param window Destination for presentation, or null for offscreen rendering.
    /// @param paced True to wait for vertical blank, false to present immediately when supported.
    /// @param threaded True to carry out backend work on a dedicated render thread.
    /// @return Renderer owning the selected backend, even if no graphics device is usable.
    /// @note A supplied window must outlive the renderer.
    FOUNDRY_API std::unique_ptr<Renderer> CreateRenderer(platform::Window* window, bool paced, bool threaded);
}
