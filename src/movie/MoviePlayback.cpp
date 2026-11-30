#include "MoviePlayback.hpp"
#include <blackout/GAllocator.hpp>
#include "cpu/x86_context.h"
#include <algorithm>
#include <string_view>

namespace cinematics {
namespace {
std::string Fold(std::string value) {
    for (auto& c : value) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return value;
}

template<class Frame>
void Return(X86Context& cpu) {
    cpu.eax = 0;
    cpu.esp += sizeof(Frame);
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
        if (player.open(*blackout::GPointer<OpenFrame>(cpu->esp))) Return<OpenFrame>(*cpu);
        else player.m_Open(cpu, base);
    }, &m_Open) && api.registerHook(XMV::Release, [](X86Context* cpu, std::uint8_t* base) {
        auto& player = instance();
        if (player.release(*blackout::GPointer<HandleFrame>(cpu->esp))) Return<HandleFrame>(*cpu);
        else player.m_Release(cpu, base);
    }, &m_Release) && api.registerHook(XMV::Reset, [](X86Context* cpu, std::uint8_t* base) {
        auto& player = instance();
        if (player.reset(*blackout::GPointer<HandleFrame>(cpu->esp))) Return<HandleFrame>(*cpu);
        else player.m_Reset(cpu, base);
    }, &m_Reset) && api.registerHook(XMV::Next, [](X86Context* cpu, std::uint8_t* base) {
        auto& player = instance();
        if (player.next(*blackout::GPointer<NextFrame>(cpu->esp))) Return<NextFrame>(*cpu);
        else player.m_Next(cpu, base);
    }, &m_Next) && api.publishService(blackout::VideoTextureService, &s_Textures);
}

bool MoviePlayback::open(const OpenFrame& frame) {
    if (!frame.Path || !frame.Output) return false;
    auto name = Fold(frame.Path.resolve());
    std::replace(name.begin(), name.end(), '\\', '/');
    constexpr std::string_view prefix = "d:/videos/";
    if (!name.starts_with(prefix) || !name.ends_with(".xmv")) return false;
    auto found = m_Paths.find(name.substr(prefix.size(), name.size() - prefix.size() - 4));
    if (found == m_Paths.end()) return false;
    auto path = found->second.u8string();
    void* stream = m_Decoder->open(reinterpret_cast<const char*>(path.c_str()));
    if (!stream) return false;
    Movie movie{};
    movie.Stream = stream;
    if (m_Decoder->next(stream, movie.First) != blackout::VideoResult::Frame) {
        m_Decoder->close(stream);
        return false;
    }
    auto handle = blackout::GAllocator::allocate<DecoderDescriptor>();
    if (!handle) {
        m_Decoder->close(stream);
        return false;
    }
    // Preserve the game's two original texture allocations and their UV coordinates.
    handle->Width = 640;
    handle->Height = 480;
    handle->AudioStreams = 0;
    try {
        std::lock_guard lock(m_Mutex);
        m_Movies.emplace(handle.address(), std::move(movie));
    } catch (...) {
        blackout::GAllocator::free(handle);
        m_Decoder->close(stream);
        return false;
    }
    *frame.Output = handle;
    return true;
}

bool MoviePlayback::next(const NextFrame& frame) {
    std::lock_guard lock(m_Mutex);
    auto it = m_Movies.find(frame.Handle.address());
    if (it == m_Movies.end()) return false;
    auto& movie = it->second;
    auto decoded = movie.First;
    movie.First = {};
    if (!decoded.BGRA && m_Decoder->next(movie.Stream, decoded) != blackout::VideoResult::Frame) {
        if (frame.Result) *frame.Result = XMV::EndOfFile;
        return true;
    }
    if (frame.Destination) {
        auto& buffer = movie.Buffers[movie.NextBuffer++ % movie.Buffers.size()];
        buffer.Pixels.assign(decoded.BGRA, decoded.BGRA + std::size_t(decoded.Pitch) * decoded.Height);
        buffer.Data = frame.Destination->Data;
        buffer.Width = decoded.Width;
        buffer.Height = decoded.Height;
        buffer.Pitch = decoded.Pitch;
        buffer.Serial = ++m_Serial;
    }
    if (frame.Result) *frame.Result = XMV::FrameReady;
    if (frame.Milliseconds) *frame.Milliseconds = static_cast<std::uint32_t>(decoded.Milliseconds);
    return true;
}

bool MoviePlayback::acquire(std::uint32_t data, blackout::VideoTextureFrame& frame) {
    std::unique_lock lock(m_Mutex);
    for (const auto& [handle, movie] : m_Movies) {
        const Buffer* latest{};
        for (const auto& buffer : movie.Buffers)
            if (buffer.Data == data && buffer.Serial && (!latest || buffer.Serial > latest->Serial)) latest = &buffer;
        if (latest) {
            frame = {latest->Pixels.data(), latest->Width, latest->Height, latest->Pitch, latest->Serial};
            lock.release(); // The render thread releases after copying this bounded frame.
            return true;
        }
    }
    return false;
}

bool MoviePlayback::reset(const HandleFrame& frame) {
    std::lock_guard lock(m_Mutex);
    auto it = m_Movies.find(frame.Handle.address());
    if (it == m_Movies.end()) return false;
    it->second.First = {};
    m_Decoder->rewind(it->second.Stream);
    return true;
}

bool MoviePlayback::release(const HandleFrame& frame) {
    decltype(m_Movies)::node_type movie;
    {
        std::lock_guard lock(m_Mutex);
        movie = m_Movies.extract(frame.Handle.address());
    }
    if (!movie) return false;
    m_Decoder->close(movie.mapped().Stream);
    blackout::GAllocator::free(frame.Handle);
    return true;
}

void MoviePlayback::unload() {
    while (!m_Movies.empty()) release({0, blackout::GPointer<DecoderDescriptor>(m_Movies.begin()->first)});
    if (m_Lease.Token) m_API->releaseService(m_Lease);
    m_Lease = {};
}
}
