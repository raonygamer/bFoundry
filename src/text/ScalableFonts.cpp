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

#include <runner/Presentation.hpp>

#include <algorithm>
#include <bit>
#include <chrono>
#include <new>

namespace foundry::text
{
    namespace
    {

        // The game's fonts, where it has loaded them.
        std::array<GPointer<const black::Font>, 2> fontObjects()
        {
            const black::Game* const game = black::Game::get();
            if (!game)
            {
                return {};
            }
            return game->Fonts;
        }

        // The coverage tiles' texels to each of a font bitmap's, for an interface height
        // tall: twice the interface's pixels to each of the game's 480 lines, so that text
        // drawn up to twice its size samples them.
        std::uint32_t coverageScale(std::uint32_t tall)
        {
            constexpr std::uint32_t GameLines = 480;
            constexpr std::uint32_t Finest = 8;
            const std::uint32_t wanted = (2 * tall + GameLines - 1) / GameLines;
            return std::clamp(std::bit_ceil(std::max(wanted, 1u)), 2u, Finest);
        }

        std::int32_t stepped(std::int32_t percent, std::int32_t most)
        {
            const std::int32_t bounded = std::clamp(percent, 0, most);
            return (bounded + ScalableFonts::PercentStep / 2) / ScalableFonts::PercentStep * ScalableFonts::PercentStep;
        }
    }

    ScalableFonts::ScalableFonts(bjit::guest::Machine& recompiler, runner::Presentation& presentation, std::filesystem::path folder) :
        m_Presentation(presentation),
        m_Folder(std::move(folder)),
        m_Hooks(recompiler)
    {
        constexpr std::array Sites = { interface::draw2d::BatchDraw, interface::draw2d::ApplyTextures };
        if (!black::D3DDevice::SetTexture || !black::Batch2D::flush || !game::present(game::CodeSearch(recompiler), "scalable fonts", Sites))
        {
            Logger::warn("text: scalable fonts disabled: 2D batch not hooked");
            return;
        }
        // What D3DDevice_SetTexture bound to the first stage, which the batch draws with where
        // the 2D drawing does not bind its own as it flushes.
        const bool bound = m_Hooks.hookFunction(black::D3DDevice::SetTexture, [this](GOriginal<void(std::uint32_t, bjit::guest::Address)>& original, std::uint32_t stage, bjit::guest::Address texture)
        {
            if (stage == 0)
            {
                m_Bound = texture;
            }
            original(stage, texture);
        });
        m_Available = bound && m_Hooks.hookFunction(black::Batch2D::flush, [this](GOriginal<void()>& original)
        {
            flush([&original]
            {
                original();
            });
        });
    }

    ScalableFonts::~ScalableFonts()
    {
        if (m_Work.valid())
        {
            m_Work.wait();
        }
        for (std::size_t i = 0; i < m_Active.size(); ++i)
        {
            detach(i);
        }
    }

    void ScalableFonts::setEnabled(bool enabled) noexcept
    {
        m_Enabled = enabled;
    }

    void ScalableFonts::setAAStrength(std::int32_t percent) noexcept
    {
        m_AAStrength = stepped(percent, MostAAStrength);
        m_ParametersChanged = true;
    }

    void ScalableFonts::setSharpness(std::int32_t percent) noexcept
    {
        m_Sharpness = stepped(percent, MostSharpness);
        m_ParametersChanged = true;
    }

    void ScalableFonts::setGlyphSpacing(bool spacing) noexcept
    {
        m_GlyphSpacing = spacing;
    }

    void ScalableFonts::flush(const std::function<void()>& original)
    {
        tick();
        // The batch's draw binds the texture the 2D drawing asks for first, where it differs
        // from the one it last bound, and keeps the bound one otherwise.
        const bjit::guest::Address asked = *black::Draw2D::material;
        const bjit::guest::Address texture = asked != *black::Draw2D::appliedTextures ? asked : m_Bound;
        const Active* font = nullptr;
        for (std::size_t i = 0; i < m_Active.size(); ++i)
        {
            if (m_Active[i].Material != 0 && texture != 0 && m_Observed[i].Material == texture)
            {
                font = &m_Active[i];
            }
        }
        const std::uint32_t count = *black::Batch2D::vertexCount;
        const std::uint32_t primitive = *black::Batch2D::primitive;
        // Without AA, each pixel samples its centre, which needs no fringe.
        if (!font || m_AAStrength <= 0 || count < 3 || count > black::Batch2D::Capacity || (primitive != black::Batch2D::Quads && primitive != black::Batch2D::Strip))
        {
            original();
            return;
        }
        const std::span<black::Batch2D::Vertex> vertices = { black::Batch2D::vertices.get(), black::Batch2D::Capacity };
        std::array<black::Batch2D::Vertex, black::Batch2D::Capacity> saved;
        std::copy_n(vertices.begin(), count, saved.begin());
        font->Atlas->batch().expand(primitive, std::span(saved).first(count), vertices.first(count));
        original();
        // The strip's writer seeds the next batch from the last two vertices of a full
        // batch after the flush returns.
        if (primitive == black::Batch2D::Strip && count == black::Batch2D::Capacity)
        {
            std::copy_n(saved.end() - 2, 2, vertices.end() - 2);
        }
    }

