#include "FontBinding.hpp"
#include "truetype/fonts/FontLibrary.hpp"
#include "truetype/reconstruction/ScalableFont.hpp"
#include <blackout/Context.hpp>
#include <chrono>
#include <cmath>

namespace retail
{
    namespace
    {
        struct TextureCall
        {
            std::uint32_t ReturnAddress, Stage, Material;
        };

        std::array<blackout::GPointer<Font>, 2> fontObjects(const blackout::ModAPI& api)
        {
            std::array<blackout::GPointer<Font>, 2> objects{};
            blackout::GPointer<GameFonts> game;
            if (api.readGuest(GameFonts::Current.address(), &game, sizeof(game)) && game &&
                game.address() <= UINT32_MAX - sizeof(GameFonts))
                api.readGuest(game.address() + offsetof(GameFonts, Fonts), objects.data(), sizeof(objects));
            return objects;
        }
    }

    FontBinding& FontBinding::instance()
    {
        static FontBinding s_Binding;
        return s_Binding;
    }

    void FontBinding::start(const blackout::ModAPI& api)
    {
        if (!api.ImageSHA1 || GameFonts::ImageSHA1 != api.ImageSHA1 || !blackout::bindGuestMemory(api))
            return;
        auto symbol = api.findSymbol("GraphicsDevice::setTexture");
        if (!symbol || !symbol->IsFunction)
        {
            api.log("Retail bitmap fonts retained: the texture binding symbol is unavailable.");
            return;
        }
        m_Memory = std::make_unique<blackout::ServiceRef<blackout::GuestGraphicsMemory>>(api, blackout::GuestGraphicsMemoryService);
        if (!*m_Memory || !api.registerHook(symbol->GuestAddress, bind, &m_Original))
        {
            api.log("Retail bitmap fonts retained: the texture binding could not be installed.");
            m_Memory.reset();
            return;
        }
        m_Materials = std::make_unique<blackout::ServiceRef<blackout::GuestMaterial>>(api, blackout::GuestMaterialService);
        m_Parameters = std::make_unique<blackout::ServiceRef<blackout::GuestMaterialParameters>>(api, blackout::GuestMaterialParametersService);
        m_API = &api;
    }

    void FontBinding::bind(X86Context* cpu, std::uint8_t* base)
    {
        auto& self = instance();
        auto& call = *reinterpret_cast<TextureCall*>(base + cpu->esp);
        const auto original = call.Material;
        if (original && self.m_UsingScalableFonts.load(std::memory_order_acquire))
            for (auto& slot : self.m_Slots)
            {
                if (slot.Original.load(std::memory_order_acquire) != original)
                    continue;
                std::lock_guard lock(self.m_BindLock);
                if (self.m_UsingScalableFonts.load(std::memory_order_relaxed) && slot.Original.load() == original)
                    if (auto replacement = slot.Replacement.load())
                    {
                        call.Material = replacement;
                        self.m_Original(cpu, base);
                        call.Material = original;
                        return;
                    }
                break;
            }
        self.m_Original(cpu, base);
    }

