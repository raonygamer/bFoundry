#include <foundry/graphics/SceneServices.hpp>

#include <foundry/graphics/Composition.hpp>
#include <foundry/graphics/Device.hpp>
#include <foundry/graphics/FilterAPI.hpp>
#include <foundry/graphics/FilterStack.hpp>
#include <foundry/graphics/Mesh.hpp>
#include <foundry/graphics/SceneAPI.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/mods/ModSession.hpp>

#include <algorithm>
#include <bit>
#include <ranges>

namespace foundry::graphics
{
    namespace
    {
        namespace render = host::render;

        /// Renderer handles indexed from one within an activation.
        struct Resources
        {
            std::vector<render::BufferHandle> Buffers;   ///< Persistent geometry.
            std::vector<render::TextureHandle> Textures; ///< BGRA images.
            std::vector<render::ShaderHandle> Vertices;  ///< Vertex programs.
            std::vector<render::ShaderHandle> Fragments; ///< Fragment programs.

            /// @param list Resource pool of the requested type.
            /// @param id One-based local identity.
            /// @return Renderer handle or an empty handle.
            template <class T>
            static T Get(const std::vector<T>& list, std::uint32_t id) noexcept
            {
                return id && id <= list.size() ? list[id - 1] : T{};
            }

            /// @param recorder Serialized command stream after producers and filters are detached.
            void Release(render::Renderer& recorder)
            {
                for (auto program : Fragments)
                    recorder.DestroyShader(program);
                for (auto program : Vertices)
                    recorder.DestroyShader(program);
                for (auto image : Textures)
                    recorder.DestroyTexture(image);
                for (auto buffer : Buffers)
                    recorder.DestroyBuffer(buffer);
            }
        };

        /// @param view Borrowed scene camera.
        /// @return Plain pointers valid through this invocation.
        Camera Describe(const View& view) noexcept
        {
            Identifier id;
            id.Value = view.ID;
            return { id, view.Size.Width, view.Size.Height, view.Cut, view.Clip.data(), view.Fog.Color.data(), view.Fog.Opacity, view.Fog.Start, view.Fog.Rate };
        }

        /// Engine-side producer. Only borrowed data and module callbacks cross the boundary.
        struct SceneAdapter final : Producer
        {
            const Resources& Assets;  ///< Handles for this activation.
            SceneCallbacks Callbacks; ///< Module functions.

            /// @param assets Handle tables.
            /// @param callbacks Borrowed producer.
            SceneAdapter(const Resources& assets, SceneCallbacks callbacks) :
                Assets(assets),
                Callbacks(callbacks)
            {
            }

            /// Invocation scope on the recording stack.
            struct Batch
            {
                Provider& Target;        ///< Active view's instance scope.
                const Resources& Assets; ///< Handle tables.
            };

            /// @param owner Active provider.
            /// @param view Borrowed camera.
            void Prepare(Provider& owner, const View& view) override
            {
                const auto camera = Describe(view);
                const SceneUpdate update = { &owner, Set, Remove };
                Callbacks.Prepare(Callbacks.Object, &update, &camera);
            }

            /// @param owner Active provider.
            /// @param view Borrowed camera.
            void Record(Provider& owner, const View& view) override
            {
                const auto camera = Describe(view);
                Batch batch = { owner, Assets };
                const SceneDraw draw = { &batch, Submit };
                Callbacks.Record(Callbacks.Object, &draw, &camera);
            }

            /// @param owner Active provider.
            /// @param object Instance to update or zero for a new one.
            /// @param world Object transform.
            /// @param skin Joint palette.
            /// @param joints Palette length.
            /// @param teleport Reset motion history.
            /// @return Live instance or an empty handle.
            static Instance Set(void* owner, Instance object, const Affine* world, const Affine* skin, std::uint32_t joints, std::uint32_t teleport) noexcept
            {
                if (!world || (joints && !skin))
                    return {};
                try
                {
                    auto& provider = *static_cast<Provider*>(owner);
                    const Pose pose = { *world, { skin, joints }, teleport != 0 };
                    if (!object.Generation)
                        return provider.Spawn(pose).value_or(Instance{});
                    if (provider.Update(object, pose))
                        return object;
                }
                catch (...)
                {
                }
                return {};
            }

