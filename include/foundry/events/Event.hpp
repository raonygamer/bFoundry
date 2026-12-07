#pragma once

#include <foundry/Export.hpp>

#include <string_view>

namespace foundry::events
{
    // Something that happened, which EventBus hands to those who subscribed to its name.
    // An event names itself: the runtime's names start with "foundry.", a mod's with its
    // ID, as "my-mod.reloaded", and a name stands for one type, which its handlers are
    // given. An event is made through EventOf, which takes the name from its type.
    class FOUNDRY_API Event
    {
    public:
        virtual ~Event() = default;

        virtual std::string_view name() const noexcept = 0;

    protected:
        Event() = default;
        Event(const Event&) = default;
        Event& operator=(const Event&) = default;
    };

    // An event named by its type's Name, as
    //
    //     struct Reloaded : foundry::events::EventOf<Reloaded>
    //     {
    //         static constexpr std::string_view Name = "my-mod.reloaded";
    //     };
    template <typename Derived>
    class EventOf : public Event
    {
    public:
        std::string_view name() const noexcept final
        {
            return Derived::Name;
        }
    };
}
