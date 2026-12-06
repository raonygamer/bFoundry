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
        "$FE_OPTIONS",
        "",
        8,
        0,
        nullptr,
        false,
        122,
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
        "$FE_OPTIONS",
        "",
        8,
        0,
        nullptr,
        false,
        8,
    };

    // USA default.xbe's PictureSetupXbox: its one row, the gamma's label, button and slider,
    // and the calibration picture beside it, are hidden; the runtime's rows take the row's
    // place and end above the page's prompts, as Blackout Legacy laid them.
    const OptionLayout OptionLayout::Picture = {
        "PictureSetupXbox",
        "TextAnim",
        "gammaButton",
        "Gamma_Text",
        "_level4.Main.TextAnim.Gamma_Text",
        0.f,
        26.f,
        285.f,
        { { { "Gamma_Text", "Gamma_Level" } } },
        1,
        "",
        "SelectPrompt",
        8,
        105,
        &Title,
    };

    // USA default.xbe's SoundSetupXbox: its rows, the sound and music volumes' labels and
    // sliders, the soundtrack and the play mode, stay, and the runtime's follow them, as
    // Blackout Legacy laid them.
    const OptionLayout OptionLayout::Sound = {
        "SoundSetupXbox",
        "TextAnim",
        "",
        "SFXVolume_Text",
        "_level4.Main.TextAnim.SFXVolume_Text",
        0.f,
        0.f,
        285.f,
        { { { "SFXVolume_Text", "Sound_Volume" }, { "MusicVolume_Text", "Music_Volume" }, { "SoundtrackButton" }, { "PlayModeButton" } } },
        4,
        "",
        "",
        8,
        0,
        &Title,
        true,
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
