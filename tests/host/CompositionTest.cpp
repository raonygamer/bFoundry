#include "Check.hpp"

#include <foundry/graphics/Composition.hpp>
#include <foundry/host/render/Renderer.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <memory>
#include <vector>

namespace foundry::host::tests
{
    namespace
    {
        /// Capture phases without recording additional commands.
        struct Participant final : graphics::Producer
        {
            std::vector<int>& Events;
            int ID;
            graphics::Instance Object;
            graphics::Instance Foreign;
            bool Valid = true;

            Participant(std::vector<int>& events, int id) :
                Events(events),
                ID(id)
            {
            }

            void Prepare(graphics::Provider& owner, const graphics::View& view) override
            {
                Events.push_back(ID);
                Valid &= view.ID == graphics::Viewmodel.Value || view.ID == graphics::World.Value;
                if (Foreign.Generation)
                    Valid &= !owner.Update(Foreign, {});
                if (Object.Generation)
                    Valid &= owner.Update(Object, {}).has_value();
                else
                {
                    Object = owner.Spawn({}).value_or(graphics::Instance{});
                    Valid &= Object.Generation != 0;
                }
            }

            void Record(graphics::Provider& owner, const graphics::View&) override
            {
                Events.push_back(-ID);
                Valid &= !owner.Destroy(Object);
                const graphics::Section section = { Object, 3 };
                Valid &= owner.Draw(0, {}, { 1 }, std::span(&section, 1)).has_value();
            }
        };

        /// Instance handles and camera history belong to one view, even for a shared producer.
        const TestCase Views("Composition keeps world and viewmodel ownership independent", []
        {
            render::Renderer renderer(std::make_unique<render::NullRenderer>(), false);
            std::vector<int> events;
            Participant producer(events, 1);
            graphics::Composition scene(renderer, 1);
            constexpr std::array IDs = { graphics::World, graphics::Viewmodel };
            constexpr std::array Repeated = { graphics::World, graphics::World };
            RUNNER_CHECK(!scene.Attach(producer, 0, Repeated));
            RUNNER_CHECK(scene.Attach(producer, 0, IDs));
            renderer.BeginPass({ 1 }, {}, { 32, 32 }, false);
            RUNNER_CHECK(scene.Render({ graphics::World.Value, { 32, 32 } }, true));
            producer.Foreign = producer.Object;
            producer.Object = {};
            RUNNER_CHECK(scene.Render({ graphics::Viewmodel.Value, { 32, 32 } }, true));
            RUNNER_CHECK(producer.Valid && producer.Object.Generation != producer.Foreign.Generation);
            RUNNER_CHECK((events == std::vector{ 1, -1, 1, -1 }));
            scene.Detach(producer);
            RUNNER_CHECK(!scene.Render({ graphics::World.Value, { 32, 32 } }, true));
            renderer.EndPass();
        });

        const TestCase ProducerOrder("All producers edit before recording and release their scope on detach", []
        {
            render::Renderer renderer(std::make_unique<render::NullRenderer>(), false);
            const graphics::View view = { graphics::Viewmodel.Value, { 32, 32 } };
            std::vector<int> events;
            Participant title(events, 1), before(events, 2), after(events, 3), replacement(events, 4);
            graphics::Composition scene(renderer, 3);
            RUNNER_CHECK(scene.Attach(title));
            RUNNER_CHECK(!scene.HasOtherProducer(graphics::Viewmodel, title));
            RUNNER_CHECK(scene.Attach(after));
            RUNNER_CHECK(scene.HasOtherProducer(graphics::Viewmodel, title));
            RUNNER_CHECK(!scene.HasOtherProducer(graphics::ParticleHalo, title));
            RUNNER_CHECK(scene.Attach(before, -1));
            RUNNER_CHECK(!scene.Attach(title, 2));
            renderer.BeginPass({ 1 }, {}, view.Size, false);
            RUNNER_CHECK(scene.Render(view, true));
            RUNNER_CHECK((events == std::vector{ 2, 1, 3, -2, -1, -3 }));
            scene.Detach(before);
            scene.Detach(before);
            replacement.Foreign = before.Object;
            title.Foreign = after.Object;
            events.clear();
            RUNNER_CHECK(scene.Attach(replacement, 1));
            RUNNER_CHECK(scene.Render(view, false));
            RUNNER_CHECK((events == std::vector{ 1, 3, 4, -1, -3, -4 }));
            RUNNER_CHECK(before.Object.Slot == replacement.Object.Slot);
            RUNNER_CHECK(before.Object.Generation != replacement.Object.Generation);
            RUNNER_CHECK(before.Valid && title.Valid && after.Valid && replacement.Valid);
            scene.Detach(after);
            scene.Detach(replacement);
            RUNNER_CHECK(!scene.HasOtherProducer(graphics::Viewmodel, title));
            renderer.EndPass();
        });
    }
}
