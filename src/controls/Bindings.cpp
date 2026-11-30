#include "Bindings.hpp"
#include <blackout/ModAPI.hpp>
#include "mods/services/Providers.hpp"
#include <string_view>

namespace input {
void Bindings::remap(const char* bindings, const uint8_t* analog, uint16_t buttons, uint8_t* out, uint16_t* digital) {
    constexpr std::string_view physical = "0123456789abcdef";
    *digital = 0;
    for (int i = 0; i < 16; ++i) {
        auto source = physical.find(bindings[i]);
        auto pressure = source < 8 ? analog[source] : uint8_t(((buttons >> (source - 8)) & 1) * 255);
        if (i < 8) out[i] = pressure;
        else if (pressure >= 32) *digital |= uint16_t(1u << (i - 8));
    }
}

bool Bindings::publish(const blackout::ModAPI& api, const char*) {
    static constexpr mods::ControlBindings s_Bindings{remap};
    return api.publishService("input.bindings.1", &s_Bindings);
}
}
