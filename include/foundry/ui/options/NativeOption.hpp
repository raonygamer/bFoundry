#pragma once

#include <foundry/black/FrontEnd.hpp>

#include <string>

namespace foundry::ui::options
{
    /// A script binding in the current front-end group, resolved at the time of use.
    ///
    /// @note The title looks up natives by hash at 0x112F30. The options and pause groups
    ///       install different functions under the same names.
    class FOUNDRY_API NativeOption
    {
    public:
        /// Caches a key without retaining the game's page group.
        ///
        /// @param name Script name as registered by the game.
        explicit NativeOption(std::string_view name);

        /// Checks whether the current group can accept this action.
        ///
        /// @return False without a live function or while the script owns the parameter buffer.
        bool Available() const;

        /// Runs a registered callback on the title thread.
        ///
        /// @param number First parameter, an absolute value or a control index.
        /// @param step Second parameter for signed adjustments.
        /// @return False if the front end has withdrawn the binding or its buffer is occupied.
        bool Call(int number = 0, int step = 0) const;

        /// Runs a native with a text argument in the movie's first parameter.
        ///
        /// @param argument Null-free parameter name fitting the game's buffer.
        /// @return False if the binding, parameter or buffer is unavailable.
        bool Call(std::string_view argument) const;

        /// Schedules an action which may unload its calling page.
        ///
        /// @note At 0x12465C the title consumes FEFunctionTrigger after the page update. ClosePauseMenu,
        ///       RestartLevel and QuitLevel unload the movie while running.
        /// @param name Registered native name, without parameters.
        /// @return False for an invalid name, unavailable action or occupied request slot.
        static bool Queue(std::string_view name);

        /// Schedules a page-changing action with one integer parameter.
        ///
        /// @param name Registered native name.
        /// @param value Absolute value for FEFunctionParam1.
        /// @return False if the name, action or parameter buffer is unavailable.
        static bool Queue(std::string_view name, int value);

        /// Schedules a page-changing action with a single text parameter.
        ///
        /// @param name Registered native name.
        /// @param text Null-free UTF-8 value for FEFunctionParam1.
        /// @return Whether the value fit and the game accepted the request.
        static bool Queue(std::string_view name, std::string_view text);

        /// Reads an unprefixed narrow string from the active group's other variables.
        ///
        /// @param key Hash including the Str_ prefix.
        /// @return Owned string, empty when not bound.
        static std::string String(std::uint32_t key);

        /// Schedules an action whose choice is carried in a bound integer instead of a parameter.
        ///
        /// @param name Group callback receiving the choice after the page update.
        /// @param key Full name hash of the integer in the current front end group.
        /// @param value Index to store only if the callback could be queued.
        /// @return Whether both the request and selection were accepted.
        static bool QueueSelection(std::string_view name, std::uint32_t key, std::int32_t value);

        /// Reads a named integer in the current script group.
        ///
        /// @param key Name hash including the FE prefix.
        /// @return Borrowed value or null for an inactive binding.
        static GPointer<const std::int32_t> Integer(std::uint32_t key);

        /// Copies a caption from the group's wide string table.
        ///
        /// @param key Name hash without the ampersand used by the movie.
        /// @return Current display value, empty for an inactive binding.
        static std::string Text(std::uint32_t key);

    private:
        /// Looks up a function in the live group.
        ///
        /// @param front Owner of the native table.
        /// @return Title function accepting FEFunctionParam1 or null.
        GFunction<void(GPointer<const char>)> Find(const black::FrontEnd& front) const;

        std::uint32_t hash; ///< Registered name hash.
    };
}
