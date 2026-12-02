#pragma once
#include "FontAtlas.hpp"
#include <atomic>
#include <blackout/ServiceRef.hpp>
#include <filesystem>
#include <future>
#include <mutex>

namespace retail
{
    class FontBinding
    {
    public:
        static FontBinding& instance();
        void start(const blackout::ModAPI& api);

        bool available() const
        {
            return m_API && m_Materials && *m_Materials;
        }

        bool scalableEnabled() const
        {
            return m_ScalableFonts.load(std::memory_order_relaxed);
        }

        void setScalableFonts(bool enabled)
        {
            m_ScalableFonts.store(enabled, std::memory_order_relaxed);
        }

        bool adjustableAA() const
        {
            return available() && m_Parameters && *m_Parameters;
        }

        void setAAStrength(int percent)
        {
            m_AAStrength.store(percent, std::memory_order_relaxed);
        }

        void setSharpnessStrength(int percent)
        {
            m_SharpnessStrength.store(percent, std::memory_order_relaxed);
        }

        void setGlyphSpacing(bool enabled)
        {
            m_GlyphSpacing.store(enabled, std::memory_order_relaxed);
        }

        void tick();
        void stop();

    private:
        struct Slot
        {
            std::atomic<std::uint32_t> Original{}, Replacement{};
        };

        using Pair = std::array<std::unique_ptr<FontAtlas>, 2>;

        struct SourceID
        {
            std::uint32_t Object{}, Material{}, Pixels{}, Format{}, Glyphs{};
            bool operator==(const SourceID&) const = default;
        };

        using Sources = std::array<SourceID, 2>;
        static void bind(X86Context* cpu, std::uint8_t* base);
        static void flush(X86Context* cpu, std::uint8_t* base);
        blackout::GuestFunction m_OriginalFlush{};
        std::atomic<std::uint32_t> m_BoundFont{};
        const blackout::ModAPI* m_API{};
        std::unique_ptr<blackout::ServiceRef<blackout::GuestGraphicsMemory>> m_Memory;
        std::array<Slot, 2> m_Slots;
        std::unique_ptr<blackout::ServiceRef<blackout::GuestMaterial>> m_Materials;
        std::unique_ptr<blackout::ServiceRef<blackout::GuestMaterialParameters>> m_Parameters;
        std::atomic<int> m_AAStrength{ 100 }, m_SharpnessStrength{ 100 };
        std::atomic<bool> m_GlyphSpacing{ true }, m_ScalableFonts{ true };
        int m_AppliedAA{ 100 }, m_AppliedSharpness{ 100 };
        bool m_AppliedSpacing{};
        Sources m_Observed{};
        std::filesystem::path m_FontDirectory;

        struct PreparedFont
        {
            std::shared_ptr<const FontSource> Source;
            std::shared_ptr<fonts::FontFace> Face;
            std::unique_ptr<FontAtlas> Atlas;
        };

        using PreparedFonts = std::array<PreparedFont, 2>;
        void prepare();

        struct CachedFace
        {
            std::shared_ptr<const fonts::BitmapFace> Source;
            std::shared_ptr<fonts::FontFace> Face;
        };

        // Only the preparation worker accesses these entries until shutdown joins it.
        std::array<CachedFace, 2> m_Faces;
        std::array<std::shared_ptr<FontSource>, 2> m_Sources, m_Requested;
        std::future<PreparedFonts> m_Work;
        Pair m_Active;
        std::mutex m_BindLock;
        std::atomic<bool> m_UsingScalableFonts{};
        blackout::GuestFunction m_Original{};
    };
}
