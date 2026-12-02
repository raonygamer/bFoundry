#include "OptionLayout.hpp"
#include <cstring>

namespace ui
{
    const OptionLayout OptionLayout::Title{
        "OptionsMenuXbox", "TextAnim", "controllerButton", "ControllerSetup_Text", "_level4.Main.TextAnim.ControllerSetup_Text", .9f, 25.f, 245.f, { "ControllerSetup_Text", "SoundSetup_Text", "PictureSetup_Text", "Playerprofile_Text" }, 122
    };
    const OptionLayout OptionLayout::Pause{
        "PauseMenuOptionXbox", nullptr, "toggleCrouchButton", "ToggleCrouch", "_level4.Main.ToggleCrouch", 1.f, 27.f, 343.55f, { "ToggleCrouch", "ToggleCrouchOn_Text", "ToggleCrouchOff_Text", "InvertLook", "InvertLookOn_Text", "InvertLookOff_Text", "Vibration", "VibrationOn_Text", "VibrationOff_Text", "SFXVolume", "Sound_Volume", "MusicVolume", "Music_Volume" }, 8
    };

    std::uint32_t OptionLayout::buttonFor(const blackout::MenuScript& script, const char* name, std::uint32_t label) const
    {
        if (name)
            return script.member(script.Root, name);
        const auto first = script.member(script.Root, FirstButton);
        auto button = first;
        for (std::size_t i = 0; button && i < Stock.size(); ++i)
        {
            if (script.member(button, "movieClip") == label)
                return button;
            button = script.member(button, "buttonDown");
            if (button == first)
                break;
        }
        return 0;
    }

    const OptionLayout* OptionLayout::find(const char* page)
    {
        if (page)
            for (auto layout : { &Title, &Pause })
                if (!_stricmp(page, layout->Page))
                    return layout;
        return nullptr;
    }
}
