#include "ButtonPrompts.hpp"
#include <blackout/ModAPI.hpp>
#include <blackout/PresentationServices.hpp>
#include <cctype>
#include <string>

namespace presentation
{
    int ButtonPrompts::legend(const char* label)
    {
        std::string id(label);
        for (char& c : id) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (id.find("back") != id.npos || id.find("cancel") != id.npos || id.starts_with("rc_p1"))
            return 1;
        if (id.find("confirm") != id.npos || id.find("accept") != id.npos || id.starts_with("rc_p0"))
            return 0;
        if (id.find("start") != id.npos)
            return 12;
        if (id.find("select") != id.npos || id.find("navigate") != id.npos)
            return 8;
        return -1;
    }

    bool ButtonPrompts::publish(const blackout::ModAPI& api, const char*)
    {
        static constexpr mods::PromptPolicy s_Policy{ legend };
        return api.publishService("input.prompts.1", &s_Policy);
    }
}
