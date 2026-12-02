#pragma once
#include <cstdint>
#include <filesystem>
#include <vector>

namespace presentation
{
    class CursorBitmap
    {
    public:
        bool load(const std::filesystem::path& path);
        void* createCursor(std::uint32_t frameHeight);

    private:
        std::vector<std::uint32_t> m_Pixels;
        std::uint32_t m_Width{}, m_Height{}, m_VisibleExtent{};
    };
}
