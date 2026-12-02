#pragma once
#include "NativeVideoABI.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winternl.h>

namespace decoders
{
    class WineVideo
    {
    public:
        WineVideo() = default;
        WineVideo(const WineVideo&) = delete;
        WineVideo& operator=(const WineVideo&) = delete;
        ~WineVideo();
        bool open(const char* path, int index);
        native::Result next(native::FrameArgs& frame);
        bool seek(std::int64_t time);

        bool active() const
        {
            return m_Stream != 0;
        }

    private:
        using Query = LONG(WINAPI*)(HANDLE, const void*, unsigned, void*, SIZE_T, SIZE_T*);
        using Dispatch = LONG(WINAPI*)(std::uint64_t, unsigned, void*);
        LONG call(native::Operation operation, void* args) const;
        Query m_Query{};
        Dispatch m_Dispatch{};
        std::uint64_t m_Module{}, m_Table{}, m_Stream{};
    };
}
