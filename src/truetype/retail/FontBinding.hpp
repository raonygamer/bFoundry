#pragma once
#include "FontAtlas.hpp"
#include <atomic>
#include <blackout/ServiceRef.hpp>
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
            return m_API != nullptr;
        }

        bool reconstructionEnabled() const
        {
            return m_Reconstruction.load(std::memory_order_relaxed);
        }

        void setReconstruction(bool enabled)
        {
            m_Reconstruction.store(enabled, std::memory_order_relaxed);
        }

        void viewport(float outputWidth, float outputHeight);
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
        const blackout::ModAPI* m_API{};
        std::unique_ptr<blackout::ServiceRef<blackout::GuestGraphicsMemory>> m_Memory;
        std::array<Slot, 2> m_Slots;
        std::atomic<unsigned> m_Scale{};
        std::atomic<bool> m_Reconstruction{ true };
        Sources m_Requested{}, m_Observed{};
        unsigned m_RequestedScale{};
        using Faces = std::array<std::shared_ptr<fonts::FontFace>, 2>;

        struct Preparation
        {
            Faces Fonts;
            Pair Atlases;
        };

        std::array<std::shared_ptr<const FontSource>, 2> m_Sources;
        Faces m_Faces;
        std::future<Preparation> m_Work;
        Pair m_Active;
        std::mutex m_BindLock;
        std::atomic<bool> m_UsingReconstruction{};
        blackout::GuestFunction m_Original{};
    };
}
