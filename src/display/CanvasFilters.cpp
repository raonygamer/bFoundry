#include <foundry/display/CanvasFilters.hpp>

#include <algorithm>
#include <bit>
#include <utility>

namespace foundry::display
{
    using namespace host::render;

    CanvasFilters::CanvasFilters(Renderer& recorder) noexcept :
        renderer(recorder),
        maxSide(recorder.GetCapabilities().MaxTargetSize)
    {
    }

    CanvasFilters::~CanvasFilters()
    {
        for (const auto& entry : active)
            renderer.DestroyTexture(entry.Image);
        for (auto shader : programs)
            renderer.DestroyShader(shader);
    }

    ShaderHandle CanvasFilters::Load(const runner::package::Path& file)
    {
        if (renderer.GetCapabilities().Backend == BackendKind::Null)
            return {};
        const auto program = graphics::LoadShader(renderer, ShaderStage::Fragment, file);
        if (program)
            programs.push_back(program);
        return program;
    }

    std::uint32_t CanvasFilters::Attach(CanvasFilter filter)
    {
        const auto [width, height] = filter.Size;
        const auto side = std::max(width, height);
        if (!filter.Texture || !filter.Fragment || !filter.Texels || !width || !height ||
            side > maxSide || !filter.Levels || filter.Levels > static_cast<std::uint32_t>(std::bit_width(side)))
            return 0;
        std::uint64_t total = 0;
        for (std::uint32_t level = 0; level < filter.Levels; ++level)
            total += std::uint64_t{ std::max(1u, width >> level) } * std::max(1u, height >> level);
        if (total != filter.Texels->size())
            return 0;
        const std::lock_guard lock(mutex);
        const auto id = next++;
        changes.push_back({ id, std::move(filter) });
        pending.store(true, std::memory_order_release);
        return id;
    }

    void CanvasFilters::Detach(std::uint32_t id)
    {
        if (!id)
            return;
        const std::lock_guard lock(mutex);
        changes.push_back({ id, {}, true });
        pending.store(true, std::memory_order_release);
    }

    void CanvasFilters::SetParameters(std::uint32_t id, std::array<float, 4> values)
    {
        if (!id)
            return;
        const std::lock_guard lock(mutex);
        changes.push_back({ id, {} });
        changes.back().Filter.Parameters = values;
        pending.store(true, std::memory_order_release);
    }

    void CanvasFilters::Synchronize()
    {
        {
            const std::lock_guard lock(mutex);
            changes.swap(processing);
            pending.store(false, std::memory_order_relaxed);
        }
        for (auto& change : processing)
        {
            if (change.Filter.Texels)
            {
                auto& filter = change.Filter;
                const auto old = std::ranges::find_if(active, [&](const Entry& entry)
                {
                    return entry.Filter.Texture == filter.Texture;
                });
                if (old == active.end())
                    active.push_back({ change.ID, std::move(filter), {} });
                else
                {
                    renderer.DestroyTexture(old->Image);
                    *old = { change.ID, std::move(filter), {} };
                }
                continue;
            }
            const auto entry = std::ranges::find(active, change.ID, &Entry::ID);
            if (entry == active.end())
                continue;
            if (change.Remove)
            {
                renderer.DestroyTexture(entry->Image);
                active.erase(entry);
            }
            else
                entry->Filter.Parameters = change.Filter.Parameters;
        }
        processing.clear();
    }

    CanvasMaterial CanvasFilters::Resolve(std::uint32_t texture)
    {
        if (pending.load(std::memory_order_acquire))
            Synchronize();
        for (auto& entry : active)
        {
            auto& filter = entry.Filter;
            if (filter.Texture != texture)
                continue;
            if (!entry.Image)
            {
                entry.Image = renderer.CreateTexture({ .Size = filter.Size, .Levels = filter.Levels });
                if (!entry.Image)
                    return {};
                auto pixels = std::span(*filter.Texels);
                for (std::uint32_t level = 0; level < filter.Levels; ++level)
                {
                    const auto width = std::max(1u, filter.Size.Width >> level);
                    const auto height = std::max(1u, filter.Size.Height >> level);
                    const std::size_t count = std::size_t{ width } * height;
                    renderer.UpdateTexture(entry.Image, level, 0, std::as_bytes(pixels.first(count)), width * 4);
                    pixels = pixels.subspan(count);
                }
                filter.Texels.reset();
            }
            return { entry.Image, filter.Fragment, filter.Parameters };
        }
        return {};
    }
}
