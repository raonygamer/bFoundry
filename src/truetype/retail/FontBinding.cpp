#include "FontBinding.hpp"
#include "truetype/fonts/FontLibrary.hpp"
#include "truetype/reconstruction/FontCache.hpp"
#include <blackout/Context.hpp>
#include <blackout/Padding.hpp>
#include <chrono>
#include <cmath>

namespace retail
{
    namespace
    {
        // US image. The retail font lookup selects these two slots by family name.
        struct Game
        {
            static constexpr std::string_view ImageSHA1 = "c5bfed25449c8212d7a976f15246e87ead57713f";
            static constexpr blackout::GPointer<blackout::GPointer<Game>> Current{ 0x2d45f0 };
            blackout::Padding<0x2107c> BeforeFonts;
            std::array<blackout::GPointer<Font>, 2> Fonts;
        };

        static_assert(offsetof(Game, Fonts) == 0x2107c);

        struct TextureCall
        {
            std::uint32_t ReturnAddress, Stage, Material;
        };

        std::array<blackout::GPointer<Font>, 2> fontObjects(const blackout::ModAPI& api)
        {
            std::array<blackout::GPointer<Font>, 2> objects{};
            blackout::GPointer<Game> game;
            if (api.readGuest(Game::Current.address(), &game, sizeof(game)) && game &&
                game.address() <= UINT32_MAX - sizeof(Game))
                api.readGuest(game.address() + offsetof(Game, Fonts), objects.data(), sizeof(objects));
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
        if (!api.ImageSHA1 || Game::ImageSHA1 != api.ImageSHA1 || !blackout::bindGuestMemory(api))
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
        m_API = &api;
    }

    void FontBinding::viewport(float width, float height)
    {
        // Retail glyphs are authored for a 480-unit stage. Keep a discrete raster density
        // across small resizes and enough coverage for the larger menu headings.
        const float ratio = std::max(width / 640.f, height / 480.f);
        const unsigned density = ratio > 4 ? 8 : ratio > 2 ? 4
                                                           : 2;
        m_Scale.store(density, std::memory_order_relaxed);
    }

    void FontBinding::bind(X86Context* cpu, std::uint8_t* base)
    {
        auto& self = instance();
        auto& call = *reinterpret_cast<TextureCall*>(base + cpu->esp);
        const auto original = call.Material;
        if (original && self.m_UsingReconstruction.load(std::memory_order_acquire))
            for (auto& slot : self.m_Slots)
            {
                if (slot.Original.load(std::memory_order_acquire) != original)
                    continue;
                std::lock_guard lock(self.m_BindLock);
                if (self.m_UsingReconstruction.load(std::memory_order_relaxed) && slot.Original.load() == original)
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
        const auto scale = m_Scale.load(std::memory_order_relaxed);
        if (!scale)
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
                m_Faces[i].reset();
                library.setRetail(i, {});
                if (current[i].Material)
                    if (auto source = FontSource::capture(*m_API, headers[i], textures[i], **m_Memory))
                        m_Sources[i] = std::make_shared<FontSource>(std::move(*source));
            }
            m_Observed = current;
        }
        const bool enabled = reconstructionEnabled();
        if (enabled != m_UsingReconstruction.load(std::memory_order_relaxed))
        {
            std::lock_guard lock(m_BindLock);
            for (unsigned i = 0; i < m_Active.size(); ++i)
                if (m_Active[i])
                    m_Active[i]->setSpacing(*m_API, headers[i], enabled);
            m_UsingReconstruction.store(enabled, std::memory_order_release);
        }
        if (m_Work.valid())
        {
            if (m_Work.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            auto result = m_Work.get();
            if (m_Requested == current)
            {
                m_Faces = std::move(result.Fonts);
                for (unsigned i = 0; i < m_Faces.size(); ++i) library.setRetail(i, m_Faces[i]);
                if (m_RequestedScale == scale)
                {
                    std::lock_guard lock(m_BindLock);
                    for (unsigned i = 0; i < m_Active.size(); ++i)
                    {
                        auto& atlas = result.Atlases[i];
                        if (!atlas)
                            continue;
                        if (m_Active[i])
                            m_Active[i]->setSpacing(*m_API, headers[i], false);
                        atlas->setSpacing(*m_API, headers[i], enabled);
                        m_Slots[i].Replacement.store(atlas->publish(), std::memory_order_release);
                        m_Slots[i].Original.store(current[i].Material, std::memory_order_release);
                        atlas.swap(m_Active[i]);
                    }
                    if (m_Active[0] || m_Active[1])
                        m_API->log("Reconstructed retail font materials ready.");
                }
            }
        }
        if (m_Requested == current && m_RequestedScale == scale)
            return;
        m_Requested = current;
        m_RequestedScale = scale;
        if (!m_Sources[0] && !m_Sources[1])
            return;
        m_Work = std::async(std::launch::async, [sources = m_Sources, faces = m_Faces, memory = &**m_Memory, engine = &library.engine(), scale]
        {
            Preparation result{ faces, {} };
            for (unsigned i = 0; i < sources.size(); ++i)
            {
                if (!sources[i])
                    continue;
                try
                {
                    if (!result.Fonts[i])
                        result.Fonts[i] = fonts::FontCache::reconstruct(*engine, *sources[i], i == 0 ? "Blackout Retail Big" : "Blackout Retail Small");
                    if (result.Fonts[i])
                        result.Atlases[i] = FontAtlas::create(*memory, *sources[i], *result.Fonts[i], *engine->factory(), scale);
                }
                catch (...)
                {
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
        m_Faces = {};
        m_Sources = {};
        m_Requested = m_Observed = {};
        m_RequestedScale = 0;
        m_Memory.reset();
        m_API = nullptr;
    }
}
