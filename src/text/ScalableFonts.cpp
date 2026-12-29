#include <foundry/text/ScalableFonts.hpp>

#include <foundry/black/Draw2D.hpp>
#include <foundry/black/Game.hpp>

#include <foundry/text/CurveCoverage.hpp>
#include <foundry/text/FontAtlas.hpp>
#include <foundry/text/FontCache.hpp>
#include <foundry/text/FontFace.hpp>
#include <foundry/text/FontSource.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/interface/Draw2D.hpp>
#include <foundry/ui/MenuFont.hpp>

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/Logger.hpp>

#include <foundry/host/Presentation.hpp>
#include <foundry/host/d3d/D3DLayout.hpp>

#include <algorithm>
#include <bit>
#include <chrono>
#include <new>

namespace foundry::text
{
    namespace
    {

        /// Reads the current font slots from the game.
        ///
        /// @return Big and small guest font pointers, empty when the game is unavailable.
        std::array<GPointer<const black::Font>, 2> GetFontObjects()
        {
            const black::Game* const game = black::Game::Get();
            if (!game)
            {
                return {};
            }
            return game->Fonts;
        }

        /// Chooses a power-of-two density for glyph coverage.
        ///
        /// @note BLACK's interface uses 480 lines. Sampling at twice the corresponding output density allows for
        ///       text enlarged to twice its size.
        /// @param tall Interface height in pixels.
        /// @return Coverage texels per bitmap texel, between two and eight.
        std::uint32_t CoverageScale(std::uint32_t tall)
        {
            constexpr std::uint32_t GameLines = 480;
            constexpr std::uint32_t Finest = 8;
            const std::uint32_t wanted = (2 * tall + GameLines - 1) / GameLines;
            return std::clamp(std::bit_ceil(std::max(wanted, 1u)), 2u, Finest);
        }

        /// Clamps a material preference and rounds it to the nearest menu step.
        ///
        /// @param percent Requested percentage.
        /// @param most Upper limit on the step grid.
        /// @return Supported percentage.
        std::int32_t Stepped(std::int32_t percent, std::int32_t most)
        {
            const std::int32_t bounded = std::clamp(percent, 0, most);
            return (bounded + ScalableFonts::PercentStep / 2) / ScalableFonts::PercentStep * ScalableFonts::PercentStep;
        }
    }

    ScalableFonts::ScalableFonts(bjit::guest::Machine& machine, foundry::host::Presentation& display, std::filesystem::path fontFolder) :
        presentation(display),
        folder(std::move(fontFolder)),
        hooks(machine)
    {
        constexpr std::array Sites = { interface::draw2d::BatchDraw, interface::draw2d::ApplyTextures };
        if (!black::Batch2D::Flush || !game::Present(game::CodeSearch(machine), "scalable fonts", Sites))
        {
            Logger::Warn("text: scalable fonts disabled: 2D batch not hooked");
            return;
        }
        available = hooks.HookFunction(black::Batch2D::Flush, [this](GOriginal<void()>& original)
        {
            Flush([&original]
            {
                original();
            });
        });
    }

    ScalableFonts::~ScalableFonts()
    {
        if (work.valid())
        {
            work.wait();
        }
        for (std::size_t i = 0; i < active.size(); ++i)
        {
            Detach(i);
        }
    }

    void ScalableFonts::SetEnabled(bool on) noexcept
    {
        enabled = on;
    }

    void ScalableFonts::SetAAStrength(std::int32_t percent) noexcept
    {
        aaStrength = Stepped(percent, MostAAStrength);
        parametersChanged = true;
    }

    void ScalableFonts::SetSharpness(std::int32_t percent) noexcept
    {
        sharpness = Stepped(percent, MostSharpness);
        parametersChanged = true;
    }

    void ScalableFonts::SetGlyphSpacing(bool spacing) noexcept
    {
        glyphSpacing = spacing;
    }

    void ScalableFonts::Flush(const std::function<void()>& original)
    {
        Tick();
        // The batch's draw binds the texture the 2D drawing asks for first, where it differs
        // from the one it last bound, and keeps the bound one otherwise.
        const bjit::guest::Address asked = *black::Draw2D::Material;
        using foundry::host::d3d::layout::Device;
        const bjit::guest::Address texture = asked != *black::Draw2D::AppliedTextures ? asked : GPointer<const Device>(Device::Instance)->Textures[0];
        const Active* font = nullptr;
        for (std::size_t i = 0; i < active.size(); ++i)
        {
            if (active[i].Material != 0 && texture != 0 && observed[i].Material == texture)
            {
                font = &active[i];
            }
        }
        const std::uint32_t count = *black::Batch2D::VertexCount;
        const std::uint32_t primitive = *black::Batch2D::Primitive;
        // Without AA, each pixel samples its centre, which needs no fringe.
        if (!font || aaStrength <= 0 || count < 3 || count > black::Batch2D::Capacity || (primitive != black::Batch2D::Quads && primitive != black::Batch2D::Strip))
        {
            original();
            return;
        }
        const std::span<black::Batch2D::Vertex> vertices = { black::Batch2D::Vertices.Get(), black::Batch2D::Capacity };
        std::array<black::Batch2D::Vertex, black::Batch2D::Capacity> saved;
        std::copy_n(vertices.begin(), count, saved.begin());
        font->Atlas->GetBatch().Expand(primitive, std::span(saved).first(count), vertices.first(count));
        original();
        // The strip's writer seeds the next batch from the last two vertices of a full
        // batch after the flush returns.
        if (primitive == black::Batch2D::Strip && count == black::Batch2D::Capacity)
        {
            std::copy_n(saved.end() - 2, 2, vertices.end() - 2);
        }
    }

