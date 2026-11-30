#pragma once
#include <cstdint>

namespace blackout {
struct ClipTransform {
    float A, B, C, D, X, Y;
};
struct NativeUI {
    bool (*GetTransform)(std::uint32_t clip, ClipTransform* output);
    bool (*GetVisibility)(std::uint32_t clip, bool* visible);
    bool (*SetPosition)(std::uint32_t clip, float x, float y);
    bool (*SetVisibility)(std::uint32_t clip, bool visible);
    std::uint32_t (*FindChildAtDepth)(std::uint32_t parent, int depth);
};
inline constexpr char NativeUIService[] = "blackout-ui.flash.1";
}