    void FontBinding::tick()
    {
        if (!m_API)
            return;
        const auto objects = fontObjects(*m_API);
        Sources current{};
        std::array<Font, 2> headers{};
        std::array<Texture, 2> textures{};
        for (unsigned i = 0; i < current.size(); ++i)
        {
            auto& f = headers[i];
            auto& t = textures[i];
            if (objects[i] && m_API->readGuest(objects[i].address(), &f, sizeof(f)) && f.Material && m_API->readGuest(f.Material.address(), &t, sizeof(t)))
                current[i] = { objects[i].address(), f.Material.address(), t.Data, t.Format, f.Last.address() };
        }
        auto& library = fonts::FontLibrary::instance();
        if (current != m_Observed)
        {
            Pair retired;
            for (unsigned i = 0; i < current.size(); ++i)
            {
                if (current[i] == m_Observed[i])
                    continue;
                {
                    std::lock_guard lock(m_BindLock);
                    m_Slots[i].Original.store(0, std::memory_order_release);
                    m_Slots[i].Replacement.store(0, std::memory_order_release);
                    if (m_Active[i] && current[i].Object == m_Observed[i].Object)
                        m_Active[i]->setSpacing(*m_API, headers[i], false);
                    retired[i] = std::move(m_Active[i]);
                }
                m_Sources[i].reset();
                library.setRetail(i, {});
                if (current[i].Material)
                    if (auto source = FontSource::capture(*m_API, headers[i], textures[i], **m_Memory))
                        m_Sources[i] = std::make_shared<FontSource>(std::move(*source));
            }
            m_Observed = current;
        }
        const bool enabled = scalableEnabled();
        const bool spacing = enabled && m_GlyphSpacing.load(std::memory_order_relaxed);
        const int aa = m_AAStrength.load(std::memory_order_relaxed);
        const auto applyAA = [&](const FontAtlas& atlas)
        {
            if (adjustableAA())
                (*m_Parameters)->set(atlas.address(), { aa * .01f - 1.f });
        };
        if (enabled != m_UsingScalableFonts.load(std::memory_order_relaxed) || spacing != m_AppliedSpacing || aa != m_AppliedAA)
        {
            std::lock_guard lock(m_BindLock);
            for (unsigned i = 0; i < m_Active.size(); ++i)
                if (m_Active[i])
                {
                    if (spacing != m_AppliedSpacing)
                        m_Active[i]->setSpacing(*m_API, headers[i], spacing);
                    if (aa != m_AppliedAA)
                        applyAA(*m_Active[i]);
                }
            m_AppliedSpacing = spacing;
            m_AppliedAA = aa;
            m_UsingScalableFonts.store(enabled, std::memory_order_release);
        }
        if (m_Work.valid())
        {
            if (m_Work.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            auto result = m_Work.get();
            bool installed = false;
            for (unsigned i = 0; i < result.size(); ++i)
            {
                auto& prepared = result[i];
                if (!prepared.Source || prepared.Source != m_Sources[i])
                    continue;
                library.setRetail(i, prepared.Face);
                std::lock_guard lock(m_BindLock);
                if (m_Active[i])
                    m_Active[i]->setSpacing(*m_API, headers[i], false);
                const auto& atlas = prepared.Atlas;
                if (atlas)
                {
                    atlas->setSpacing(*m_API, headers[i], spacing);
                    applyAA(*atlas);
                    installed = true;
                }
                m_Slots[i].Replacement.store(atlas ? atlas->address() : 0, std::memory_order_release);
                m_Slots[i].Original.store(atlas ? current[i].Material : 0, std::memory_order_release);
                prepared.Atlas.swap(m_Active[i]);
            }
            if (installed)
                m_API->log("Reconstructed retail font materials ready.");
        }
        if (enabled && m_Requested != current)
            prepare();
    }

    void FontBinding::prepare()
    {
        m_Requested = m_Observed;
        auto sources = m_Sources;
        for (unsigned i = 0; i < sources.size(); ++i)
            if (m_Active[i])
                sources[i].reset();
        if ((!sources[0] && !sources[1]) || !*m_Materials)
            return;
        m_Work = std::async(std::launch::async, [sources = std::move(sources), memory = &**m_Memory, materials = &**m_Materials, engine = &fonts::FontLibrary::instance().engine()]
        {
            PreparedFonts result;
            for (unsigned i = 0; i < sources.size(); ++i)
            {
                if (!sources[i])
                    continue;
                auto& item = result[i];
                item.Source = sources[i];
                try
                {
                    auto bytes = fonts::ScalableFont::build(*item.Source, i == 0 ? "Blackout Retail Big" : "Blackout Retail Small");
                    if (!bytes.empty())
                        item.Face = engine->fromMemory(bytes.data(), bytes.size(), 0);
                    if (item.Face)
                        item.Atlas = FontAtlas::create(*memory, *materials, *item.Source, *item.Face);
                }
                catch (const std::bad_alloc&)
                {
                    // The original game material remains usable for this font.
                }
            }
            return result;
        });
    }

    void FontBinding::stop()
    {
        const auto objects = m_API ? fontObjects(*m_API) : std::array<blackout::GPointer<Font>, 2>{};
        {
            std::lock_guard lock(m_BindLock);
            for (unsigned i = 0; i < m_Slots.size(); ++i)
            {
                Font font{};
                if (m_Active[i] && objects[i] && objects[i].address() == m_Observed[i].Object && m_API->readGuest(objects[i].address(), &font, sizeof(font)))
                    m_Active[i]->setSpacing(*m_API, font, false);
                auto& slot = m_Slots[i];
                slot.Original.store(0);
                slot.Replacement.store(0);
            }
        }
        if (m_Work.valid())
            m_Work.wait();
        m_Work = {};
        m_Active = {};
        m_Sources = {};
        m_Requested = m_Observed = {};
        m_Memory.reset();
        m_Parameters.reset();
        m_Materials.reset();
        m_UsingScalableFonts.store(false, std::memory_order_release);
        m_AppliedSpacing = false;
        m_AppliedAA = 100;
        m_API = nullptr;
    }
}
