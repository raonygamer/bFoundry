#include "OptionLayout.hpp"
#include <cstring>

namespace ui
{
    const OptionLayout OptionLayout::Title{
        "OptionsMenuXbox", "TextAnim", "controllerButton", "ControllerSetup_Text", "_level4.Main.TextAnim.ControllerSetup_Text", .9f, 25.f, 185.f, 1.1f, 301.f, { 1.f, 245.f, 445.f, -5.f }, { "ControllerSetup_Text", "SoundSetup_Text", "PictureSetup_Text", "Playerprofile_Text" }, 122
    };
    const OptionLayout OptionLayout::Pause{
        "PauseMenuOptionXbox", nullptr, "toggleCrouchButton", "ToggleCrouch", "_level4.Main.ToggleCrouch", 1.f, 27.f, 245.f, 1.f, 216.f, { 1.4f, 343.55f, 443.55f, 168.35f }, { "ToggleCrouch", "ToggleCrouchOn_Text", "ToggleCrouchOff_Text", "InvertLook", "InvertLookOn_Text", "InvertLookOff_Text", "Vibration", "VibrationOn_Text", "VibrationOff_Text", "SFXVolume", "Sound_Volume", "MusicVolume", "Music_Volume" }, 8
    };
    const OptionLayout* OptionLayout::find(const char* page)
    {
        if (page)
            for (auto layout : { &Title, &Pause })
                if (!_stricmp(page, layout->Page))
                    return layout;
        return nullptr;
    }
}
