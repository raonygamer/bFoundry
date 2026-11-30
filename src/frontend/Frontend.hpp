#pragma once
#include <blackout/ModAPI.hpp>

namespace presentation {
class Frontend {
public:
    static bool publish(const blackout::ModAPI& api, const char* directory);
};
}
