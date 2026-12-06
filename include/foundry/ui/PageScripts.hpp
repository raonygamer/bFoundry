#pragma once

#include <foundry/Export.hpp>

#include <foundry/fixes/FrontEndLayout.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace foundry::ui
{
    class FrameEnd;
    class FrontEndUpdate;

    // What the front end's pages' scripts do to the game, for code that stands in for a
    // page: calling the natives the page groups register, reading and writing the variables
    // they bind, and asking for another page. Each goes through the game's own tables as
    // the scripts' would, so that the game runs it as it runs theirs; see docs/apt.md.
    //
    // The front end exists only outside missions: there, available() is false and each
    // call does nothing. On the title's thread.
    class FOUNDRY_API PageScripts
    {
    public:
        // An integer, a float or text, as the variables hold them.
        using Value = std::variant<std::int32_t, float, std::string>;

        // The longest name, parameter or text value the game's buffers take.
        static constexpr std::size_t MaxLength = 31;

        // Calls run from frontEnd's update; frameEnd drops those left when the front end
        // goes.
        PageScripts(FrontEndUpdate& frontEnd, FrameEnd& frameEnd);
        PageScripts(const PageScripts&) = delete;
        PageScripts& operator=(const PageScripts&) = delete;

        // Whether the front end runs.
        bool available() const noexcept;

        // The page shown, by its movie's name, as "MainMenu"; empty where none is.
        std::string page() const;

        // Asks the front end for a transition to page, as a page's script does with
        // FETargetPage and FEChangePage. False where page's name is empty or too long, or
        // the front end does not run.
        bool open(std::string_view page);

        // Whether a page group has registered a native of that name now.
        bool registered(std::string_view native) const;

        // Calls a native, as a page's script does with FEFunctionName, FEFunctionParam1 to 3
        // and FEFunctionTrigger. The front end runs one a frame, in its update, after the
        // ones called before it; a page's script that calls one in the same frame can
        // replace it. A parameter is UTF-8, cut to MaxLength bytes as the game's setter cuts
        // it. False, and nothing is called, where the native is not registered now, where
        // there are more than three parameters, or where the name is longer than MaxLength
        // or not ASCII.
        bool call(std::string_view native, std::initializer_list<std::string_view> parameters = {});

        // An extern variable, by the name a page's script uses, as "FEDifficulty" or
        // "HUDAmmo": none where no page group has bound it.
        std::optional<Value> variable(std::string_view name) const;

        // Sets an extern variable as a page's script does, converted to the variable's
        // type as the game's setter converts it: text to a number as atoi and atof read it,
        // a number to text, and text cut to MaxLength. False where it is not bound.
        bool setVariable(std::string_view name, const Value& value);

        // A string the game sets for pages' text, which a text field shows by '&' and its
        // name, as "FE_CURRENTOBJECTIVE": none where no page group has made it.
        static std::optional<std::string> string(std::string_view name);

        // The game's string a text field shows by '$' and its name, as "FE_OPTIONS", in the
        // language shown: none where the string table has no such string.
        static std::optional<std::string> gameString(std::string_view name);

    private:
        struct Call
        {
            std::string Native;
            std::array<std::string, fixes::layout::FrontEnd::ParameterCount> Parameters = {};
        };

        static fixes::layout::ExternVariable* find(fixes::layout::FrontEnd& frontEnd, std::string_view name) noexcept;
        void run(fixes::layout::FrontEnd& frontEnd);

        std::deque<Call> m_Calls;
    };
}
