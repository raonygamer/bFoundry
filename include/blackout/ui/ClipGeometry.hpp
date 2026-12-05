#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>

#include <blackout/GFunction.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/GSymbol.hpp>

#include <optional>

namespace blackout::ui
{
    // Where the menus' clips are, as Apt measures them: the stage is the menus' movie's
    // space, 640 by 480, whose sides the display widens by stageInset() each. On the
    // title's thread, from the front end's update or its drawing.
    class BLACKOUT_API ClipGeometry
    {
    public:
        explicit ClipGeometry(const GSymbolTable& symbols);
        ClipGeometry(const ClipGeometry&) = delete;
        ClipGeometry& operator=(const ClipGeometry&) = delete;
        ~ClipGeometry();

        // How far past each side of the stage the display shows: 0 at 4:3.
        static float stageInset() noexcept;

        // clip's extent in its parent's space, as drawn, or invalid bounds.
        apt::Bounds parentBounds(GPointer<apt::CIH> clip);
        // clip's extent in its own space.
        apt::Bounds localBounds(GPointer<apt::CIH> clip);
        // clip's extent on the stage, where it and its parents are shown; with ignoreSelf,
        // whether it is shown itself is not asked.
        std::optional<apt::Bounds> stageBounds(GPointer<apt::CIH> clip, bool ignoreSelf = false);

        // The matrix from clip's parent's space to the stage.
        static apt::Matrix parentTransform(GPointer<const apt::CIH> clip) noexcept;
        // bounds through matrix's linear part, without its translation.
        static apt::Bounds transform(const apt::Bounds& bounds, const apt::Matrix& matrix) noexcept;

    private:
        // void (), the bounds' destination in EAX and the clip in ECX.
        using MeasureBounds = void();

        GFunction<MeasureBounds> m_Measure;
        GPointer<apt::Bounds> m_Result;
    };
}
