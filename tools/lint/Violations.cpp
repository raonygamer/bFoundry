// One breach of each check in .clang-tidy, each marked with the check it must raise:
// bash tools/lint.sh --self-test runs them, so that a check that stops matching fails the
// lint rather than passing everything. Not built.
#include "include/foundry/Unexported.hpp"

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Padding.hpp>
#include <foundry/ui/scene/Node.hpp>

#include <bjit/guest/Memory.hpp>

#include <cstdint>

#include <unistd.h> // expect: portability-restrict-system-includes

namespace foundry::lint
{
    struct Layout
    {
        Padding<4> Gap;                             // expect: custom-padding-name
        bjit::guest::Pointer32<std::uint32_t> Next; // expect: custom-pointer32
        std::uint32_t hudColour;                    // expect: readability-identifier-naming
        std::uint32_t HudColour;                    // expect: custom-acronym-case
        static std::uint32_t counter;               // expect: custom-public-static-member-name
    };

    std::uint32_t Layout::counter = 0; // expect: custom-public-static-member-name

    std::uint32_t counted = 0; // expect: custom-static-storage-name

    int pick(int value)
    {
        constexpr int limit = 2;                         // expect: readability-identifier-naming
        return value < limit ? (value < 0 ? -1 : 0) : 1; // expect: custom-chained-conditional
    }

    std::uint32_t read(bjit::guest::Address base)
    {
        const GPointer<const std::uint32_t> field(base + 0x10); // expect: custom-address-arithmetic
        return *field;
    }

    void call(bjit::guest::Address address)
    {
        const GFunction<void()> function(address); // expect: custom-raw-function-address
        function();
    }

    void report(int count)
    {
        std::uint32_t total{ 0 };                                       // expect: text-braced-initialization
        Logger::info("loaded {} mods", count);                          // expect: text-log-tag
        Logger::info("mods: {} loaded from the folder", count + total); // expect: text-log-prose
    }

    void place(ui::scene::Layout& layout)
    {
        layout.Absolute = true; // expect: custom-layout-absolute
    }
}
