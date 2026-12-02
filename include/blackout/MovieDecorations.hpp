#pragma once
#include <cstdint>

struct X86Context;

namespace blackout
{
    // Called with the active retail menu movie at the start of its decoration pass.
    struct MovieDecorations
    {
        void (*Place)(X86Context&, std::uint32_t root);

        void place(X86Context& cpu, std::uint32_t root) const
        {
            Place(cpu, root);
        }
    };

    inline constexpr char MovieDecorationsService[] = "menu.movie.decorations.1";
}
