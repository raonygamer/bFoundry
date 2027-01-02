#include <foundry/graphics/SceneAPI.hpp>

#include <foundry/graphics/Composition.hpp>
#include <foundry/graphics/FilterStack.hpp>
#include <foundry/mods/ModSession.hpp>

#include <memory>
#include <vector>

namespace foundry::graphics
{
    namespace
    {
        /// Registration storage lives until the module has finished unloading.
        struct Registrations
        {
            Composition& Scene;                   ///< Renderer-owned services.
            std::vector<Producer*> Producers;     ///< Attached geometry callbacks.
            std::vector<FilterProvider*> Filters; ///< Attached filter callbacks.
            bool Closed = false;                  ///< Prevent registration from shutdown callbacks.

            /// @param scene Session composition.
            explicit Registrations(Composition& scene) :
                Scene(scene)
            {
            }

            /// Withdraw callbacks before freeing provider state.
            void Close()
            {
                Closed = true;
                for (auto it = Filters.rbegin(); it != Filters.rend(); ++it)
                    Scene.GetFilters().Detach(**it);
                for (auto it = Producers.rbegin(); it != Producers.rend(); ++it)
                    Scene.Detach(**it);
            }

            /// @tparam T Producer or filter provider.
            /// @param list Registrations belonging to this activation.
            /// @param source Borrowed callback owner.
            /// @param target Subsystem accepting the callback.
            /// @param args Registration parameters.
            /// @return One on success.
            template <class T>
            std::uint32_t Attach(std::vector<T*>& list, T* source, auto& target, auto... args) noexcept
            {
                if (!source || Closed)
                    return 0;
                try
                {
                    list.push_back(source);
                    if (target.Attach(*source, args...))
                        return 1;
                    list.pop_back();
                }
                catch (...)
                {
                    // A partial registration stays owned until Close.
                }
                return 0;
            }
        };
    }

    void SceneAPI::Install(mods::ModSession& session, Composition& scene)
    {
        auto state = std::make_shared<Registrations>(scene);
        const SceneAPI table = {
            state.get(),
            [](void* owner, Producer* producer, std::int32_t order, const Identifier* views, std::uint32_t count) noexcept
        {
            auto& registrations = *static_cast<Registrations*>(owner);
            return registrations.Attach(registrations.Producers, producer, registrations.Scene, order, std::span(views, count));
        },
            [](void* owner, FilterProvider* filters, std::int32_t order) noexcept
        {
            auto& registrations = *static_cast<Registrations*>(owner);
            return registrations.Attach(registrations.Filters, filters, registrations.Scene.GetFilters(), order);
        }
        };
        session.Provide(std::make_shared<SceneAPI>(table), [state]
        {
            state->Close();
        });
    }
}
