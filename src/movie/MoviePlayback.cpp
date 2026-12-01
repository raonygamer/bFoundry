#include "MoviePlayback.hpp"

#include "cpu/x86_context.h"
#include <algorithm>
#include <string_view>

namespace cinematics
{
    namespace
    {
        using FrameLease = std::shared_ptr<const DecodedFrame>;

        std::string Fold(std::string value)
        {
            for (auto& c : value)
                if (c >= 'A' && c <= 'Z')
                    c += 'a' - 'A';
            return value;
        }

    }

    MoviePlayback& MoviePlayback::instance()
    {
        static MoviePlayback s_Playback;
        return s_Playback;
    }

    bool MoviePlayback::load(const blackout::ModAPI& api, const char* directory)
    {
        if (!api.ImageSHA1 || std::string_view(api.ImageSHA1) != "c5bfed25449c8212d7a976f15246e87ead57713f" ||
            !blackout::BindGuestMemory(api))
            return false;
        m_API = &api;
        auto lease = api.acquireService(blackout::BufferedVideoDecoderService);
        if (!lease.Interface)
            return false;
        m_Decoder = { static_cast<const blackout::BufferedVideoDecoder*>(lease.Interface),
                      [lease, release = api.ReleaseService](const auto*)
        {
            if (lease.Token)
                release(lease);
        } };
        std::error_code ec;
        auto videos = std::filesystem::u8path(directory) / "assets" / "videos";
        for (const auto& file : std::filesystem::directory_iterator(videos, ec))
            if (file.is_regular_file() && Fold(file.path().extension().string()) == ".mp4")
                m_Paths.emplace(Fold(file.path().stem().string()), file.path());

        static constexpr blackout::VideoSurfaceProvider s_Textures{
            [](ID3D12Device* device)
        {
            auto& player = instance();
            std::lock_guard lock(player.m_Mutex);
            player.m_Device = device;
            for (auto& [handle, movie] : player.m_Movies) movie.Queue->attachDevice(device);
        },
            [](std::uint32_t data, blackout::VideoSurface* frame)
        {
            return instance().acquire(data, *frame);
        },
            [](void* lease)
        {
            delete static_cast<FrameLease*>(lease);
        }
        };
        return api.registerHook(XMV::Open, [](X86Context* cpu, std::uint8_t* base)
        {
            auto& player = instance();
            const auto frame = *blackout::GPointer<OpenFrame>(cpu->esp);
            player.m_Open(cpu, base);
            if (static_cast<std::int32_t>(cpu->eax) >= 0)
            {
                try
                {
                    player.open(frame);
                }
                catch (...)
                {
                    player.m_API->log("Cinematics: using the native movie after a replacement open error");
                }
            }
        }, &m_Open) &&
               api.registerHook(XMV::Release, [](X86Context* cpu, std::uint8_t* base)
        {
            auto& player = instance();
            const auto frame = *blackout::GPointer<HandleFrame>(cpu->esp);
            player.release(frame);
            player.m_Release(cpu, base);
        }, &m_Release) &&
               api.registerHook(XMV::Reset, [](X86Context* cpu, std::uint8_t* base)
        {
            auto& player = instance();
            const auto frame = *blackout::GPointer<HandleFrame>(cpu->esp);
            player.m_Reset(cpu, base);
            player.reset(frame);
        }, &m_Reset) &&
               api.registerHook(XMV::Next, [](X86Context* cpu, std::uint8_t* base)
        {
            auto& player = instance();
            const auto frame = *blackout::GPointer<NextFrame>(cpu->esp);
            player.m_Next(cpu, base);
            if (!cpu->eax && frame.Result && *frame.Result == XMV::FrameReady)
            {
                try
                {
                    player.present(frame);
                }
                catch (...)
                {
                    player.release({ 0, frame.Handle });
                    player.m_API->log("Cinematics: using native frames after a replacement presentation error");
                }
            }
        }, &m_Next) &&
               api.publishService(blackout::VideoSurfaceService, &s_Textures);
    }