    void ScalableFonts::Tick()
    {
        const std::array<GPointer<const black::Font>, 2> objects = GetFontObjects();
        std::array<SourceID, 2> current = {};
        for (std::size_t i = 0; i < current.size(); ++i)
        {
            if (objects[i] && objects[i]->Material)
            {
                const foundry::host::d3d::layout::Texture& texture = *objects[i]->Material;
                current[i] = { objects[i].GetAddress(), objects[i]->Material.GetAddress(), texture.Data, texture.Format, objects[i]->Last.GetAddress() };
            }
        }
        if (current != observed)
        {
            for (std::size_t i = 0; i < current.size(); ++i)
            {
                if (current[i] == observed[i])
                {
                    continue;
                }
                // Spacing is written back only into the font it was written into.
                if (current[i].Object != observed[i].Object)
                {
                    active[i].Atlas.reset();
                }
                Detach(i);
                sources[i].reset();
                if (current[i].Material)
                {
                    if (std::optional<FontSource> source = FontSource::Capture(*objects[i]))
                    {
                        sources[i] = std::make_shared<FontSource>(std::move(*source));
                    }
                }
            }
            observed = current;
        }
        if (work.valid() && work.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            PreparedFonts result;
            try
            {
                result = work.get();
            }
            catch (const std::exception& error)
            {
                Logger::Warn("text: font reconstruction failed: {}", error.what());
            }
            for (std::size_t i = 0; i < result.size(); ++i)
            {
                Prepared& prepared = result[i];
                if (!prepared.Source || prepared.Source != sources[i])
                {
                    continue;
                }
                Detach(i);
                active[i] = { prepared.Source, std::move(prepared.Atlas), prepared.Scale, 0 };
                if (active[i].Atlas)
                {
                    const FontAtlas& atlas = *active[i].Atlas;
                    Logger::Debug("text: font {} outlined, atlas {}x{}, coverage scale {}", i, atlas.GetWidth(), atlas.GetHeight(), atlas.GetScale());
                }
            }
        }
        const bool spacing = enabled && glyphSpacing;
        for (Active& slot : active)
        {
            if (!slot.Atlas)
            {
                continue;
            }
            if (enabled && slot.Material == 0)
            {
                const FontAtlas& atlas = *slot.Atlas;
                slot.Material = presentation.AttachTextureMaterial({
                    .Texture = slot.Source->Texels,
                    .Writer = &WriteCurveCoverage,
                    .Size = { atlas.GetWidth(), atlas.GetHeight() },
                    .Levels = atlas.GetLevels(),
                    .Texels = atlas.GetTexels(),
                });
                ApplyParameters(slot);
            }
            else if (!enabled && slot.Material != 0)
            {
                presentation.DetachTextureMaterial(slot.Material);
                slot.Material = 0;
            }
            else if (parametersChanged)
            {
                ApplyParameters(slot);
            }
            ApplySpacing(slot, spacing);
        }
        parametersChanged = false;
        if (const std::uint32_t tall = presentation.GetInterfaceSize()[1]; tall != 0)
        {
            scale = CoverageScale(tall);
        }
        if (enabled && !work.valid() && (requested != sources || requestedScale != scale))
        {
            Prepare();
        }
    }

    void ScalableFonts::Prepare()
    {
        requested = sources;
        requestedScale = scale;
        std::array<std::shared_ptr<FontSource>, 2> pending = sources;
        for (std::size_t i = 0; i < pending.size(); ++i)
        {
            if (active[i].Atlas && active[i].Source == pending[i] && active[i].Scale == scale)
            {
                pending[i].reset();
            }
        }
        if (!pending[0] && !pending[1])
        {
            return;
        }
        work = std::async(std::launch::async, [this, pending, targetScale = scale]
        {
            PreparedFonts result;
            for (std::size_t i = 0; i < pending.size(); ++i)
            {
                if (!pending[i])
                {
                    continue;
                }
                Prepared& item = result[i];
                item.Source = pending[i];
                item.Scale = targetScale;
                try
                {
                    pending[i]->DecodePixels();
                    if (!faceSources[i] || !(*faceSources[i] == *pending[i]))
                    {
                        // The first font is the big one, whose symbols the small one takes.
                        std::unique_ptr<FontFace> face = FontCache::Load(folder, *pending[i], i == 0, faceSources[0].get());
                        faces[i] = std::move(face);
                        faceSources[i] = faces[i] ? pending[i] : nullptr;
                    }
                    if (faces[i])
                    {
                        item.Atlas = FontAtlas::Create(*pending[i], *faces[i], targetScale);
                    }
                }
                catch (const std::bad_alloc&)
                {
                    // The font keeps its bitmap.
                }
            }
            return result;
        });
    }

    void ScalableFonts::Detach(std::size_t index)
    {
        Active& slot = active[index];
        if (slot.Atlas)
        {
            ApplySpacing(slot, false);
        }
        if (slot.Material != 0)
        {
            presentation.DetachTextureMaterial(slot.Material);
        }
        slot = {};
    }

    void ScalableFonts::ApplyParameters(const Active& slot)
    {
        if (slot.Material != 0)
        {
            presentation.SetTextureMaterialParameters(slot.Material, { static_cast<float>(aaStrength) * 0.01f - 1.0f, static_cast<float>(sharpness) * 0.01f, 0.0f, 0.0f });
        }
    }

    void ScalableFonts::ApplySpacing(Active& slot, bool spacing)
    {
        for (std::size_t i = 0; i < active.size(); ++i)
        {
            if (&active[i] == &slot && observed[i].Object != 0)
            {
                slot.Atlas->GetSpacing().SetEnabled(*GPointer<const black::Font>(observed[i].Object), spacing);
            }
        }
    }
}
