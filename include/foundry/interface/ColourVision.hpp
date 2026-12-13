#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace runner
{
    class Presentation;
}

namespace foundry::interface
{
    // The colours bRunner shows the game's frames in for a player with a colour vision
    // deficiency: Machado's simulation of the deficiency at full severity, then Fidaner's
    // daltonization, which moves the difference the eye loses into channels it still sees.
    class FOUNDRY_API ColourVision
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
        static std::vector<std::string> GetNames();

        // display may be null, where bRunner does not show the frames.
        explicit ColourVision(runner::Presentation* display) noexcept :
            presentation(display)
        {
        }

        Mode GetMode() const noexcept
        {
            return mode;
        }

        void SetMode(std::int32_t modeNumber);

    private:
        static std::optional<std::array<float, 9>> Matrix(Mode mode);

        runner::Presentation* presentation;
        Mode mode = Off;
    };
}
