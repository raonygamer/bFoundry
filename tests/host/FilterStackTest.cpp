#include "Check.hpp"

#include <foundry/graphics/FilterStack.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <algorithm>
#include <thread>

namespace foundry::host::tests
{
    namespace
    {
        using namespace graphics;

        constexpr Identifier Anchor("test:opaque");
        constexpr Identifier Reduced("test:reduced");
        constexpr Identifier Final("test:full");
        constexpr Identifier Unused("test:unused");

        struct Capture final : render::NullRenderer
        {
            using NullRenderer::NullRenderer;
            std::vector<render::PassInfo> Passes;
            bool Valid = true;

            void Draw(const render::PassInfo& pass, const render::DrawCall& draw, const render::IndexedBatch&) override
            {
                Passes.push_back(pass);
                Valid &= draw.Textures[0].Target && draw.Textures[0].Target != pass.Color && draw.Textures[0].Target == pass.Reads[0];
                Valid &= draw.FragmentUniforms.Bytes.size() == 1 && draw.FragmentUniforms.Bytes[0] == std::byte{ 7 };
            }
        };

        struct Effect final : FilterProvider
        {
            std::array<FilterPass, 3> Passes = {
                FilterPass{ Final, { Reduced, SceneDepth }, { 11 } },
                FilterPass{ Unused, { SceneVelocity }, { 12 } },
                FilterPass{ Reduced, { SceneColor }, { 13 }, 2 }
            };
            std::array<FilterLayer, 1> Layers = { FilterLayer{ Anchor, Final, { 10 }, Passes, true } };
            std::thread::id Worker;
            unsigned Calls = 0;
            bool Valid = true;

            std::span<const FilterLayer> Describe() const override
            {
                return Layers;
            }

            bool Record(const FilterFrame& frame, std::span<FilterBlock> blocks) override
            {
                ++Calls;
                Worker = std::this_thread::get_id();
                Valid &= frame.Size.Width && frame.Output == Final && blocks.size() == 2 && blocks[0].Pass == Reduced && blocks[1].Pass == Final;
                for (auto& block : blocks)
                    block.Fragment.assign(1, std::byte{ 7 });
                return true;
            }
        };

        const TestCase FilterRecording("Live colour graphs record in parallel and share scratch without attachment feedback", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<Capture>(render::Format::RGBA16);
                auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                render::FrameSurface surface(renderer);
                Effect first;
                Effect second;
                FilterStack stack(renderer, std::array{ Anchor });
                first.Layers[0].After = {};
                RUNNER_CHECK(!stack.Attach(first) && stack.IsEmpty());
                first.Layers[0].After = Anchor;
                RUNNER_CHECK(stack.Attach(first) && !stack.Attach(first) && !stack.NeedsVelocity());
                second.Passes[0].Reads[1] = SceneVelocity;
                RUNNER_CHECK(stack.Attach(second) && stack.NeedsVelocity());
                stack.Detach(second);
                RUNNER_CHECK(!stack.NeedsVelocity());
                second.Passes[0].Reads[1] = SceneDepth;
                RUNNER_CHECK(stack.Attach(second));
                const auto size = surface.Begin();
                const auto before = *renderer.GetCurrentPass();
                stack.Begin(surface.GetPictureIndex(), size);
                stack.Apply(Anchor, surface);
                const auto after = *renderer.GetCurrentPass();
                RUNNER_CHECK(before.Color == after.Color && before.Depth == after.Depth);
                surface.Present();
                stack.Begin(10, size);
                stack.Detach(first);
                stack.Detach(second);
                RUNNER_CHECK(first.Valid && second.Valid && first.Calls == 2 && second.Calls == 2);
                RUNNER_CHECK(first.Worker != std::this_thread::get_id() && stack.IsEmpty());
                renderer.Finish();
                RUNNER_CHECK(log.Valid && log.Passes.size() == 4);
                RUNNER_CHECK(log.Passes[0].Color == log.Passes[2].Color && log.Passes[1].Color != before.Color);
                RUNNER_CHECK(log.Passes[1].Reads[1] == before.Depth && log.Passes[1].Color == log.Passes[2].Reads[0]);
                RUNNER_CHECK(log.Passes.back().Color == before.Color);
            }
        });
    }
}
