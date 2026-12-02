#include "cinematics/movie/MoviePlayback.hpp"
#include "cinematics/movie/MovieReplacements.hpp"
#include "decoders/Decoders.hpp"
#include <blackout/Cinematics.hpp>
#include <blackout/Context.hpp>
#include <blackout/ModAPI.hpp>
#include <blackout/VideoDecoder.hpp>
#include <blackout/VideoTexture.hpp>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <thread>
#include <vector>

#undef assert
#define assert(expression)                                                        \
    do                                                                            \
    {                                                                             \
        if (!(expression))                                                        \
        {                                                                         \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); \
            std::_Exit(1);                                                        \
        }                                                                         \
    }                                                                             \
    while (false)

namespace
{
    std::vector<std::unique_ptr<void, void (*)(void*)>> s_Registrations;
    std::map<std::uint32_t, blackout::GuestFunction> s_Hooks;
    std::map<std::string, const void*> s_Services;
    using namespace cinematics;
    std::uint32_t s_Timestamp{}, s_Status{}, s_Return{}, s_Calls{};
    bool s_Released{};

    void checkMemoryTarget(const blackout::BufferedVideoDecoder& decoder, const std::filesystem::path& path)
    {
        const auto name = path.u8string();
        auto stream = decoder.Streams.open(reinterpret_cast<const char*>(name.c_str()));
        assert(stream);
        blackout::VideoFrame frame{};
        blackout::VideoFrameTarget target{};
        assert(decoder.nextInto(stream, frame, target) == blackout::VideoResult::Error);
        std::vector<std::uint8_t> pixels;
        target.Context = &pixels;
        target.Reserve = [](void* context, std::size_t bytes)
        {
            auto& storage = *static_cast<std::vector<std::uint8_t>*>(context);
            storage.resize(bytes);
            return storage.data();
        };
        assert(decoder.nextInto(stream, frame, target) == blackout::VideoResult::Frame);
        assert(frame.BGRA == pixels.data() && frame.Milliseconds == 0 && frame.Width == 2560 && frame.Height == 1920);
        target.MinimumMilliseconds = 100;
        assert(decoder.nextInto(stream, frame, target) == blackout::VideoResult::Skipped && !frame.BGRA && !frame.Width);
        target.MinimumMilliseconds = 0;
        auto reserve = target.Reserve;
        target.Reserve = [](void*, std::size_t) -> std::uint8_t*
        {
            return nullptr;
        };
        assert(decoder.nextInto(stream, frame, target) == blackout::VideoResult::Error);
        target.Reserve = reserve;
        assert(decoder.nextInto(stream, frame, target) == blackout::VideoResult::Frame && frame.Milliseconds > 0);
        decoder.Streams.close(stream);
    }

    template <typename Frame>
    Frame nativeCall(X86Context* cpu)
    {
        auto frame = *blackout::GPointer<Frame>(cpu->esp);
        ++s_Calls;
        cpu->esp += sizeof(Frame);
        cpu->eax = s_Return;
        cpu->edx = 0x12345678;
        return frame;
    }

    void open(X86Context* cpu, std::uint8_t*)
    {
        auto frame = nativeCall<OpenFrame>(cpu);
        if (!s_Return)
            *frame.Output = blackout::GPointer<DecoderDescriptor>(0x9000);
    }

    void next(X86Context* cpu, std::uint8_t*)
    {
        auto frame = nativeCall<NextFrame>(cpu);
        *frame.Result = s_Status;
        if (s_Status == XMV::FrameReady)
            *frame.Milliseconds = s_Timestamp;
    }

    void reset(X86Context* cpu, std::uint8_t*)
    {
        nativeCall<HandleFrame>(cpu);
    }

