#pragma once
#include "PromptAtlas.hpp"
#include <blackout/GAllocator.hpp>
#include <string>
#include <vector>

namespace presentation
{
    // A second texture page shares the original font's pen and baseline.
    // Each page uses its own UV tile in the run; the quad emitter binds the page.
    class InlineFont
    {
    public:
        using Font = blackout::GPointer<retail::Font>;
        using Text = blackout::GPointer<const char16_t>;

        struct Run
        {
            Font Face;
            Text String;
            std::uint8_t Alignment, Filter;
            std::uint16_t Limit;
        };

        ~InlineFont();
        bool prepare(Font source, std::u16string_view text, bool pickup);
        Font face() const;
        blackout::GPointer<Run> run() const;
        static bool containsArt(std::u16string_view text);
        static int image(const SpriteRect& uv);

    private:
        struct Storage
        {
            retail::Font Face;
            Run Layout;
        };

        blackout::GPointer<Storage> m_Block;
        std::size_t m_Capacity{};
        std::vector<char16_t> m_Codes;
        std::u16string m_Text;
    };
}
