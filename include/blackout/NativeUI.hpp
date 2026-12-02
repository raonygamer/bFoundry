#pragma once
#include <cstdint>

namespace blackout
{
    struct ClipTransform
    {
        float A, B, C, D, X, Y;
    };

    // Clip names and transforms are borrowed during a visit on the native display-list thread.
    using ClipVisitor = bool (*)(void*, std::uint32_t clip, const char* name, const ClipTransform& transform);

    struct NativeUI
    {
        bool (*GetTransform)(std::uint32_t clip, ClipTransform* output);
        bool (*GetVisibility)(std::uint32_t clip, bool* visible);
        bool (*SetPosition)(std::uint32_t clip, float x, float y);
        bool (*SetVisibility)(std::uint32_t clip, bool visible);
        std::uint32_t (*FindChildAtDepth)(std::uint32_t parent, int depth);
        std::uint32_t (*FindChild)(std::uint32_t parent, const char* name);
        void (*VisitChildren)(std::uint32_t parent, void* context, ClipVisitor visitor);

        bool getTransform(std::uint32_t clip, ClipTransform* output) const
        {
            return GetTransform(clip, output);
        }

        bool getVisibility(std::uint32_t clip, bool* visible) const
        {
            return GetVisibility(clip, visible);
        }

        bool setPosition(std::uint32_t clip, float x, float y) const
        {
            return SetPosition(clip, x, y);
        }

        bool setVisibility(std::uint32_t clip, bool visible) const
        {
            return SetVisibility(clip, visible);
        }

        std::uint32_t findChildAtDepth(std::uint32_t parent, int depth) const
        {
            return FindChildAtDepth(parent, depth);
        }

        void visitChildren(std::uint32_t parent, void* context, ClipVisitor visitor) const
        {
            VisitChildren(parent, context, visitor);
        }

        std::uint32_t findChild(std::uint32_t parent, const char* name) const
        {
            return FindChild(parent, name);
        }
    };

    inline constexpr char NativeUIService[] = "blackout-ui.flash.1";
}
