#pragma once
#include <blackout/ModAPI.hpp>

namespace input {
class Bindings {
public:
    static bool publish(const blackout::ModAPI& api, const char* directory);
private:
    static void remap(const char* bindings, const uint8_t* analog, uint16_t buttons, uint8_t* out, uint16_t* digital);
};
}