            /// @param owner Active provider.
            /// @param object Instance to release.
            /// @return One on success.
            static std::uint32_t Remove(void* owner, Instance object) noexcept
            {
                try
                {
                    return static_cast<Provider*>(owner)->Destroy(object).has_value();
                }
                catch (...)
                {
                    return 0;
                }
            }

            /// @param owner Current batch scope.
            /// @param mesh Material and local resource handles.
            /// @param sections Borrowed indexed draws.
            /// @param count Number of sections.
            /// @return One if the recorder accepted the entire batch.
            static std::uint32_t Submit(void* owner, const Mesh* mesh, const Section* sections, std::uint32_t count) noexcept
            {
                if (!mesh || !sections || !count || mesh->Mode > Shading::Skinned || mesh->Blend > MeshBlend::Subtract)
                    return 0;
                auto& batch = *static_cast<Batch*>(owner);
                const auto& assets = batch.Assets;
                const MeshBuffers buffers = {
                    { Resources::Get(assets.Buffers, mesh->Vertices), mesh->Offset },
                    Resources::Get(assets.Buffers, mesh->Indices),
                    mesh->Strip ? render::Topology::TriangleStrip : render::Topology::Triangles,
                    mesh->WideIndices != 0
                };
                MeshMaterial material;
                material.Mode = mesh->Mode;
                material.Base.Texture = Resources::Get(assets.Textures, mesh->Base);
                material.Light.Texture = Resources::Get(assets.Textures, mesh->Light);
                material.State = { mesh->Blend, mesh->DepthWrite != 0, mesh->TwoSided != 0 };
                material.Lighting = std::bit_cast<Irradiance>(mesh->Lighting);
                material.Scroll = mesh->Scroll;
                try
                {
                    return batch.Target.DrawMesh(0, buffers, material, { sections, count }).has_value();
                }
                catch (...)
                {
                    return 0;
                }
            }
        };

        /// A layer compiled into the shared filter stack at attachment.
        struct FilterAdapter final : FilterProvider
        {
            FilterCallbacks Callbacks; ///< Optional module operations.
            FilterLayer Layer;         ///< Pass span borrowed only during Attach.

            /// @return Single declaration consumed synchronously.
            std::span<const FilterLayer> Describe() const override
            {
                return { &Layer, 1 };
            }

            /// @param picture Current picture number.
            /// @param output Final pass.
            /// @return Whether the layer contributes this picture.
            bool IsEnabled(std::uint64_t picture, Identifier output) const override
            {
                return !Callbacks.Enabled || Callbacks.Enabled(Callbacks.Object, picture, output);
            }

            /// @param frame Picture and scene extent.
            /// @param blocks Persistent storage for reachable passes.
            void Record(const FilterFrame& frame, std::span<FilterBlock> blocks) override
            {
                for (auto& block : blocks)
                {
                    FilterUniforms uniforms;
                    Callbacks.Record(Callbacks.Object, frame.Picture, frame.Size.Width, frame.Size.Height, block.Pass, &uniforms);
                    const auto copy = [](std::vector<std::byte>& buffer, const void* bytes, std::uint32_t size)
                    {
                        if (bytes && size)
                            buffer.assign(static_cast<const std::byte*>(bytes), static_cast<const std::byte*>(bytes) + size);
                        else
                            buffer.clear();
                    };
                    copy(block.Vertex, uniforms.Vertex, uniforms.VertexSize);
                    copy(block.Fragment, uniforms.Fragment, uniforms.FragmentSize);
                }
            }
        };