    void ScalableFonts::tick()
    {
        const std::array<GPointer<const black::Font>, 2> objects = fontObjects();
        std::array<SourceID, 2> current = {};
        for (std::size_t i = 0; i < current.size(); ++i)
        {
            if (objects[i] && objects[i]->Material)
            {
                const runner::d3d::layout::Texture& texture = *objects[i]->Material;
                current[i] = { objects[i].address(), objects[i]->Material.address(), texture.Data, texture.Format, objects[i]->Last.address() };
            }
        }
        if (current != m_Observed)
        {
            for (std::size_t i = 0; i < current.size(); ++i)
            {
                if (current[i] == m_Observed[i])
                {
                    continue;
                }
                // Spacing is written back only into the font it was written into.
                if (current[i].Object != m_Observed[i].Object)
                {
                    m_Active[i].Atlas.reset();
                }
                detach(i);
                m_Sources[i].reset();
                if (current[i].Material)
                {
                    if (std::optional<FontSource> source = FontSource::capture(*objects[i]))
                    {
                        m_Sources[i] = std::make_shared<FontSource>(std::move(*source));
                    }
                }
            }
            m_Observed = current;
        }
        if (m_Work.valid() && m_Work.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            PreparedFonts result;
            try
            {
                result = m_Work.get();
            }
            catch (const std::exception& error)
            {
                Logger::warn("text: font reconstruction failed: {}", error.what());
            }
            for (std::size_t i = 0; i < result.size(); ++i)
            {
                Prepared& prepared = result[i];
                if (!prepared.Source || prepared.Source != m_Sources[i])
                {
                    continue;
                }
                detach(i);
                m_Active[i] = { prepared.Source, std::move(prepared.Atlas), prepared.Scale, 0 };
                if (m_Active[i].Atlas)
                {
                    const FontAtlas& atlas = *m_Active[i].Atlas;
                    Logger::info("text: font {} outlined, atlas {}x{}, coverage scale {}", i, atlas.width(), atlas.height(), atlas.scale());
                }
            }
        }
        const bool spacing = m_Enabled && m_GlyphSpacing;
        for (Active& active : m_Active)
        {
            if (!active.Atlas)
            {
                continue;
            }
            if (m_Enabled && active.Material == 0)
            {
                const FontAtlas& atlas = *active.Atlas;
                active.Material = m_Presentation.attachTextureMaterial({
                    .Texture = active.Source->Texels,
                    .Writer = &writeCurveCoverage,
                    .Size = { atlas.width(), atlas.height() },
                    .Levels = atlas.levels(),
                    .Texels = atlas.texels(),
                });
                applyParameters(active);
            }
            else if (!m_Enabled && active.Material != 0)
            {
                m_Presentation.detachTextureMaterial(active.Material);
                active.Material = 0;
            }
            else if (m_ParametersChanged)
            {
                applyParameters(active);
            }
            applySpacing(active, spacing);
        }
        m_ParametersChanged = false;
        if (const std::uint32_t tall = m_Presentation.interfaceSize()[1]; tall != 0)
        {
            m_Scale = coverageScale(tall);
        }
        if (m_Enabled && !m_Work.valid() && (m_Requested != m_Sources || m_RequestedScale != m_Scale))
        {
            prepare();
        }
    }

    void ScalableFonts::prepare()
    {
        m_Requested = m_Sources;
        m_RequestedScale = m_Scale;
        std::array<std::shared_ptr<FontSource>, 2> sources = m_Sources;
        for (std::size_t i = 0; i < sources.size(); ++i)
        {
            if (m_Active[i].Atlas && m_Active[i].Source == sources[i] && m_Active[i].Scale == m_Scale)
            {
                sources[i].reset();
            }
        }
        if (!sources[0] && !sources[1])
        {
            return;
        }
        m_Work = std::async(std::launch::async, [this, sources, scale = m_Scale]
        {
            PreparedFonts result;
            for (std::size_t i = 0; i < sources.size(); ++i)
            {
                if (!sources[i])
                {
                    continue;
                }
                Prepared& item = result[i];
                item.Source = sources[i];
                item.Scale = scale;
                try
                {
                    sources[i]->decodePixels();
                    if (!m_FaceSources[i] || !(*m_FaceSources[i] == *sources[i]))
                    {
                        // The first font is the big one, whose symbols the small one takes.
                        std::unique_ptr<FontFace> face = FontCache::load(m_Folder, *sources[i], i == 0, m_FaceSources[0].get());
                        m_Faces[i] = std::move(face);
                        m_FaceSources[i] = m_Faces[i] ? sources[i] : nullptr;
                    }
                    if (m_Faces[i])
                    {
                        item.Atlas = FontAtlas::create(*sources[i], *m_Faces[i], scale);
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

    void ScalableFonts::detach(std::size_t index)
    {
        Active& active = m_Active[index];
        if (active.Atlas)
        {
            applySpacing(active, false);
        }
        if (active.Material != 0)
        {
            m_Presentation.detachTextureMaterial(active.Material);
        }
        active = {};
    }

    void ScalableFonts::applyParameters(const Active& active)
    {
        if (active.Material != 0)
        {
            m_Presentation.setTextureMaterialParameters(active.Material, { static_cast<float>(m_AAStrength) * 0.01f - 1.0f, static_cast<float>(m_Sharpness) * 0.01f, 0.0f, 0.0f });
        }
    }

    void ScalableFonts::applySpacing(Active& active, bool spacing)
    {
        for (std::size_t i = 0; i < m_Active.size(); ++i)
        {
            if (&m_Active[i] == &active && m_Observed[i].Object != 0)
            {
                active.Atlas->spacing().setEnabled(*GPointer<const black::Font>(m_Observed[i].Object), spacing);
            }
        }
    }
}
