#pragma once
#include <blackout/MenuFrame.hpp>

namespace blackout
{
    // The guest has sampled the pad and is about to run the movie's input script.
    // Movie objects and their member tables are borrowed for this call.
    struct MovieInputFrame
    {
        const MenuFrame& Frame;
        std::uint32_t (*Members)(X86Context&, std::uint32_t);
        std::uint32_t (*Find)(std::uint32_t, const char*);

        std::uint32_t Frontend;

        std::uint32_t members(std::uint32_t object) const
        {
            return Members(Frame.CPU, object);
        }

        std::uint32_t find(std::uint32_t table, const char* name) const
        {
            return Find(table, name);
        }
    };

    struct MovieInputPass
    {
        void (*Tick)(const MovieInputFrame&);

        void tick(const MovieInputFrame& frame) const
        {
            Tick(frame);
        }
    };

    inline constexpr char MovieInputPassService[] = "menu.movie.input.2";
}
