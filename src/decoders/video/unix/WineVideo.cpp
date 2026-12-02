#include "WineVideo.hpp"
#include <filesystem>
#include <string>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace decoders
{
    namespace
    {
        // Wine's named unixlib protocol (wine/winternl.h), also used by winecrt0.
        // Standard Windows ntdll never receives these requests.
        enum WineMemoryClass : unsigned
        {
            LoadUnixLibByName = 1002,
            UnloadUnixLib = 1004
        };
    }

    LONG WineVideo::call(native::Operation operation, void* args) const
    {
        return m_Dispatch(m_Table, static_cast<unsigned>(operation), args);
    }

    WineVideo::~WineVideo()
    {
        if (m_Stream)
            call(native::Operation::Close, &m_Stream);
        if (m_Module)
            m_Query(GetCurrentProcess(), &m_Module, UnloadUnixLib, nullptr, 0, nullptr);
    }

    bool WineVideo::open(const char* path, int index)
    {
        auto ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll || !GetProcAddress(ntdll, "wine_get_version"))
            return false;
        using ToNT = BOOLEAN(WINAPI*)(PCWSTR, PUNICODE_STRING, PCWSTR*, void*);
        using FreeNT = void(WINAPI*)(PUNICODE_STRING);
        using ToUnix = char*(WINAPI*)(PCWSTR);
        auto toNT = reinterpret_cast<ToNT>(GetProcAddress(ntdll, "RtlDosPathNameToNtPathName_U"));
        auto freeNT = reinterpret_cast<FreeNT>(GetProcAddress(ntdll, "RtlFreeUnicodeString"));
        auto toUnix = reinterpret_cast<ToUnix>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "wine_get_unix_file_name"));
        m_Query = reinterpret_cast<Query>(GetProcAddress(ntdll, "NtQueryVirtualMemory"));
        auto dispatch = reinterpret_cast<Dispatch*>(GetProcAddress(ntdll, "__wine_unix_call_dispatcher"));
        if (!m_Query || !dispatch || !*dispatch || !toNT || !freeNT || !toUnix || m_Module)
            return false;
        m_Dispatch = *dispatch;
        std::wstring filename(32768, L'\0');
        auto len = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), filename.data(), DWORD(filename.size()));
        if (!len || len >= filename.size())
            return false;
        filename.resize(len);
        auto companion = std::filesystem::path(filename).parent_path() / L"BlackoutDecoders.so";
        auto media = std::filesystem::absolute(std::filesystem::path(reinterpret_cast<const char8_t*>(path)));
        UNICODE_STRING name{};
        if (!toNT(companion.c_str(), &name, nullptr, nullptr))
            return false;
        std::uint64_t handles[2]{};
        auto status = m_Query(GetCurrentProcess(), &name, LoadUnixLibByName, handles, sizeof(handles), nullptr);
        freeNT(&name);
        if (status || !handles[0] || !handles[1])
            return false;
        m_Module = handles[0];
        m_Table = handles[1];
        std::uint64_t identity{};
        if (call(native::Operation::Identify, &identity) || identity != native::InterfaceID)
            return false;
        char* unixPath = toUnix(media.c_str());
        if (!unixPath)
            return false;
        native::OpenArgs args{ unixPath, 0, index, 0 };
        status = call(native::Operation::Open, &args);
        HeapFree(GetProcessHeap(), 0, unixPath);
        if (status || !args.Stream)
            return false;
        m_Stream = args.Stream;
        return true;
    }

    native::Result WineVideo::next(native::FrameArgs& frame)
    {
        frame.Stream = m_Stream;
        return call(native::Operation::Next, &frame) ? native::Result::Error : frame.Status;
    }

    bool WineVideo::seek(std::int64_t time)
    {
        native::SeekArgs args{ m_Stream, time };
        return !call(native::Operation::Seek, &args);
    }
}
