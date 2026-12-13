#pragma once

#include <foundry/Export.hpp>

#include <cstdint>

namespace foundry
{
    class HookGroup;
}

/// Movie framing and startup playback options.
namespace foundry::cinematics
{
    /// How the films fill a widescreen TV's frame, by the settings' fmv_scale.
    enum class FilmScale : std::int32_t
    {
        /// The frame's width, cropped above and below.
        Fill,
        /// 4:3, between bars.
        Narrow
    };

    /// Fits films to widescreen displays, keeping logos at 4:3 and menu backgrounds up to 16:9. Other films
    /// follow the selected scale.
    ///
    /// @param hooks Owner of the frame submission hook.
    /// @return False if the game lacks the expected submission code, leaving the draw unchanged.
    /// @note SubmitFilm identifies the draw after BLACK prepares the destination rectangle on the stack.
    FOUNDRY_API bool FitFilms(HookGroup& hooks);

    /// Selects the fit from the next film frame onward.
    ///
    /// @param scale Treatment of ordinary films on a widescreen display.
    /// @note Safe to change while the title runs.
    FOUNDRY_API void SetFilmScale(FilmScale scale) noexcept;
    /// Reads the current widescreen policy.
    ///
    /// @return Selected scale for films other than logos and menu backgrounds.
    FOUNDRY_API FilmScale GetFilmScale() noexcept;
}
