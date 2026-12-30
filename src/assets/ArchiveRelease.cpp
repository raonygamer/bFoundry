#include <foundry/assets/detail/ArchiveRelease.hpp>

#include <foundry/Runner.hpp>
#include <foundry/assets/ModelArchive.hpp>
#include <foundry/black/PickupModel.hpp>
#include <foundry/fixes/detail/PoolProgress.hpp>
#include <foundry/host/nv2a/GPUThread.hpp>

#include <span>

namespace foundry::assets
{
    void ArchiveRelease::Retire() noexcept
    {
        exposed = true;
        if (GetHost().Direct3D)
        {
            start = fixes::PoolProgress::GetSwaps();
        }
    }

    bool ArchiveRelease::CanRelease(const ModelArchive& archive) const noexcept
    {
        if (!exposed || !archive.GetGeometry())
        {
            return true;
        }
        const auto* gpu = GetHost().GPUThread;
        if (!gpu || !GetHost().Direct3D || !fixes::PoolProgress::HasPassed(start, fixes::PoolProgress::GetSwaps()))
        {
            return false;
        }

        // The last draw may be complete while its texture or stream is still
        // bound. A later state change writes the old resource's header.
        const auto reached = gpu->GetReached();
        const auto textures = archive.GetTextures();
        const auto geometry = archive.GetGeometry();
        for (const auto& entry : std::span(textures->Entries.Get(), textures->Count))
        {
            const auto& image = *entry.Object.As<const black::PickupTexture>();
            if (!IsIdle(image.Header.Common, image.Header.Lock, reached))
            {
                return false;
            }
            for (const auto address : std::span(image.Surfaces).first(image.SurfaceCount))
            {
                const GPointer<const host::d3d::layout::Texture> surface(address);
                if (!IsIdle(surface->Common, surface->Lock, reached))
                {
                    return false;
                }
            }
        }
        for (const auto& entry : std::span(geometry->Entries.Get(), geometry->Count))
        {
            const auto& model = *entry.Object.As<const black::PickupModel>();
            for (const auto& mesh : std::span(model.Meshes.Get(), model.Count))
            {
                // Every mesh begins with the XDK's three-word vertex buffer.
                if (!IsIdle(mesh.Common, mesh.Lock, reached))
                {
                    return false;
                }
            }
        }
        return true;
    }
}
