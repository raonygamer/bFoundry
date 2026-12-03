#include "HighlightExpansion.hpp"
#include <blackout/HDRGrading.hpp>

namespace display
{
    bool HighlightExpansion::publish(const blackout::ModAPI& api)
    {
        // Inverse Reinhard on luminance keeps hues. Brighter colours gain more, and white reaches the peak.
        static constexpr blackout::HDRGrading s_Grading{ R"(
float3 gradeScene(float3 colour, float headroom) {
    const float3 luminance = float3(0.2126, 0.7152, 0.0722);
    return colour / (1 - dot(colour, luminance) * (1 - 1 / headroom));
}
)" };
        return api.publishService(blackout::HDRGradingService, &s_Grading);
    }
}
