#include <foundry/debug/GuideLayer.hpp>

#include <algorithm>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        /// Every layer made, null where one has gone, whose place the next one takes.
        std::vector<GuideLayer*> Layers;

        /// @param layer A new layer.
        /// @return Its place.
        std::size_t Register(GuideLayer* layer)
        {
            const auto free = std::ranges::find(Layers, nullptr);
            const auto place = static_cast<std::size_t>(free - Layers.begin());
            if (free == Layers.end())
            {
                Layers.push_back(layer);
            }
            else
            {
                *free = layer;
            }
            return place;
        }
    }

    GuideLayer::GuideLayer() :
        slot(Register(this))
    {
    }

    GuideLayer::~GuideLayer()
    {
        Layers[slot] = nullptr;
    }

    void GuideLayer::Set(std::vector<GuideBox> outlines) noexcept
    {
        boxes = std::move(outlines);
    }

    std::span<GuideLayer* const> GuideLayer::Registered() noexcept
    {
        return Layers;
    }
}
