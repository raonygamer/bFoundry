#pragma once

#include <foundry/Export.hpp>

#include <cstdint>

namespace foundry
{
    class HookGroup;
}

namespace foundry::cinematics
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
    FOUNDRY_API bool fitFilms(HookGroup& hooks);

    // The scale from the next film frame on. Thread-safe.
    FOUNDRY_API void setFilmScale(FilmScale scale) noexcept;
    FOUNDRY_API FilmScale filmScale() noexcept;
}
