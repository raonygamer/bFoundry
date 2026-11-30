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

    bool getTransform(std::uint32_t clip, ClipTransform* output) const {
        return GetTransform(clip, output);
    }
    bool getVisibility(std::uint32_t clip, bool* visible) const {
        return GetVisibility(clip, visible);
    }
    bool setPosition(std::uint32_t clip, float x, float y) const {
        return SetPosition(clip, x, y);
    }
    bool setVisibility(std::uint32_t clip, bool visible) const {
        return SetVisibility(clip, visible);
    }
    std::uint32_t findChildAtDepth(std::uint32_t parent, int depth) const {
        return FindChildAtDepth(parent, depth);
    }
};
inline constexpr char NativeUIService[] = "blackout-ui.flash.1";
}
