#include <foundry/interface/HUDPlacement.hpp>
#include <runner/tests/Suite.hpp>

#include <optional>

/// @return Zero when the last temporary view releases the HUD to the user's current setting.
static int Run()
{
    using namespace foundry::interface;
    bool userHidden = false;
    HUDPlacement hud;
    hud.SetHidden([&]
    {
        return userHidden;
    });
    if (hud.IsHidden())
        return 1;
    std::optional<HUDSuppression> first(std::in_place);
    if (!hud.IsHidden())
        return 2;
    {
        const HUDSuppression second;
        first.reset();
        if (!hud.IsHidden())
            return 3;
        userHidden = true;
    }
    if (!hud.IsHidden())
        return 4;
    first.emplace();
    userHidden = false;
    if (!hud.IsHidden())
        return 5;
    first.reset();
    return hud.IsHidden() ? 6 : 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