        /// Registration and resource lifetime for one active mod.
        struct Registration
        {
            mods::ModSession& Session;                            ///< Startup authority.
            Composition& Scene;                                   ///< Shared producer and filter registry.
            host::d3d::Direct3D& Device;                          ///< Serializes with title recording.
            Resources Assets;                                     ///< Local handle pools.
            std::vector<std::unique_ptr<SceneAdapter>> Producers; ///< Borrowed through Detach.
            std::vector<std::unique_ptr<FilterAdapter>> Filters;  ///< Drained before release.

            /// @param session Owning activation.
            /// @param scene Shared composition.
            /// @param device Shared recording lock.
            Registration(mods::ModSession& session, Composition& scene, host::d3d::Direct3D& device) :
                Session(session),
                Scene(scene),
                Device(device)
            {
            }

            /// Withdraw callbacks before retiring the handles they use.
            void Close()
            {
                Device.RecordFrame([&](auto& surface)
                {
                    for (auto& filter : Filters | std::views::reverse)
                        Scene.GetFilters().Detach(*filter);
                    for (auto& producer : Producers | std::views::reverse)
                        Scene.Detach(*producer);
                    Assets.Release(surface.GetRenderer());
                });
            }

            /// @param owner Activation receiving the request.
            /// @param operation Work under the same recording lock as BLACK.
            /// @return Local handle or status, zero on failure.
            static std::uint32_t Apply(void* owner, auto operation) noexcept
            {
                auto& state = *static_cast<Registration*>(owner);
                if (!state.Session.IsStarting())
                    return 0;
                std::uint32_t result = 0;
                try
                {
                    state.Device.RecordFrame([&](auto& surface)
                    {
                        result = operation(state, surface.GetRenderer());
                    });
                }
                catch (...)
                {
                    return 0;
                }
                return result;
            }

            /// @param owner Activation.
            /// @param bytes Vertex or index bytes.
            /// @param size Byte count.
            /// @return Geometry handle or zero.
            static std::uint32_t Buffer(void* owner, const void* bytes, std::uint32_t size) noexcept
            {
                if (!bytes || !size)
                    return 0;
                return Apply(owner, [&](Registration& state, render::Renderer& recorder) -> std::uint32_t
                {
                    auto& pool = state.Assets.Buffers;
                    auto& buffer = pool.emplace_back();
                    buffer = recorder.CreateBuffer(size);
                    if (!buffer)
                    {
                        pool.pop_back();
                        return 0;
                    }
                    recorder.UpdateBuffer(buffer, 0, { static_cast<const std::byte*>(bytes), size });
                    return static_cast<std::uint32_t>(pool.size());
                });
            }

            /// @param owner Activation.
            /// @param width Image width.
            /// @param height Image height.
            /// @param bytes Tightly packed BGRA8.
            /// @param size Byte count.
            /// @return Texture handle or zero.
            static std::uint32_t Image(void* owner, std::uint32_t width, std::uint32_t height, const void* bytes, std::uint32_t size) noexcept
            {
                if (!bytes || !width || !height || width > UINT32_MAX / 4 || std::uint64_t(width) * 4 * height != size)
                    return 0;
                return Apply(owner, [&](Registration& state, render::Renderer& recorder) -> std::uint32_t
                {
                    auto& pool = state.Assets.Textures;
                    auto& texture = pool.emplace_back();
                    texture = recorder.CreateTexture({ .Size = { width, height } });
                    if (!texture)
                    {
                        pool.pop_back();
                        return 0;
                    }
                    recorder.UpdateTexture(texture, 0, 0, { static_cast<const std::byte*>(bytes), size }, width * 4);
                    return static_cast<std::uint32_t>(pool.size());
                });
            }

