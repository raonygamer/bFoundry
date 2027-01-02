#include "Check.hpp"

#include <foundry/display/SceneSchedule.hpp>
#include <foundry/graphics/Composition.hpp>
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
            render::Capabilities Features = { .MaxTargetSize = 4096 };

            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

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

            bool Active = true;

            bool IsEnabled(std::uint64_t, Identifier) const override
            {
                return Active;
            }

            void Record(const FilterFrame& frame, std::span<FilterBlock> blocks) override
            {
                ++Calls;
                Worker = std::this_thread::get_id();
                Valid &= frame.Size.Width && frame.Output == Layers[0].Output && blocks.size() == 2 && blocks[0].Pass == Reduced && blocks[1].Pass == frame.Output;
                for (auto& block : blocks)
                    block.Fragment.assign(1, std::byte{ 7 });
            }
        };

        const TestCase FilterRecording("Live colour graphs record in parallel and share scratch without attachment feedback", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<Capture>();
                auto& log = *backend;
                render::Renderer renderer(std::move(backend), threaded);
                render::FrameSurface surface(renderer);
                Effect first;
                Effect second;
                FilterStack stack(renderer);
                RUNNER_CHECK(stack.AddSchedule(std::array{ ScenePass{ { .Name = Anchor, .Writes = { SceneColor, SceneDepth, SceneVelocity } }, true } }));
                first.Layers[0].After = {};
                RUNNER_CHECK(!stack.Attach(first) && stack.IsEmpty());
                first.Layers[0].After = Anchor;
                RUNNER_CHECK(stack.Attach(first) && !stack.Attach(first) && !stack.Admit(0, 0));
                RUNNER_CHECK(!stack.Attach(second));
                second.Passes[0].Name = second.Layers[0].Output = Identifier("test:second");
                second.Layers[0].After = Final;
                RUNNER_CHECK(stack.Attach(second, -1));
                RUNNER_CHECK(!stack.Admit(surface.GetPictureIndex(), 0));
                const auto size = surface.Begin();
                const auto before = *renderer.GetCurrentPass();
                stack.Begin(size);
                for (auto id : stack.GetStage(0, 0))
                    if (id != Anchor)
                        stack.Apply(id, surface);
                const auto after = *renderer.GetCurrentPass();
                RUNNER_CHECK(before.Color == after.Color && before.Depth == after.Depth);
                surface.Present();
                RUNNER_CHECK(!stack.Admit(10, 0));
                stack.Begin(size);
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

        const TestCase FilterSelection("Only enabled reachable layers request velocity before attachment selection", []
        {
            for (bool threaded : { false, true })
            {
                auto backend = std::make_unique<Capture>();
                auto& log = *backend;
                log.Features.Velocity = true;
                render::Renderer renderer(std::move(backend), threaded);
                render::FrameSurface surface(renderer);
                Effect effect;
                effect.Passes[0].Reads[1] = SceneVelocity;
                FilterStack stack(renderer);
                RUNNER_CHECK(stack.AddSchedule(std::array{ ScenePass{ { .Name = Anchor, .Writes = { SceneColor, SceneDepth, SceneVelocity } }, true } }));
                RUNNER_CHECK(stack.Attach(effect));
                for (bool enabled : { false, true, false, true })
                {
                    effect.Active = enabled;
                    const bool motion = stack.Admit(surface.GetPictureIndex(), 0);
                    RUNNER_CHECK(motion == enabled);
                    surface.SetFilterVelocity(motion);
                    stack.Begin(surface.Begin());
                    RUNNER_CHECK(bool(renderer.GetCurrentPass()->Velocity) == enabled);
                    stack.Apply(Final, surface);
                    surface.Present();
                }
                stack.Detach(effect);
                surface.Begin();
                RUNNER_CHECK(!renderer.GetCurrentPass()->Velocity);
                surface.Present();
                renderer.Finish();
                RUNNER_CHECK(effect.Valid && effect.Calls == 2 && log.Valid && log.Passes.size() == 4);
                RUNNER_CHECK(log.Passes[1].Reads[1] && log.Passes[3].Reads[1]);
            }
        });

        /// A downstream colour pass remains runnable when its motion-dependent predecessor is unavailable.
        const TestCase FilterCapabilities("Absent velocity skips callbacks and passes colour to the next filter", []
        {
            auto backend = std::make_unique<Capture>();
            const auto& log = *backend;
            render::Renderer renderer(std::move(backend), true);
            render::FrameSurface surface(renderer);
            Effect motion;
            Effect color;
            motion.Passes[0].Reads[1] = SceneVelocity;
            color.Passes[0].Name = color.Layers[0].Output = Identifier("test:colour");
            color.Layers[0].After = Final;
            FilterStack stack(renderer);
            RUNNER_CHECK(stack.AddSchedule(std::array{ ScenePass{ { .Name = Anchor, .Writes = { SceneColor, SceneDepth, SceneVelocity } }, true } }));
            RUNNER_CHECK(stack.Attach(motion) && stack.Attach(color));
            RUNNER_CHECK(!stack.Admit(surface.GetPictureIndex(), 0));
            stack.Begin(surface.Begin());
            const auto original = renderer.GetCurrentPass()->Color;
            for (auto id : stack.GetStage(0, 0))
                if (id != Anchor)
                    stack.Apply(id, surface);
            surface.Present();
            stack.Detach(color);
            stack.Detach(motion);
            renderer.Finish();
            RUNNER_CHECK(motion.Calls == 0 && color.Calls == 1);
            RUNNER_CHECK(log.Valid && log.Passes.size() == 2 && log.Passes.front().Reads[0] == original);
        });

        const TestCase FilterDependencies("Combined scene graphs move with the weapon and prune unloaded dependencies", []
        {
            using Schedule = display::SceneSchedule;
            auto backend = std::make_unique<Capture>();
            backend->Features.Velocity = true;
            render::Renderer renderer(std::move(backend), false);
            Effect first;
            Effect next;
            Effect sibling;
            FilterStack stack(renderer);
            const Schedule schedule(stack);
            first.Layers[0].After = Viewmodel;
            next.Passes[0].Name = next.Layers[0].Output = Identifier("test:next");
            next.Layers[0].After = Final;
            next.Passes[0].Reads[1] = SceneVelocity;
            sibling.Passes[0].Name = sibling.Layers[0].Output = Identifier("test:sibling");
            sibling.Layers[0].After = Viewmodel;
            RUNNER_CHECK(!stack.Attach(next));
            RUNNER_CHECK(stack.Attach(first) && stack.Attach(next, -10) && stack.Attach(sibling, 2));
            for (bool deferred : { false, true })
            {
                const auto stage = schedule.Get(deferred, deferred ? Schedule::Foreground : Schedule::Geometry);
                const std::array expected = { Viewmodel, Final, next.Layers[0].Output, sibling.Layers[0].Output, deferred ? ScreenTint : Characters };
                RUNNER_CHECK(!std::ranges::search(stage, expected).empty());
                RUNNER_CHECK(stack.Admit(0, deferred));
            }
            stack.Detach(first);
            RUNNER_CHECK(!stack.Admit(1, 0));
            RUNNER_CHECK(!std::ranges::contains(schedule.Get(false, Schedule::Geometry), next.Layers[0].Output));
            first.Layers[0].After = next.Layers[0].Output;
            RUNNER_CHECK(!stack.Attach(first));
            first.Layers[0].After = ParticleHalo;
            RUNNER_CHECK(!stack.Attach(first));
            first.Layers[0].After = Characters;
            RUNNER_CHECK(stack.Attach(first) && stack.Admit(2, 1));
            const std::array expected = { Characters, Final, next.Layers[0].Output, Translucent };
            RUNNER_CHECK(!std::ranges::search(schedule.Get(true, Schedule::Geometry), expected).empty());
            stack.Detach(first);
            first.Layers[0].After = Tracers;
            RUNNER_CHECK(stack.Attach(first));
            const std::array effects = { Tracers, Final, next.Layers[0].Output, LightVolumes };
            RUNNER_CHECK(!std::ranges::search(schedule.Get(false, Schedule::Effects), effects).empty());
            stack.Detach(sibling);
            stack.Detach(next);
            stack.Detach(first);
        });
    }
}
