#pragma once

#include <foundry/Export.hpp>

#include <string_view>

/// Events the runtime and the mods publish to each other by name, and the bus that carries them.
namespace foundry::events
{
    /// Something that happened, which EventBus hands to those who subscribed to its name.
    ///
    /// An event names itself: the runtime's names start with "foundry.", a mod's with its ID, as
    /// "my-mod.reloaded", and a name stands for one type, which its handlers are given. An event is
    /// made through EventOf, which takes the name from its type.
    ///
    /// @see EventOf
    /// @see EventBus
    class FOUNDRY_API Event
    {
    public:
        /// Destroys the concrete payload through an event pointer.
        virtual ~Event() = default;

        /// The name its handlers subscribed to.
        ///
        /// @return The name, which stays valid as long as the program does.
        virtual std::string_view GetName() const noexcept = 0;

    protected:
        /// Leaves the event name and payload to the derived type.
        Event() = default;
        /// Copies the event, for its derived type's own copy.
        Event(const Event&) = default;
        /// Copies the event, for its derived type's own copy.
        ///
        /// @return This event.
        Event& operator=(const Event&) = default;
    };

    /// An event named by its type's Name.
    ///
    /// @code
    /// struct Reloaded : foundry::events::EventOf<Reloaded>
    /// {
    ///     static constexpr std::string_view Name = "my-mod.reloaded";
    /// };
    /// @endcode
    ///
    /// @tparam Derived The event's own type, which declares a static `Name` convertible to
    ///                 std::string_view.
    template <typename Derived>
    class EventOf : public Event
    {
    public:
        /// The name its handlers subscribed to: Derived::Name.
        ///
        /// @return Derived::Name.
        std::string_view GetName() const noexcept final
        {
            return Derived::Name;
        }
    };
}
