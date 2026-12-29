#include <foundry/interface/ColourVision.hpp>

#include <foundry/host/Presentation.hpp>

#include <algorithm>

namespace foundry::interface
{
    /// Colour deficiency simulation and compensation coefficients.
    namespace
    {
        /// How each deficiency sees red, green and blue, by rows: Machado, Oliveira and Fernandes (2009) at full
        /// severity.
        constexpr std::array<std::array<float, 9>, 3> Simulations = { {
            { 0.152286f, 1.052583f, -0.204868f, 0.114503f, 0.786281f, 0.099216f, -0.003882f, -0.048116f, 1.051998f },
            { 0.367322f, 0.860646f, -0.227968f, 0.280085f, 0.672501f, 0.047413f, -0.011820f, 0.042940f, 0.968881f },
            { 1.255528f, -0.076749f, -0.178779f, -0.078411f, 0.930809f, 0.147602f, 0.004733f, 0.691367f, 0.303900f },
        } };

        /// Where the lost difference goes: Fidaner's error shifts.
        constexpr std::array<std::array<float, 9>, 3> Shifts = { {
            { 0.f, 0.f, 0.f, .7f, 1.f, 0.f, .7f, 0.f, 1.f },
            { 0.f, 0.f, 0.f, .7f, 1.f, 0.f, .7f, 0.f, 1.f },
            { 1.f, 0.f, .7f, 0.f, 1.f, .7f, 0.f, 0.f, 0.f },
        } };

        /// Combines the simulated colour loss with its redistribution into visible channels.
        ///
        /// @param index Shared zero-based index in Simulations and Shifts.
        /// @return The identity matrix plus the shifted difference, in row order.
        constexpr std::array<float, 9> Daltonize(std::size_t index)
        {
            const std::array<float, 9>& simulation = Simulations[index];
            const std::array<float, 9>& shift = Shifts[index];
            std::array<float, 9> result = {};
            for (std::size_t row = 0; row < 3; ++row)
            {
                for (std::size_t column = 0; column < 3; ++column)
                {
                    float lost = 0.f;
                    for (std::size_t k = 0; k < 3; ++k)
                    {
                        lost += shift[row * 3 + k] * ((k == column ? 1.f : 0.f) - simulation[k * 3 + column]);
                    }
                    result[row * 3 + column] = (row == column ? 1.f : 0.f) + lost;
                }
            }
            return result;
        }

        /// Correction for each enabled mode in menu order.
        constexpr std::array<std::array<float, 9>, 3> Matrices = { Daltonize(0), Daltonize(1), Daltonize(2) };
    }

    std::vector<std::string> ColourVision::GetNames()
    {
        return { "OFF", "PROTANOPIA", "DEUTERANOPIA", "TRITANOPIA" };
    }

    std::optional<std::array<float, 9>> ColourVision::Matrix(Mode mode)
    {
        if (mode <= Off || mode >= ModeCount)
        {
            return std::nullopt;
        }
        return Matrices[static_cast<std::size_t>(mode - Protanopia)];
    }

    void ColourVision::SetMode(std::int32_t modeNumber)
    {
        mode = static_cast<Mode>(std::clamp<std::int32_t>(modeNumber, Off, ModeCount - 1));
        if (presentation)
        {
            presentation->SetColourMatrix(Matrix(mode));
        }
    }
}
