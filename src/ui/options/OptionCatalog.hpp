#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <variant>
#include <vector>

namespace blackout::ui::options
{
    // One row of an options page: a setting the player changes with left and right, or
    // with a press. Its getter and setter are the feature's own, and run on the title's
    // thread, from the front end's update. Its label and value show as text in the language
    // shown: a key's text, or English text with the phrases the translations have.
    class OptionRow
    {
    public:
        // On or off; a press, left or right turns it.
        static OptionRow toggle(std::string label, std::function<bool()> read, std::function<void(bool)> write);

        // A whole number from least to most, in steps of step, shown with unit after it.
        static OptionRow range(std::string label, std::int32_t least, std::int32_t most, std::int32_t step, std::string unit, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write);

        // One of names, by its index; left and right go round them, as a press goes on.
        static OptionRow choice(std::string label, std::vector<std::string> names, std::function<std::int32_t()> read, std::function<void(std::int32_t)> write);

        // A value of the feature's own: value shows it, step(-1 or 1) changes it with left
        // and right, and press with a press; each returns whether it changed.
        static OptionRow custom(std::string label, std::function<std::string()> value, std::function<bool(int)> step, std::function<bool()> press);

        const std::string& label() const noexcept
        {
            return m_Label;
        }

        // The value as the row shows it.
        std::string value() const;

        // Left (direction -1) or right (1); whether the value changed.
        bool step(int direction);

        // A press; whether the value changed.
        bool press();

    private:
        struct Toggle
        {
            std::function<bool()> Read;
            std::function<void(bool)> Write;
        };

        struct Range
        {
            std::int32_t Least, Most, Step;
            std::string Unit;
            std::function<std::int32_t()> Read;
            std::function<void(std::int32_t)> Write;
        };

        struct Choice
        {
            std::vector<std::string> Names;
            std::function<std::int32_t()> Read;
            std::function<void(std::int32_t)> Write;
        };

        struct Custom
        {
            std::function<std::string()> Value;
            std::function<bool(int)> Step;
            std::function<bool()> Press;
        };

        using Kind = std::variant<Toggle, Range, Choice, Custom>;

        OptionRow(std::string label, Kind kind);

        std::string m_Label;
        Kind m_Kind;
    };

    // A page of options, as an entry of the game's options menu opens it.
    struct OptionPage
    {
        // Its entry's label and the page's title, in the menus' capitals.
        std::string Title;
        std::vector<OptionRow> Rows;
        // Runs as the page closes, to keep what changed.
        std::function<void()> Closed;
    };

    // The pages the options menu adds, in the order of their entries. Filled before the
    // title runs; read on the title's thread after.
    class OptionCatalog
    {
    public:
        void add(OptionPage page);

        std::span<OptionPage> pages() noexcept
        {
            return m_Pages;
        }

    private:
        std::vector<OptionPage> m_Pages;
    };
}
