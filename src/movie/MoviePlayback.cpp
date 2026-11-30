#include "MoviePlayback.hpp"

#include "cpu/x86_context.h"
#include <algorithm>
#include <string_view>

namespace cinematics {
namespace {
std::string Fold(std::string value) {
    for (auto& c : value) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return value;
}

}

MoviePlayback& MoviePlayback::instance() {
    static MoviePlayback s_Playback;
    return s_Playback;
}

bool MoviePlayback::load(const blackout::ModAPI& api, const char* directory) {
    if (!api.ImageSHA1 || std::string_view(api.ImageSHA1) != "c5bfed25449c8212d7a976f15246e87ead57713f" ||
        !blackout::BindGuestMemory(api)) return false;
    m_API = &api;
    m_Lease = api.acquireService(blackout::VideoDecoderService);
    m_Decoder = static_cast<const blackout::VideoDecoder*>(m_Lease.Interface);
    if (!m_Decoder) return false;
    std::error_code ec;
    auto videos = std::filesystem::u8path(directory) / "assets" / "videos";
    for (const auto& file : std::filesystem::directory_iterator(videos, ec))
        if (file.is_regular_file() && Fold(file.path().extension().string()) == ".mp4")
            m_Paths.emplace(Fold(file.path().stem().string()), file.path());

    static constexpr blackout::VideoTexture s_Textures{
        [](std::uint32_t data, blackout::VideoTextureFrame* frame) { return instance().acquire(data, *frame); },
        [] { instance().m_Mutex.unlock(); }
    };
    return api.registerHook(XMV::Open, [](X86Context* cpu, std::uint8_t* base) {
        auto& player = instance();
        const auto frame = *blackout::GPointer<OpenFrame>(cpu->esp);
        player.m_Open(cpu, base);
        if (static_cast<std::int32_t>(cpu->eax) >= 0) {
            try { player.open(frame); }
            catch (...) { player.m_API->log("Cinematics: using the native movie after a replacement open error"); }
        }
    }, &m_Open) && api.registerHook(XMV::Release, [](X86Context* cpu, std::uint8_t* base) {
        auto& player = instance();
        const auto frame = *blackout::GPointer<HandleFrame>(cpu->esp);
        player.release(frame);
        player.m_Release(cpu, base);
    }, &m_Release) && api.registerHook(XMV::Reset, [](X86Context* cpu, std::uint8_t* base) {
        auto& player = instance();
        const auto frame = *blackout::GPointer<HandleFrame>(cpu->esp);
        player.m_Reset(cpu, base);
        player.reset(frame);
    }, &m_Reset) && api.registerHook(XMV::Next, [](X86Context* cpu, std::uint8_t* base) {
        auto& player = instance();
        const auto frame = *blackout::GPointer<NextFrame>(cpu->esp);
        player.m_Next(cpu, base);
        if (!cpu->eax && frame.Result && *frame.Result == XMV::FrameReady) {
            try { player.present(frame); }
            catch (...) {
                player.release({0, frame.Handle});
                player.m_API->log("Cinematics: using native frames after a replacement presentation error");
            }
        }
    }, &m_Next) && api.publishService(blackout::VideoTextureService, &s_Textures);
}

void MoviePlayback::open(const OpenFrame& frame) {
    if (!frame.Path || !frame.Output || !*frame.Output) return;
    auto name = Fold(frame.Path.resolve());
    std::replace(name.begin(), name.end(), '\\', '/');
    constexpr std::string_view prefix = "d:/videos/";
    if (!name.starts_with(prefix) || !name.ends_with(".xmv")) return;
    auto found = m_Paths.find(name.substr(prefix.size(), name.size() - prefix.size() - 4));
    if (found == m_Paths.end()) return;
    auto path = found->second.u8string();
    auto handle = (*frame.Output).address();
    std::lock_guard lock(m_Mutex);
    auto [it, inserted] = m_Movies.try_emplace(handle);
    if (!inserted) return;
    auto& movie = it->second;
    movie.Stream = m_Decoder->open(reinterpret_cast<const char*>(path.c_str()));
    if (!movie.Stream) m_Movies.erase(it);
}

void MoviePlayback::present(const NextFrame& frame) {
    if (!frame.Destination || !frame.Milliseconds) return;
    std::lock_guard lock(m_Mutex);
    auto it = m_Movies.find(frame.Handle.address());
    if (it == m_Movies.end()) return;
    auto& movie = it->second;
    const auto data = frame.Destination->Data;
    auto surface = std::ranges::find(movie.Surfaces, data, &Presentation::Data);
    if (surface == movie.Surfaces.end()) surface = movie.Surfaces.begin() + movie.NextSurface++ % movie.Surfaces.size();
    const std::int64_t timestamp = *frame.Milliseconds;
    if (timestamp == UINT32_MAX) {
        *surface = {};
        return;
    }
    // A long jump is a catch-up, not the duration to show the next native frame.
    const auto interval = movie.PreviousTimestamp < 0 ? 0 :
        std::clamp<std::int64_t>(timestamp - movie.PreviousTimestamp, 0, 100);
    movie.PreviousTimestamp = timestamp;
    *surface = {};
    surface->Data = data;
    surface->Timestamp = timestamp;
    if (movie.Last) surface->Frames.push_back(movie.Last);
    // Only pixels change between two native presentation timestamps.
    // Bound work after a discontinuity. The original surface is already painted
    // and can be used until the replacement catches up.
    constexpr unsigned maxFramesPerRequest = 12;
    for (unsigned count = 0; count < maxFramesPerRequest; ++count) {
        auto& next = movie.Pending;
        if (!next.BGRA && !movie.Exhausted) {
            movie.Exhausted = m_Decoder->next(movie.Stream, next) != blackout::VideoResult::Frame;
        }
        if (movie.Exhausted || (next.Milliseconds > timestamp && next.Milliseconds >= timestamp + interval)) break;
        auto image = std::make_shared<Buffer>();
        image->Pixels.assign(next.BGRA, next.BGRA + std::size_t(next.Pitch) * next.Height);
        image->Width = next.Width;
        image->Height = next.Height;
        image->Pitch = next.Pitch;
        image->Milliseconds = next.Milliseconds;
        image->Serial = ++m_Serial;
        if (next.Milliseconds <= timestamp) surface->Frames.clear();
        surface->Frames.push_back(image);
        movie.Last = std::move(image);
        next = {};
    }
    if (movie.Last && timestamp > movie.Last->Milliseconds + std::max<std::int64_t>(interval, 1) &&
        (movie.Exhausted || !movie.Pending.BGRA))
        surface->Frames.clear();
}

bool MoviePlayback::acquire(std::uint32_t data, blackout::VideoTextureFrame& frame) {
    std::unique_lock lock(m_Mutex);
    for (auto& [handle, movie] : m_Movies) {
        auto surface = std::ranges::find(movie.Surfaces, data, &Presentation::Data);
        if (surface == movie.Surfaces.end() || surface->Frames.empty()) continue;
        const auto now = std::chrono::steady_clock::now();
        if (surface->FirstDraw == std::chrono::steady_clock::time_point{}) surface->FirstDraw = now;
        const auto time = surface->Timestamp +
            std::chrono::duration_cast<std::chrono::milliseconds>(now - surface->FirstDraw).count();
        auto available = std::ranges::find_if(surface->Frames.rbegin(), surface->Frames.rend(),
            [time](const auto& image) { return image->Milliseconds <= time; });
        if (available == surface->Frames.rend()) continue;
        const auto& image = **available;
        frame = {image.Pixels.data(), image.Width, image.Height, image.Pitch, image.Serial};
        lock.release();
        return true;
    }
    return false;
}

void MoviePlayback::reset(const HandleFrame& frame) {
    std::lock_guard lock(m_Mutex);
    auto it = m_Movies.find(frame.Handle.address());
    if (it == m_Movies.end()) return;
    auto stream = it->second.Stream;
    it->second = {};
    it->second.Stream = stream;
    it->second.Exhausted = !m_Decoder->rewind(stream);
}

void MoviePlayback::release(const HandleFrame& frame) {
    std::lock_guard lock(m_Mutex);
    auto movie = m_Movies.extract(frame.Handle.address());
    if (movie) m_Decoder->close(movie.mapped().Stream);
}

void MoviePlayback::unload() {
    while (!m_Movies.empty()) release({0, blackout::GPointer<DecoderDescriptor>(m_Movies.begin()->first)});
    if (m_Lease.Token) m_API->releaseService(m_Lease);
    m_Lease = {};
}
}
