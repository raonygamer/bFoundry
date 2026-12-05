#pragma once

#include <blackout/Export.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace brunner
{
    class Presentation;
}

namespace blackout::interface
{
    // The colours bRunner shows the game's frames in for a player with a colour vision
    // deficiency: Machado's simulation of the deficiency at full severity, then Fidaner's
    // daltonization, which moves the difference the eye loses into channels it still sees.
    class BLACKOUT_API ColourVision
    {
    public:
        enum Mode : std::int32_t
        {
            Off,
            Protanopia,
            Deuteranopia,
            Tritanopia,
            ModeCount
        };

        // The modes' names, in the menus' capitals, in their order.
        static std::vector<std::string> names();

        // presentation may be null, where bRunner does not show the frames.
        explicit ColourVision(brunner::Presentation* presentation) noexcept :
            m_Presentation(presentation)
        {
        }

        Mode mode() const noexcept
        {
            return m_Mode;
        }

        void setMode(std::int32_t mode);

    private:
        static std::optional<std::array<float, 9>> matrix(Mode mode);

        brunner::Presentation* m_Presentation;
        Mode m_Mode = Off;
    };
}
