#include "ColourFilter.hpp"
#include "interface/settings/InterfaceSettings.hpp"
#include <array>
#include <blackout/PresentationServices.hpp>

namespace
{
    // Colour blind modes: Machado 2009 simulation at full severity, then Fidaner's daltonize, which moves the difference
    // the eye loses into channels it still sees. Rows of protanopia, deuteranopia, tritanopia.
    constexpr float s_ColourBlindSimulate[3][9] = {
        { 0.152286f, 1.052583f, -0.204868f, 0.114503f, 0.786281f, 0.099216f, -0.003882f, -0.048116f, 1.051998f },
        { 0.367322f, 0.860646f, -0.227968f, 0.280085f, 0.672501f, 0.047413f, -0.011820f, 0.042940f, 0.968881f },
        { 1.255528f, -0.076749f, -0.178779f, -0.078411f, 0.930809f, 0.147602f, 0.004733f, 0.691367f, 0.303900f },
    };
    constexpr float s_ColourBlindShift[3][9] = {
        { 0, 0, 0, 0.7f, 1, 0, 0.7f, 0, 1 },
        { 0, 0, 0, 0.7f, 1, 0, 0.7f, 0, 1 },
        { 1, 0, 0.7f, 0, 1, 0.7f, 0, 0, 0 },
    };

    // mode 1 to 3: identity + shift * (identity - simulate)
    constexpr std::array<float, 9> colourBlindMatrix(uint32_t mode)
    {
        const float* sim = s_ColourBlindSimulate[mode - 1];
        const float* shift = s_ColourBlindShift[mode - 1];
        std::array<float, 9> m{};
        for (int r = 0; r < 3; r++)
        {
            for (int c = 0; c < 3; c++)
            {
                float lost = 0;
                for (int k = 0; k < 3; k++) lost += shift[r * 3 + k] * (float(k == c) - sim[k * 3 + c]);
                m[r * 3 + c] = float(r == c) + lost;
            }
        }
        return m;
    }

}

bool presentation::ColourFilter::publish(const blackout::ModAPI& api)
{
    static constexpr std::array s_Matrices{ colourBlindMatrix(1), colourBlindMatrix(2), colourBlindMatrix(3) };
    static constexpr mods::ColourFilter s_Filter{ []() -> const float*
    {
        auto mode = InterfaceSettings::colourBlind();
        return mode ? s_Matrices[mode - 1].data() : nullptr;
    } };
    return api.publishService("display.colour-matrix.1", &s_Filter);
}
