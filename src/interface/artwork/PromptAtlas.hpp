#pragma once
#include "ArtworkIndex.hpp"
#include "core/game/GameFonts.hpp"
#include <array>
#include <blackout/GuestGraphicsMemory.hpp>
#include <blackout/MovieSprites.hpp>
#include <blackout/ServiceRef.hpp>
#include <optional>

namespace presentation
{
    struct SpriteRect
    {
        float Left, Top, Right, Bottom;
    };

    class PromptAtlas
    {
    public:
        static constexpr unsigned Grid = 16, Cell = 64, Side = Grid * Cell;
        static constexpr char16_t First = 0xe000;
        static constexpr unsigned Count = std::size(ArtworkEntries);
        static_assert(Count <= Grid * Grid);

        static PromptAtlas& instance();
        static const blackout::SpriteAtlas& names();
        static const blackout::SpriteFont& font();
        bool start(const blackout::ModAPI& api);
        void stop();
        blackout::GPointer<retail::Texture> texture() const;
        const SpriteRect& ink(unsigned index) const;

    private:
        std::optional<blackout::ServiceRef<blackout::GuestGraphicsMemory>> m_Memory;
        blackout::GPointer<retail::Texture> m_Texture;
        std::array<SpriteRect, Count> m_Ink{};
    };
}
