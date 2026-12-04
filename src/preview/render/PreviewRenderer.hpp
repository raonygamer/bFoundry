#pragma once
#include "PreviewPasses.hpp"
#include "SceneResources.hpp"
#include "ViewTargets.hpp"
#include <array>
#include <memory>
#include <optional>

namespace preview
{
    // Where the view stands: metres in the level's space, Y up; yaw turns from +Z towards +X.
    struct Camera
    {
        float Position[3];
        float Yaw, Pitch, FieldOfView; // radians; the field of view is vertical
    };

    // What the player's graphics settings change about a view.
    struct Quality
    {
        std::uint32_t Samples{ 1 };
        std::uint32_t Anisotropy{ 1 };
    };

    // A rectangle of the output in physical pixels.
    struct Area
    {
        std::int32_t Left, Top, Right, Bottom;
    };

    // Draws one scene from one camera into its own images, then puts the picture over the bound output. Used on the
    // presentation thread only.
    class PreviewRenderer
    {
    public:
        // replaces the scene shown with one made ready off this thread
        bool show(const blackout::OutputFrame& frame, std::unique_ptr<SceneResources> scene);
        // puts textures made ready off this thread in place of some of the scene's
        bool replace(const blackout::OutputFrame& frame, TextureUpload& textures);

        bool hasScene() const
        {
            return bool(m_Scene);
        }

        // draws the scene filling the area, with the passes over it, shown within the clip at that opacity and
        // brightness; false leaves the output alone
        bool draw(const blackout::OutputFrame& frame, PreviewPasses& passes, const Camera& camera, const Quality& quality, const Area& area, const Area& clip, float opacity, float brightness);
        // darkens what the output already holds within the clip
        void cover(const blackout::OutputFrame& frame, const Area& clip, float opacity);
        // lets the scene and the images go, keeping the pipelines
        void release(const blackout::OutputFrame& frame);

    private:
        struct Pipelines
        {
            ComPtr<ID3D12PipelineState> Sky, Opaque, CutOut, Blended;
        };

        // the camera's axes in the level, and how far the view reaches across and up at one metre ahead
        struct Basis
        {
            std::array<float, 3> Right, Up, Forward;
            float Tall, Wide;
        };

        Basis basis(const Camera& camera) const;
        // the matrices of a scene pass, for the images' shape
        blackout::SceneCamera sceneCamera(const Camera& camera) const;
        bool initialize(ID3D12Device& device);
        const Pipelines* pipelines(ID3D12Device& device, std::uint32_t samples);
        void record(ID3D12GraphicsCommandList& commands, const Pipelines& pipelines, const Camera& camera, const blackout::SceneCamera& view, std::uint32_t anisotropy) const;

        ID3D12Device* m_Device{};
        ComPtr<ID3D12RootSignature> m_Root;
        ComPtr<ID3D12PipelineState> m_Composite, m_Cover;
        ComPtr<ID3D12DescriptorHeap> m_Samplers; // by the power of two of the anisotropy
        std::array<Pipelines, 4> m_Pipelines;    // by the power of two of the sample count
        std::unique_ptr<SceneResources> m_Scene;
        ViewTargets m_Targets;
        std::uint64_t m_Revision{}, m_Frame{}; // of the scene shown, and of the frames drawn
    };
}