            /// @param owner Activation.
            /// @param fragment One for fragment, zero for vertex.
            /// @param words SPIR-V module.
            /// @param count Module word count.
            /// @return Stage-local handle or zero.
            static std::uint32_t Shader(void* owner, std::uint32_t fragment, const std::uint32_t* words, std::uint32_t count) noexcept
            {
                if (!words || count < 5 || count > UINT32_MAX / 4 || words[0] != 0x07230203 || fragment > 1)
                    return 0;
                return Apply(owner, [&](Registration& state, render::Renderer& recorder) -> std::uint32_t
                {
                    auto& pool = fragment ? state.Assets.Fragments : state.Assets.Vertices;
                    auto& shader = pool.emplace_back();
                    shader = recorder.CreateShader(fragment ? render::ShaderStage::Fragment : render::ShaderStage::Vertex, { words, count });
                    if (!shader)
                    {
                        pool.pop_back();
                        return 0;
                    }
                    return static_cast<std::uint32_t>(pool.size());
                });
            }

            /// @param owner Activation.
            /// @param callbacks Borrowed module operations.
            /// @param order Drawing order.
            /// @param views View selection.
            /// @param count Number of views.
            /// @return One for an accepted producer.
            static std::uint32_t Add(void* owner, const SceneCallbacks* callbacks, std::int32_t order, const Identifier* views, std::uint32_t count) noexcept
            {
                if (!callbacks || !callbacks->Record || !callbacks->Prepare || (count && !views))
                    return 0;
                return Apply(owner, [&](Registration& state, render::Renderer&)
                {
                    for (const auto& entry : state.Producers)
                        if (entry->Callbacks.Object == callbacks->Object)
                            return false;
                    auto& source = state.Producers.emplace_back(std::make_unique<SceneAdapter>(state.Assets, *callbacks));
                    if (state.Scene.Attach(*source, order, { views, count }))
                        return true;
                    state.Producers.pop_back();
                    return false;
                });
            }

            /// @param owner Activation.
            /// @param after Schedule boundary.
            /// @param output Final pass name.
            /// @param vertex Fullscreen vertex program.
            /// @param nodes Borrowed declarations.
            /// @param count Pass count.
            /// @param callbacks Optional module operations.
            /// @param order Sibling ordering key.
            /// @return One for a compiled layer.
            static std::uint32_t Filter(void* owner, Identifier after, Identifier output, std::uint32_t vertex, const FilterNode* nodes, std::uint32_t count, const FilterCallbacks* callbacks, std::int32_t order) noexcept
            {
                if (!callbacks || !nodes || !count)
                    return 0;
                return Apply(owner, [&](Registration& state, render::Renderer&)
                {
                    std::vector<FilterPass> passes(count);
                    for (std::size_t i = 0; i < count; ++i)
                    {
                        const auto& node = nodes[i];
                        auto& pass = passes[i];
                        pass.Name = node.Name;
                        static_assert(std::size(FilterNode{}.Reads) == render::binding::TextureSlots);
                        std::ranges::copy(node.Reads, pass.Reads.begin());
                        pass.Fragment = Resources::Get(state.Assets.Fragments, node.Fragment);
                        pass.Divisor = node.Divisor;
                        if (!pass.Fragment || !pass.Divisor)
                            return false;
                    }
                    auto& source = state.Filters.emplace_back(std::make_unique<FilterAdapter>());
                    source->Callbacks = *callbacks;
                    source->Layer = { after, output, Resources::Get(state.Assets.Vertices, vertex), passes, callbacks->Record != nullptr };
                    if (state.Scene.GetFilters().Attach(*source, order))
                    {
                        source->Layer.Passes = {};
                        return true;
                    }
                    state.Filters.pop_back();
                    return false;
                });
            }
        };
    }

    void InstallSceneServices(mods::ModSession& session, Composition& scene, host::d3d::Direct3D& device)
    {
        auto state = std::make_shared<Registration>(session, scene, device);
        session.Provide(std::make_shared<Device>(state.get(), Registration::Buffer, Registration::Image, Registration::Shader), [state]
        {
            state->Close();
        });
        session.Provide(std::make_shared<SceneAPI>(state.get(), Registration::Add));
        session.Provide(std::make_shared<FilterAPI>(state.get(), Registration::Filter));
    }
}
