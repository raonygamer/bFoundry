#include <blackout/ui/options/OptionLayout.hpp>

#include <blackout/apt/AptValue.hpp>

namespace blackout::ui::options
{
    // As the movies lay them out (USA default.xbe's OptionsMenuXbox and PauseMenuOptionXbox).
    const OptionLayout OptionLayout::Title = {
        "OptionsMenuXbox",
        "TextAnim",
        "controllerButton",
        "ControllerSetup_Text",
        "_level4.Main.TextAnim.ControllerSetup_Text",
        .9f,
        25.f,
        245.f,
        { { { "ControllerSetup_Text" }, { "SoundSetup_Text" }, { "PictureSetup_Text" }, { "Playerprofile_Text" } } },
        4,
    };

    const OptionLayout OptionLayout::Pause = {
        "PauseMenuOptionXbox",
        "",
        "toggleCrouchButton",
        "ToggleCrouch",
        "_level4.Main.ToggleCrouch",
        1.f,
        27.f,
        343.55f,
        { { { "ToggleCrouch", "ToggleCrouchOn_Text", "ToggleCrouchOff_Text" }, { "InvertLook", "InvertLookOn_Text", "InvertLookOff_Text" }, { "Vibration", "VibrationOn_Text", "VibrationOff_Text" }, { "SFXVolume", "Sound_Volume" }, { "MusicVolume", "Music_Volume" } } },
        5,
    };

    const OptionLayout* OptionLayout::find(std::string_view page) noexcept
    {
        for (const OptionLayout* layout : { &Title, &Pause })
        {
            if (apt::sameName(page, layout->Page))
            {
                return layout;
            }
        }
        return nullptr;
    }
}
