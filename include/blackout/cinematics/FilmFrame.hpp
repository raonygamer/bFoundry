#pragma once

#include <blackout/Export.hpp>

#include <cstdint>

namespace blackout
{
    class HookGroup;
}

namespace blackout::cinematics
{
    // How the films fill a widescreen TV's frame, by the settings' fmv_scale.
    enum class FilmScale : std::int32_t
    {
        // The frame's width, cropped above and below.
        Fill,
        // 4:3, between bars.
        Narrow
    };

    // On a widescreen TV, fits the films to the frame: the publishers' logos at 4:3, the
    // menus' backgrounds up to 16:9, and the rest as the scale set. Places its hook where
    // the game's code is as it expects; false where it is not.
    BLACKOUT_API bool fitFilms(HookGroup& hooks);

    // The scale from the next film frame on. Thread-safe.
    BLACKOUT_API void setFilmScale(FilmScale scale) noexcept;
    BLACKOUT_API FilmScale filmScale() noexcept;
}
