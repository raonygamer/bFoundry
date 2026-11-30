#include "movie/MovieABI.hpp"
#include <blackout/ModAPI.hpp>
#include <blackout/VideoDecoder.hpp>
#include <blackout/VideoTexture.hpp>
#include "cpu/x86_context.h"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <vector>
#include <cstdio>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace {
using Load = bool (*)(const blackout::ModAPI*, const char*);
struct Module {
#ifdef _WIN32
    HMODULE Library;
    explicit Module(const std::filesystem::path& p)
        : Library(LoadLibraryExW(std::filesystem::absolute(p).c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)) {}
    void* find(const char* name) const { return reinterpret_cast<void*>(GetProcAddress(Library, name)); }
    ~Module() { if (Library) FreeLibrary(Library); }
#else
    void* Library;
    explicit Module(const std::filesystem::path& p) : Library(dlopen(p.c_str(), RTLD_NOW | RTLD_LOCAL)) {}
    void* find(const char* name) const { return dlsym(Library, name); }
    ~Module() { if (Library) dlclose(Library); }
#endif
};
std::map<std::uint32_t, blackout::GuestFunction> s_Hooks;
std::map<std::string, const void*> s_Services;
bool s_Original{}, s_Freed{};
}

int main(int argc, char** argv) {
    if (argc != 4) return 2; // decoder DLL, cinematics DLL, installed cinematics directory
    Module decoder(argv[1]), cinema(argv[2]);
    assert(decoder.Library && cinema.Library);
    std::vector<std::uint8_t> guest(0x10000);
    blackout::ModAPI api{};
    api.Version = blackout::APIVersion;
    api.Size = sizeof(api);
    api.GuestBase = guest.data();
    api.ImageSHA1 = "c5bfed25449c8212d7a976f15246e87ead57713f";
    api.Log = [](const char* message) { std::puts(message); };
    api.PublishService = [](void*, const char* name, const void* service) {
        return s_Services.emplace(name, service).second;
    };
    api.AcquireService = [](const char* name) -> blackout::ServiceLease { return {s_Services.at(name), nullptr}; };
    api.AllocateGuest = [](std::uint32_t size) -> std::uint32_t {
        assert(size == sizeof(cinematics::DecoderDescriptor));
        return 0x9000;
    };
    api.FreeGuest = [](std::uint32_t address) { assert(address == 0x9000); return s_Freed = true; };
    api.RegisterHook = [](void*, std::uint32_t address, blackout::GuestFunction callback,
                          blackout::GuestFunction* original) -> blackout::Handle {
        *original = [](X86Context*, std::uint8_t*) { s_Original = true; };
        return s_Hooks.emplace(address, callback).second ? address : 0;
    };
    assert(reinterpret_cast<Load>(decoder.find("BlackoutLoad"))(&api, ""));
    assert(reinterpret_cast<Load>(cinema.find("BlackoutLoad"))(&api, argv[3]));
    assert(blackout::BindGuestMemory(api));
    const auto& textures = *static_cast<const blackout::VideoTexture*>(s_Services.at(blackout::VideoTextureService));
    X86Context cpu{};
    auto invoke = [&](std::uint32_t address, std::size_t bytes) {
        cpu.esp = 0x1000;
        s_Original = false;
        s_Hooks.at(address)(&cpu, guest.data());
        assert(s_Original || (cpu.esp == 0x1000 + bytes && !cpu.eax));
    };
    using namespace cinematics;
    blackout::GPointer<OpenFrame> open(0x1000);
    blackout::GPointer<char> path(0x2000);
    blackout::GPointer<blackout::GPointer<DecoderDescriptor>> result(0x3000);
    auto openMovie = [&](const std::string& name) {
        *open = {0, 0, path, result};
        std::strcpy(path.resolve(), name.c_str());
        invoke(XMV::Open, sizeof(OpenFrame));
    };
    openMovie("D:\\videos\\missing.xmv");
    assert(s_Original);
    unsigned count = 0;
    for (auto& file : std::filesystem::directory_iterator(std::filesystem::path(argv[3]) / "assets/videos")) {
        if (file.path().extension() != ".mp4") continue;
        openMovie("D:\\videos\\" + file.path().stem().string() + ".xmv");
        assert(!s_Original && (*result)->Width == 640 && (*result)->Height == 480);
        auto handle = *result;
        blackout::GPointer<NextFrame> next(0x1000);
        blackout::GPointer<Surface> surface(0x4000);
        blackout::GPointer<std::uint32_t> status(0x5000), timestamp(0x5004);
        surface->Data = 0x8000;
        auto read = [&] {
            *next = {0, handle, surface, status, timestamp};
            invoke(XMV::Next, sizeof(NextFrame));
            assert(!s_Original && *status == XMV::FrameReady);
            blackout::VideoTextureFrame frame{};
            assert(textures.acquire(surface->Data, frame));
            assert(frame.Width == 2560 && frame.Height == 1920 && frame.Pitch == 2560 * 4);
            assert(frame.Pixels && frame.Serial > 0);
            textures.release();
            return *timestamp;
        };
        auto first = read();
        auto second = read();
        assert(second > first && second - first <= 18);
        blackout::GPointer<HandleFrame> control(0x1000);
        *control = {0, handle};
        invoke(XMV::Reset, sizeof(HandleFrame));
        assert(read() == first);
        *control = {0, handle};
        invoke(XMV::Release, sizeof(HandleFrame));
        assert(s_Freed);
        s_Freed = false;
        blackout::VideoTextureFrame frame{};
        assert(!textures.acquire(surface->Data, frame));
        ++count;
    }
    assert(count == 17);
    reinterpret_cast<void (*)()>(cinema.find("BlackoutUnload"))();
    std::printf("Verified %u movies, seek, timing, fallback and release.\n", count);
}