    void MoviePlayback::open(const OpenFrame& frame)
    {
        if (!frame.Path || !frame.Output || !*frame.Output)
            return;
        auto name = Fold(frame.Path.resolve());
        std::replace(name.begin(), name.end(), '\\', '/');
        constexpr std::string_view prefix = "d:/videos/";
        if (!name.starts_with(prefix) || !name.ends_with(".xmv"))
            return;
        auto found = m_Paths.find(name.substr(prefix.size(), name.size() - prefix.size() - 4));
        if (found == m_Paths.end())
            return;
        auto path = found->second.u8string();
        auto handle = (*frame.Output).address();
        std::lock_guard lock(m_Mutex);
        auto [it, inserted] = m_Movies.try_emplace(handle);
        if (!inserted)
            return;
        try
        {
            it->second.Queue = std::make_unique<FrameQueue>(m_Decoder, reinterpret_cast<const char*>(path.c_str()), m_Device.Get());
        }
        catch (...)
        {
            m_Movies.erase(it);
            throw;
        }
    }

    void MoviePlayback::present(const NextFrame& frame)
    {
        if (!frame.Destination || !frame.Milliseconds)
            return;
        std::lock_guard lock(m_Mutex);
        auto it = m_Movies.find(frame.Handle.address());
        if (it == m_Movies.end())
            return;
        auto& movie = it->second;
        const auto data = frame.Destination->Data;
        auto surface = std::ranges::find(movie.Surfaces, data, &Presentation::Data);
        if (surface == movie.Surfaces.end())
            surface = movie.Surfaces.begin() + movie.NextSurface++ % movie.Surfaces.size();
        const std::int64_t timestamp = *frame.Milliseconds;
        if (timestamp == UINT32_MAX)
        {
            *surface = {};
            return;
        }
        // A long jump is a catch-up, not the duration to show the next native frame.
        const auto interval = movie.PreviousTimestamp < 0 ? 0 : std::clamp<std::int64_t>(timestamp - movie.PreviousTimestamp, 0, 100);
        movie.PreviousTimestamp = timestamp;
        *surface = {};
        surface->Data = data;
        surface->Timestamp = timestamp;
        surface->Interval = interval;
        movie.Queue->request(timestamp);
    }

    bool MoviePlayback::acquire(std::uint32_t data, blackout::VideoSurface& frame)
    {
        std::unique_lock lock(m_Mutex);
        for (auto& [handle, movie] : m_Movies)
        {
            auto surface = std::ranges::find(movie.Surfaces, data, &Presentation::Data);
            if (!data || surface == movie.Surfaces.end())
                continue;
            const auto now = std::chrono::steady_clock::now();
            if (surface->FirstDraw == std::chrono::steady_clock::time_point{})
                surface->FirstDraw = now;
            const auto time = surface->Timestamp +
                              std::min<std::int64_t>(surface->Interval > 0 ? surface->Interval - 1 : 0, std::chrono::duration_cast<std::chrono::milliseconds>(now - surface->FirstDraw).count());
            auto image = movie.Queue->sample(time);
            if (!image)
                continue;
            frame = { image->Texture, image->RGBA, image->Ready, image->FenceValue, new (std::nothrow) FrameLease(image) };
            if (!frame.Lease)
                return false;
            return true;
        }
        return false;
    }

    void MoviePlayback::reset(const HandleFrame& frame)
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Movies.find(frame.Handle.address());
        if (it == m_Movies.end())
            return;
        it->second.Surfaces = {};
        it->second.PreviousTimestamp = -1;
        it->second.Queue->rewind();
    }

    void MoviePlayback::release(const HandleFrame& frame)
    {
        std::lock_guard lock(m_Mutex);
        auto movie = m_Movies.extract(frame.Handle.address());
        std::erase_if(m_Retired, [](const auto& queue)
        {
            return queue->finished();
        });
        if (movie)
        {
            movie.mapped().Queue->stop();
            m_Retired.push_back(std::move(movie.mapped().Queue));
        }
    }

    void MoviePlayback::unload()
    {
        while (!m_Movies.empty()) release({ 0, blackout::GPointer<DecoderDescriptor>(m_Movies.begin()->first) });
        m_Retired.clear();
        m_Device.Reset();
        m_Decoder.reset();
        m_Paths.clear();
    }
}
