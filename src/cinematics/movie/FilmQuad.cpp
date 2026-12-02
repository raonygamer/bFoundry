#include "FilmQuad.hpp"
#include "cinematics/settings/SettingsMenu.hpp"
#include "display/RetailDisplay.hpp"
#include <algorithm>
#include <blackout/Context.hpp>
#include <blackout/RetailFilmDefinition.hpp>
#include <blackout/RetailGameState.hpp>
#include <numeric>

namespace cinematics
{
    namespace
    {
        // The retail movie draw builds one destination rectangle in its own stack frame.
        struct MovieBatch
        {
            static constexpr std::uint32_t Submit = 0x121A9B;
            blackout::Padding<0x50> BeforeDestination;
            float Left, Top, Right, Bottom;
        };

        static_assert(offsetof(MovieBatch, Left) == 0x50 && offsetof(MovieBatch, Bottom) == 0x5C);
        blackout::GuestFunction s_Submit{};

        void scale(float& first, float& last, float factor)
        {
            const float middle = std::midpoint(first, last);
            first = middle + (first - middle) * factor;
            last = middle + (last - middle) * factor;
        }

        void submit(X86Context* cpu, std::uint8_t* base)
        {
            const float aspect = display::RetailDisplay::aspect();
            if (aspect > 1.34f)
            {
                const auto game = *retail::Game::Current;
                const auto film = game ? game->Frontend.FilmIndex : retail::FilmDefinition::Count;
                float x = (4.f / 3.f) / aspect, y = 1.f;
                if (retail::FilmDefinition::background(retail::FilmDefinition::Table.resolve(), film))
                    x = std::min(1.f, (16.f / 9.f) / aspect);
                else if (film != retail::FilmDefinition::Logo)
                    x = SettingsMenu::frameScale(x, y);
                auto& quad = *blackout::GPointer<MovieBatch>(cpu->esp);
                if (x != 1.f)
                    scale(quad.Left, quad.Right, x);
                if (y != 1.f)
                    scale(quad.Top, quad.Bottom, y);
            }
            s_Submit(cpu, base);
        }
    }

    bool FilmQuad::start(const blackout::ModAPI& api)
    {
        return api.registerHook(MovieBatch::Submit, submit, &s_Submit);
    }
}
