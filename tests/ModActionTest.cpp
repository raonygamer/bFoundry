#include <foundry/input/controls/Bindings.hpp>
#include <foundry/input/controls/ModAction.hpp>
#include <foundry/settings/Settings.hpp>
#include <runner/tests/Suite.hpp>

#include <cstdio>
#include <cstdlib>

namespace
{
    /// Reports the first failed input contract even in release builds.
    ///
    /// @param condition Expected result.
    /// @param message Description of the contract.
    void Check(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "mod input: %s\n", message);
            throw runner::tests::Failure{};
        }
    }
}

/// Exercises local action registration, remapping and ownership of a physical press.
///
/// @return Success once all checks pass.
static int Run()
{
    using namespace foundry::input;
    foundry::Settings settings("");
    const ModAction::Binding defaults = { "example/peek", DesktopKeys::Code("Q"), 10 };
    {
        ModAction action(settings, "example", "peek", defaults);
        Check(ModAction::GetBindings().size() == 1 && ModAction::GetKey(0) == defaults.Key, "action appears with defaults");
        foundry::host::ControllerPad report = {};
        report.Buttons = 4;
        action.SetActive(false);
        ModAction::Filter(nullptr, report, true);
        Check(report.Buttons == 4 && !action.IsHeld(), "ordinary button survives outside context");
        action.SetActive(true);
        ModAction::Filter(nullptr, report, true);
        Check(report.Buttons == 0 && action.IsHeld(), "claimed before remapping");
        action.SetActive(false);
        report.Buttons = 4;
        ModAction::Filter(nullptr, report, true);
        Check(report.Buttons == 0 && !action.IsHeld(), "context change cannot create a second press");
        ModAction::Filter(nullptr, report, true);
        report.Buttons = 4;
        ModAction::Filter(nullptr, report, true);
        Check(report.Buttons == 4, "release restores normal use");
        ModAction::SetKey(0, keys::D);
        ModAction::SetButton(0, 3);
        action.SetActive(true);
        report.Analog[3] = 64;
        ModAction::Filter(nullptr, report, false);
        Check(report.Analog[3] == 64 && !action.IsHeld(), "menus keep their controls");
        ModAction::Filter(nullptr, report, true);
        Check(report.Analog[3] == 0 && action.IsHeld(), "analog binding is consumed");
        ModAction::Filter(nullptr, report, true);
        Check(!action.IsHeld(), "neutral report clears held state");
    }
    Check(ModAction::GetBindings().empty(), "unload withdraws rows");
    ModAction reloaded(settings, "example", "peek", defaults);
    ModAction independent(settings, "second", "peek", defaults);
    Check(ModAction::GetKey(0) == keys::D && ModAction::GetButton(0) == 3, "saved bindings survive reload");
    Check(ModAction::GetKey(1) == defaults.Key && ModAction::GetButton(1) == 10, "settings are isolated by mod");
    ModAction::SetButton(0, -1);
    ModAction::Reset(true);
    Check(ModAction::GetKey(0) == defaults.Key && ModAction::GetButton(0) == -1, "keyboard reset leaves controller alone");
    ModAction::Reset(false);
    Check(ModAction::GetButton(0) == 10, "controller reset");

    std::int32_t button = 0;
    bool cancel = false;
    Bindings bindings(settings, [&]
    {
        return button;
    }, [&]
    {
        return cancel;
    });
    GamepadCapture capture;
    Check(bindings.TakeButton(capture) == -1, "ignore confirm press");
    button = -1;
    Check(bindings.TakeButton(capture) == -1 && capture.Armed, "release arms capture");
    button = 8;
    Check(bindings.TakeButton(capture) == 8 && bindings.GetLayout().IsOriginal(), "capture without swapping title controls");
    Check(bindings.TakeButton(capture) == -1 && !capture.Done, "one press per capture");
    button = -1;
    Check(bindings.TakeButton(capture) == -1 && capture.Done, "release returns to menu");
    capture = {};
    cancel = true;
    Check(bindings.TakeButton(capture) == -1 && capture.Done, "cancel captures nothing");
    return EXIT_SUCCESS;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
