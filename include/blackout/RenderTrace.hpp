#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace blackout
{
    struct TraceTarget
    {
        void* Resource{};
        std::uint32_t Address{}, Width{}, Height{}, GuestWidth{}, GuestHeight{};
        float Range{ 1 };
    };

    // Render-thread access during a trace callback only. Readback supplies tightly packed, top-down BGRA.
    struct TraceReadback
    {
        using Pixels = void (*)(void*, const std::uint8_t*, std::size_t);
        void* Context;
        TraceTarget (*Find)(void*, std::uint32_t, bool);
        void (*Read)(void*, const TraceTarget&, float, void*, Pixels);

        TraceTarget find(std::uint32_t address, bool depth) const
        {
            return Find(Context, address, depth);
        }

        void read(const TraceTarget& target, float scale, void* context, Pixels pixels) const
        {
            if (target.Resource && pixels)
                Read(Context, target, scale, context, pixels);
        }
    };

    struct TraceTexture
    {
        bool Present{}, Target{}, Bound{};
        std::uint32_t Data{}, Format{}, Width{}, Height{}, Mips{}, Min{}, Mag{}, Mip{}, MaxMip{}, Anisotropy{};
        float Bias{};
        std::uint32_t HostFilter{}, HostAnisotropy{};
        float HostBias{}, MinLOD{}, MaxLOD{};
        std::uint64_t ResourceWidth{};
        std::uint32_t ResourceHeight{};
    };

    struct TraceDraw
    {
        std::uint32_t ColorTarget, DepthTarget, Primitive, Count, VertexShader, PixelShader;
        std::uint32_t Blend, SourceBlend, DestBlend, DepthEnabled, DepthFunction, DepthWrite;
        std::int32_t DepthBias;
        float SlopeBias;
        std::uint32_t Cull, WriteMask;
        std::array<TraceTexture, 4> Textures;
        std::uint32_t VertexRegisters;
        const float* Vertices;
        std::size_t VertexFloatCount;
        const std::array<float, 4>* VertexConstants;
        std::size_t VertexConstantCount;
        std::int32_t FirstVertexConstant;
        const float (*PixelConstants)[4];
        std::size_t PixelConstantCount;
        std::uint32_t LightMask;
        const std::array<std::uint32_t, 26>* Lights;
        std::size_t LightCount;
    };

    enum class TraceEventKind
    {
        DepthCopy,
        Copy,
        ForegroundBegin,
        ForegroundEnd,
        DrawList,
        Clear
    };

    struct TraceEvent
    {
        TraceEventKind Kind;
        std::uint32_t Source{}, Destination{}, Flags{}, Color{};
        float Depth{};
        bool Target{}, Written{};
    };

    // All borrowed draw data, target handles and pixel data expire when the callback returns.
    struct RenderTrace
    {
        bool (*Begin)(std::uint64_t present, bool requested);
        void (*Target)(const TraceReadback&, std::uint32_t address);
        void (*Event)(const TraceEvent&);
        void (*Draw)(const TraceDraw&);
        bool (*WantsShader)(bool vertex, std::uint64_t key);
        void (*Shader)(bool vertex, std::uint64_t key, const char* hlsl, std::size_t size);
        void (*Image)(const TraceReadback&, const TraceTarget&, const char* label, float scale);
        void (*End)(const TraceReadback&, const TraceTarget& presented);

        bool begin(std::uint64_t present, bool requested) const
        {
            return Begin(present, requested);
        }

        void target(const TraceReadback& reader, std::uint32_t address) const
        {
            Target(reader, address);
        }

        void event(const TraceEvent& value) const
        {
            Event(value);
        }

        void draw(const TraceDraw& value) const
        {
            Draw(value);
        }

        bool wantsShader(bool vertex, std::uint64_t key) const
        {
            return WantsShader(vertex, key);
        }

        void shader(bool vertex, std::uint64_t key, const char* source, std::size_t size) const
        {
            Shader(vertex, key, source, size);
        }

        void image(const TraceReadback& reader, const TraceTarget& value, const char* label, float scale) const
        {
            Image(reader, value, label, scale);
        }

        void end(const TraceReadback& reader, const TraceTarget& presented) const
        {
            End(reader, presented);
        }
    };

    // Coalesces requests until the next render-thread begin callback.
    struct RenderTraceControl
    {
        void (*Request)();

        void request() const
        {
            Request();
        }
    };

    inline constexpr char RenderTraceControlService[] = "render.trace.control.1";
    inline constexpr char RenderTraceService[] = "render.trace.1";
}
