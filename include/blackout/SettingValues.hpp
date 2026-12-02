#pragma once
#include <cstddef>

namespace blackout
{
    struct SettingValues
    {
        void (*Value)(int control, int step, char* text, std::size_t size);
        void (*Reset)();

        void value(int control, int step, char* text, std::size_t size) const
        {
            Value(control, step, text, size);
        }

        void reset() const
        {
            Reset();
        }
    };
}
