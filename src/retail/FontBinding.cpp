#include "FontBinding.hpp"
#include "fonts/FontLibrary.hpp"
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
        if (original)
            for (auto& slot : self.m_Slots)
            {
                if (slot.Original.load(std::memory_order_acquire) != original)
                    continue;
                std::lock_guard lock(self.m_BindLock);
                if (slot.Original.load() == original)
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
        auto game = *Game::Current;
        const auto scale = m_Scale.load(std::memory_order_relaxed);
        if (!scale)
            return;
        Sources current{};
        for (unsigned i = 0; game && i < current.size(); ++i)
        {
            const auto font = game->Fonts[i];
            if (font && font->Material)
                current[i] = { font.address(), font->Material.address(), font->Material->Data, font->Material->Format, font->Last.address() };
        }
        // The title can recycle a material address while a density change is being rasterized.
        if (current != m_Observed)
        {
            Pair retired;
            std::lock_guard lock(m_BindLock);
            for (unsigned i = 0; i < current.size(); ++i)
                if (m_Active[i] && current[i] != m_Observed[i])
                {
                    m_Slots[i].Original.store(0, std::memory_order_release);
                    m_Active[i]->restore(game && current[i].Object == m_Observed[i].Object ? game->Fonts[i].resolve() : nullptr);
                    retired[i] = std::move(m_Active[i]);
                }
            m_Observed = current;
        }
        if (m_Work.valid())
        {
            if (m_Work.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            auto result = m_Work.get();
            if (m_Requested == current && m_RequestedScale == scale)
            {
                {
                    std::lock_guard lock(m_BindLock);
                    result.swap(m_Active);
                    for (unsigned i = 0; i < 2; ++i)
                    {
                        auto& active = m_Active[i];
                        if (result[i])
                            result[i]->restore(game->Fonts[i].resolve());
                        m_Slots[i].Replacement.store(active ? active->publish(*game->Fonts[i]) : 0, std::memory_order_release);
                        m_Slots[i].Original.store(active ? current[i].Material : 0, std::memory_order_release);
                    }
                }
                if (m_Active[0] || m_Active[1])
                    m_API->log("Retail font materials ready.");
            }
        }

        if (m_Requested == current && m_RequestedScale == scale)
            return;
        m_Requested = current;
        m_RequestedScale = scale;
        std::array<std::optional<FontSource>, 2> sources;
        auto& library = fonts::FontLibrary::instance();
        std::array faces{ library.face(library.find(blackout::BigFont)), library.face(library.find(blackout::SmallFont)) };
        for (unsigned i = 0; i < 2; ++i)
        {
            if (current[i].Material && faces[i])
                sources[i] = FontSource::capture(*game->Fonts[i], **m_Memory);
        }
        if (!sources[0] && !sources[1])
            return;
        m_Work = std::async(std::launch::async, [sources = std::move(sources), faces = std::move(faces), memory = &**m_Memory, factory = fonts::ComPtr<IDWriteFactory5>(library.engine().factory()), scale]
        {
            Pair result;
            for (unsigned i = 0; i < 2; ++i)
                if (sources[i])
                    result[i] = FontAtlas::create(*memory, *sources[i], *faces[i], *factory.Get(), scale);
            return result;
        });
    }
    void FontBinding::stop()
    {
        auto game = m_API ? *Game::Current : blackout::GPointer<Game>{};
        m_API = nullptr;
        {
            std::lock_guard lock(m_BindLock);
            for (unsigned i = 0; i < m_Slots.size(); ++i)
            {
                if (m_Active[i] && game && game->Fonts[i].address() == m_Observed[i].Object)
                    m_Active[i]->restore(game->Fonts[i].resolve());
                auto& slot = m_Slots[i];
                slot.Original.store(0);
                slot.Replacement.store(0);
            }
        }
        if (m_Work.valid())
            m_Work.wait();
        m_Work = {};
        m_Active = {};
        m_Requested = m_Observed = {};
        m_RequestedScale = 0;
        m_Memory.reset();
    }
}
