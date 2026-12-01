#pragma once
#include <blackout/Core.hpp>
#include <blackout/NativeUI.hpp>

namespace ui
{
    class FlashService
    {
    public:
        static FlashService& instance();
        bool publish(const blackout::ModAPI& api);
        void release();

    private:
        template <class T>
        bool readField(std::uint32_t address, std::uint32_t offset, T& out) const;
        template <class T>
        bool writeField(std::uint32_t clip, std::uint32_t offset, const T& value) const;
        unsigned clipType(std::uint32_t clip) const;
        bool getTransform(std::uint32_t clip, blackout::ClipTransform* output) const;
        bool getVisibility(std::uint32_t clip, bool* visible) const;
        bool setPosition(std::uint32_t clip, float x, float y) const;
        bool setVisibility(std::uint32_t clip, bool visible) const;
        std::uint32_t findChildAtDepth(std::uint32_t parent, int depth) const;
        static void visitChildren(std::uint32_t parent, void* context, blackout::ClipVisitor visitor);
        static std::uint32_t findChild(std::uint32_t parent, const char* name);
        const blackout::Core* m_Core{};
        const blackout::ModAPI* m_API{};
        blackout::ServiceLease m_Lease{};
    };
}