    void release(X86Context* cpu, std::uint8_t*)
    {
        auto frame = nativeCall<HandleFrame>(cpu);
        assert(frame.Handle.address() == 0x9000);
        s_Released = true;
    }
}

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc != 2)
        return 2; // Extracted Enhanced FMVs package directory.
    std::vector<std::uint8_t> guest(0x10000);
    blackout::ModAPI api{};
    api.Version = blackout::APIVersion;
    api.Size = sizeof(api);
    api.GuestBase = guest.data();
    api.ImageSHA1 = "c5bfed25449c8212d7a976f15246e87ead57713f";
    api.Log = [](const char* message)
    {
        std::puts(message);
    };
    api.PublishService = [](void*, const char* name, const void* service)
    {
        return s_Services.emplace(name, service).second;
    };
    api.TrackRegistration = [](void*, const char*, void* value, void (*release)(void*)) -> blackout::Handle
    {
        s_Registrations.emplace_back(value, release);
        return s_Registrations.size();
    };
    api.RegisterHook = [](void*, std::uint32_t address, blackout::GuestFunction callback,
                          blackout::GuestFunction* original) -> blackout::Handle
    {
        using cinematics::XMV;
        switch (address)
        {
        case XMV::Open:
            *original = open;
            break;
        case XMV::Next:
            *original = next;
            break;
        case XMV::Reset:
            *original = reset;
            break;
        case XMV::Release:
            *original = release;
            break;
        default:
            return 0;
        }
        return s_Hooks.emplace(address, callback).second ? address : 0;
    };
    assert(decoders::Decoders::start(api));
    assert(MovieReplacements::instance().publish(api));
    const auto& decoder = *static_cast<const blackout::BufferedVideoDecoder*>(s_Services.at(blackout::BufferedVideoDecoderService));
    assert(MoviePlayback::instance().load(api, decoder));
    const auto& replacements = *static_cast<const blackout::Cinematics*>(s_Services.at(blackout::CinematicsService));
    blackout::ModAPI content = api;
    content.ID = "blackout-enhanced-fmvs";
    content.Directory = argv[1];
    const auto& textures = *static_cast<const blackout::VideoSurfaceProvider*>(s_Services.at(blackout::VideoSurfaceService));
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    assert(SUCCEEDED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))));
    blackout::VideoSurface held{};
    unsigned gpuFrames = 0;
    X86Context cpu{};
    auto invoke = [&](std::uint32_t address, std::size_t bytes)
    {
        cpu.esp = 0x1000;
        cpu.edx = 0;
        s_Calls = 0;
        s_Hooks.at(address)(&cpu, guest.data());
        assert(s_Calls == 1 && cpu.esp == 0x1000 + bytes && cpu.eax == s_Return && cpu.edx == 0x12345678);
    };
    using namespace cinematics;
    blackout::GPointer<OpenFrame> open(0x1000);
    blackout::GPointer<char> path(0x2000);
    blackout::GPointer<blackout::GPointer<DecoderDescriptor>> result(0x3000);
    auto openMovie = [&](const std::string& name)
    {
        *open = { 0, 0, path, result };
        assert(name.size() < result.address() - path.address());
        std::memcpy(path.resolve(), name.c_str(), name.size() + 1);
        invoke(XMV::Open, sizeof(OpenFrame));
    };
    blackout::GPointer<NextFrame> next(0x1000);
    blackout::GPointer<Surface> surface(0x4000);
    blackout::GPointer<std::uint32_t> status(0x5000), timestamp(0x5004);
    blackout::GPointer<HandleFrame> control(0x1000);
    surface->Data = 0x8000;
    auto request = [&](unsigned state, unsigned time, unsigned resultCode = 0)
    {
        s_Status = state;
        s_Timestamp = time;
        s_Return = resultCode;
        *timestamp = 0xabcd;
        *next = { 0, *result, surface, status, timestamp };
        invoke(XMV::Next, sizeof(NextFrame));
        assert(*status == state && *timestamp == (state == XMV::FrameReady ? time : 0xabcd));
        s_Return = 0;
    };
    auto texture = [&]() -> std::uint64_t
    {
        blackout::VideoSurface sample{};
        if (!textures.acquire(surface->Data, sample))
            return 0;
        const auto frame = sample.Frame;
        assert(frame.Width == 2560 && frame.Height == 1920);
        if (sample.RGBA)
        {
            assert(!frame.Pixels && sample.Ready && sample.Ready->GetCompletedValue() >= sample.FenceValue);
            ++gpuFrames;
        }
        else
            assert(frame.Pixels && frame.Pitch == 10240);
        textures.release(sample.Lease);
        return frame.Serial;
    };
    auto waitTexture = [&](std::uint64_t previous)
    {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        for (;;)
        {
            auto serial = texture();
            if (serial > previous)
                return serial;
            assert(std::chrono::steady_clock::now() < deadline);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    };
    auto close = [&]()
    {
        *control = { 0, *result };
        s_Released = false;
        invoke(XMV::Release, sizeof(HandleFrame));
        assert(s_Released && !texture());
    };
    openMovie("D:\\videos\\missing.xmv");
    request(XMV::FrameReady, 0);
    assert(!texture());
    close();
    unsigned count = 0;
    for (auto& file : std::filesystem::directory_iterator(std::filesystem::path(argv[1]) / "assets/videos"))
    {
        if (file.path().extension() != ".mp4")
            continue;
        if (!count)
            checkMemoryTarget(decoder, file.path());
        auto path = "D:\\videos\\" + file.path().stem().string() + ".xmv";
        const auto asset = "assets/videos/" + file.path().filename().string();
        assert(replacements.registerReplacement(content, path.c_str(), asset.c_str()));
        s_Return = 0x80004005;
        openMovie(path);
        s_Return = 0;
        request(XMV::FrameReady, 0);
        assert(!texture());
        openMovie(path);
        if (!count)
            textures.setDevice(device.Get());
        assert(result->address() == 0x9000);
        request(0, 0);             // native packet pending
        request(3, 0, 0x80004005); // native failure reaches caller
        assert(!texture());
        request(XMV::FrameReady, 0);
        auto first = waitTexture(0);
        assert(first);
        request(XMV::FrameReady, 33);
        auto second = waitTexture(first);
        assert(second > first);
        if (!count)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(22));
            assert(waitTexture(second) > second); // intermediate 60 fps frame
        }
        *control = { 0, *result };
        invoke(XMV::Reset, sizeof(HandleFrame));
        assert(!texture());
        request(XMV::FrameReady, 0);
        assert(waitTexture(0));
        if (!held.Lease)
            assert(textures.acquire(surface->Data, held));
        if (count % 2)
            request(XMV::EndOfFile, 0);
        close(); // explicit early stop or natural EOF
        ++count;
    }
    assert(count && s_Registrations.size() == count);
    std::printf("Observed %u GPU-resident presentations.\n", gpuFrames);
    MoviePlayback::instance().unload();
    assert(held.Lease && held.Frame.Width == 2560);
    textures.release(held.Lease);
    s_Registrations.clear();
    std::printf("Verified frame timing, native callbacks, errors, rewind, early stop and EOF across %u movies.\n", count);
}
