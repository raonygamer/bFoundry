#include <blackout/text/ScalableFonts.hpp>

#include "CurveCoverage.hpp"
#include "FontAtlas.hpp"
#include "FontCache.hpp"
#include "FontFace.hpp"
#include "FontSource.hpp"

#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/interface/Draw2D.hpp>
#include <blackout/ui/MenuFont.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/Logger.hpp>

#include <brunner/Presentation.hpp>

#include <algorithm>
#include <chrono>
#include <new>

namespace blackout::text
{
    namespace
    {
        namespace draw2d = interface::draw2d;

        // D3DDevice_SetTexture(stage, texture), stdcall: binds texture to stage in the device's
        // table at +0xF98. push ebx; mov ebx, [esp+8]; push esi; mov esi, [device];
        // mov eax, [esi+ebx*4+0xF98].
        constexpr game::CodeSite SetTexture = { 0x0026B530, "53 8B 5C 24 08 56 8B 35 ? ? ? ? 8B 84 9E 98 0F 00 00" };

        // The game's fonts, where it has loaded them.
        std::array<GPointer<const ui::Font>, 2> fontObjects()
        {
            const GPointer<const ui::GameFonts> game = *GPointer<const GPointer<const ui::GameFonts>>(ui::GameFonts::Current);
            if (!game)
            {
                return {};
            }
            return game->Fonts;
        }

        std::int32_t stepped(std::int32_t percent, std::int32_t most)
        {
            const std::int32_t bounded = std::clamp(percent, 0, most);
            return (bounded + ScalableFonts::PercentStep / 2) / ScalableFonts::PercentStep * ScalableFonts::PercentStep;
        }
    }

    ScalableFonts::ScalableFonts(bjit::Recompiler& recompiler, brunner::Presentation& presentation, std::filesystem::path folder) :
        m_Presentation(presentation),
        m_Folder(std::move(folder)),
        m_Hooks(recompiler)
    {
        constexpr std::array sites = { draw2d::FlushBatch, SetTexture };
        if (!game::present(game::CodeSearch(recompiler), "scalable fonts", sites))
        {
            Logger::warn("text: scalable fonts disabled: 2D batch not hooked");
            return;
        }
        // The batch draws with the texture bound to the first stage when it flushes, which
        // the 2D drawing's own material globals do not always name.
        const bool bound = m_Hooks.hookFunction(GFunction<void(std::uint32_t, bjit::Address)>(SetTexture.Address), [this](GOriginal<void(std::uint32_t, bjit::Address)>& original, std::uint32_t stage, bjit::Address texture)
        {
            if (stage == 0)
            {
                m_Bound = texture;
            }
            original(stage, texture);
        }, bjit::CallingConvention::Stdcall);
        m_Available = bound && m_Hooks.hookFunction(GFunction<void()>(draw2d::FlushBatch.Address), [this](GOriginal<void()>& original)
        {
            flush([&original]
            {
                original();
            });
        }, bjit::CallingConvention::Cdecl);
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
        const Active* font = nullptr;
        for (std::size_t i = 0; i < m_Active.size(); ++i)
        {
            if (m_Active[i].Material != 0 && m_Bound != 0 && m_Observed[i].Material == m_Bound)
            {
                font = &m_Active[i];
            }
        }
        const std::uint32_t count = *GPointer<const std::uint32_t>(draw2d::VertexCount);
        const std::uint32_t primitive = *GPointer<const std::uint32_t>(draw2d::BatchPrimitive);
        // Without AA, each pixel samples its centre, which needs no fringe.
        if (!font || m_AAStrength <= 0 || count < 3 || count > draw2d::BatchCapacity || (primitive != draw2d::BatchQuads && primitive != draw2d::BatchStrip))
        {
            original();
            return;
        }
        const std::span vertices(GPointer<draw2d::BatchVertex>(draw2d::BatchVertices).get(), draw2d::BatchCapacity);
        std::array<draw2d::BatchVertex, draw2d::BatchCapacity> saved;
        std::copy_n(vertices.begin(), count, saved.begin());
        font->Atlas->batch().expand(primitive, std::span(saved).first(count), vertices.first(count));
        original();
        // The strip's writer seeds the next batch from the last two vertices of a full
        // batch after the flush returns.
        if (primitive == draw2d::BatchStrip && count == draw2d::BatchCapacity)
        {
            std::copy_n(saved.end() - 2, 2, vertices.end() - 2);
        }
    }

    void ScalableFonts::tick()
    {
        const std::array<GPointer<const ui::Font>, 2> objects = fontObjects();
        std::array<SourceID, 2> current = {};
        for (std::size_t i = 0; i < current.size(); ++i)
        {
            if (objects[i] && objects[i]->Material)
            {
                const brunner::d3d::layout::Texture& texture = *objects[i]->Material;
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
                m_Active[i] = { prepared.Source, std::move(prepared.Atlas), 0 };
                if (m_Active[i].Atlas)
                {
                    Logger::info("text: font {} outlined, atlas {}x{}", i, m_Active[i].Atlas->width(), m_Active[i].Atlas->height());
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
        if (m_Enabled && !m_Work.valid() && m_Requested != m_Sources)
        {
            prepare();
        }
    }

    void ScalableFonts::prepare()
    {
        m_Requested = m_Sources;
        std::array<std::shared_ptr<FontSource>, 2> sources = m_Sources;
        for (std::size_t i = 0; i < sources.size(); ++i)
        {
            if (m_Active[i].Atlas && m_Active[i].Source == sources[i])
            {
                sources[i].reset();
            }
        }
        if (!sources[0] && !sources[1])
        {
            return;
        }
        m_Work = std::async(std::launch::async, [this, sources]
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
                try
                {
                    sources[i]->decodePixels();
                    if (!m_FaceSources[i] || !(*m_FaceSources[i] == *sources[i]))
                    {
                        // The first font is the big one.
                        std::unique_ptr<FontFace> face = FontCache::load(m_Folder, *sources[i], i == 0);
                        m_Faces[i] = std::move(face);
                        m_FaceSources[i] = m_Faces[i] ? sources[i] : nullptr;
                    }
                    if (m_Faces[i])
                    {
                        item.Atlas = FontAtlas::create(*sources[i], *m_Faces[i]);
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
                active.Atlas->spacing().setEnabled(*GPointer<const ui::Font>(m_Observed[i].Object), spacing);
            }
        }
    }
}
