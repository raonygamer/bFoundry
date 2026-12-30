#include <foundry/host/nv2a/GPU.hpp>

#include <foundry/host/render/NativeDraw.hpp>
#include <foundry/host/shader/nv2a/DisplayShaders.hpp>
#include <foundry/host/shader/nv2a/NativeShaders.hpp>
#include <runner/Log.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace foundry::host::nv2a
{
    void GPU::CreateNativeImage(std::uint32_t image, render::Extent size, NativeEncoding encoding)
    {
        const render::TextureHandle texture = renderer.CreateTexture({ .Size = size });
        if (!texture)
        {
            runner::LogLine("nv2a: native image {} ({}x{}) creation failed", image, size.Width, size.Height);
            return;
        }
        nativeImages[image] = { encoding, texture, size };
    }

    void GPU::UpdateNativeImage(std::uint32_t image, std::span<const std::byte> texels, std::uint32_t rowPitch)
    {
        const auto found = nativeImages.find(image);
        if (found == nativeImages.end() || texels.size() < std::size_t{ rowPitch } * found->second.Size.Height)
        {
            return;
        }
        renderer.UpdateTexture(found->second.Texture, 0, 0, texels, rowPitch);
    }

    void GPU::DestroyNativeImage(std::uint32_t image)
    {
        const auto found = nativeImages.find(image);
        if (found == nativeImages.end())
        {
            return;
        }
        // The renderer keeps it until the frames that use it are done.
        renderer.DestroyTexture(found->second.Texture);
        nativeImages.erase(found);
    }

    bool GPU::PrepareDisplayImage()
    {
        if (gammaIdentity || gammaFailed || inverseFailed)
        {
            return false;
        }
        if (!inverseTexture)
        {
            displayImageShader = renderer.CreateShader(render::ShaderStage::Fragment, shader::nv2a::WriteDisplayImageFragmentShader());
            inverseTexture = renderer.CreateTexture({ .Size = { GammaEntries, 1 } });
            if (!displayImageShader || !inverseTexture)
            {
                runner::LogLine("nv2a: native display color correction unavailable");
                inverseFailed = true;
                return false;
            }
        }
        if (inverseChanged)
        {
            const GammaTable inverse = InverseGamma(gammaTexels);
            renderer.UpdateTexture(inverseTexture, 0, 0, std::as_bytes(std::span(inverse)), GammaEntries * 4);
            inverseChanged = false;
        }
        return true;
    }

    void GPU::DrawNative(std::uint32_t image, std::span<const NativeVertex> triangles, NativeClip clip, NativeDepth depthMode)
    {
        const auto found = nativeImages.find(image);
        if (nativeFailed || triangles.size() < 3 || found == nativeImages.end())
        {
            return;
        }
        if (!nativeVertexShader)
        {
            nativeVertexShader = renderer.CreateShader(render::ShaderStage::Vertex, shader::nv2a::WriteNativeVertexShader());
            nativeFragmentShader = renderer.CreateShader(render::ShaderStage::Fragment, shader::nv2a::WriteNativeFragmentShader());
            if (!nativeVertexShader || !nativeFragmentShader)
            {
                // The title still runs; what the runtime draws natively does not show.
                runner::LogLine("nv2a: native drawing unsupported");
                nativeFailed = true;
                return;
            }
        }
        const bool display = found->second.Encoding == NativeEncoding::Display && PrepareDisplayImage();
        // Keep depth-tested draws on the surface paired with the scene's depth buffer.
        SelectDensity(depthMode != NativeDepth::Overlay, false);
        BeginPass();
        if (!renderer.IsInPass() || !passColor || passSize.Width == 0 || passSize.Height == 0)
        {
            return;
        }
        // Cut to what the pass's targets have, in their pixels.
        const float across = static_cast<float>(passTargetSize.Width) / static_cast<float>(passSize.Width);
        const float down = static_cast<float>(passTargetSize.Height) / static_cast<float>(passSize.Height);
        const auto edge = [](float position, float factor, std::uint32_t most)
        {
            return static_cast<std::int32_t>(std::clamp(std::round(position * factor), 0.f, static_cast<float>(most)));
        };
        const std::int32_t left = edge(clip.Left, across, passTargetSize.Width);
        const std::int32_t top = edge(clip.Top, down, passTargetSize.Height);
        const std::int32_t right = edge(clip.Right, across, passTargetSize.Width);
        const std::int32_t bottom = edge(clip.Bottom, down, passTargetSize.Height);
        if (right <= left || bottom <= top)
        {
            return;
        }

        static_assert(shader::nv2a::NativeImageBinding == render::binding::FirstTexture);
        render::DrawCall call;
        std::array<float, 4> mapping;
        render::PrepareNativeDraw(call, mapping, nativeVertexShader, display ? displayImageShader : nativeFragmentShader, colorFormat, GetPassDepthFormat(), passTargetSize, passSize, { left, top, static_cast<std::uint32_t>(right - left), static_cast<std::uint32_t>(bottom - top) }, triangles, found->second.Texture);
        if (display)
        {
            auto& ramp = call.Textures[shader::nv2a::DisplayRampBinding - render::binding::FirstTexture];
            ramp.Texture = inverseTexture;
            ramp.Sampler = call.Textures[0].Sampler;
        }
        call.State.DepthTest = depthMode != NativeDepth::Overlay && passDepth;
        call.State.DepthWrite = depthMode == NativeDepth::Write && passDepth;
        renderer.Draw(call);
        NoteWrites(true, call.State.DepthWrite);
    }
}
