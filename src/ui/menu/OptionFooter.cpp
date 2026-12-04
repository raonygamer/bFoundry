#include "OptionFooter.hpp"
#include <bit>
#include <blackout/GamepadPrompts.hpp>
#include <blackout/InputPolling.hpp>
#include <blackout/KeyboardBindings.hpp>
#include <blackout/MenuGlyphs.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/PreferenceStrings.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceRef.hpp>

namespace ui
{
    namespace
    {
        // between the legend's rows, in movie units
        constexpr float s_RowPitch = 28.f;
    }

    OptionFooter::Result OptionFooter::tick(const blackout::ModAPI& api, const blackout::MenuScript& script, const blackout::OptionActions* actions, bool details)
    {
        using namespace blackout;
        using namespace blackout::movie;
        const auto main = script.member(script.Root, "Main");
        ClipHandle legend(script.member(main, "BackPrompt"));
        if (!legend)
            return Result::Idle;
        ClipHandle anchor(script.member(legend.address(), "Text"));
        if (!anchor || !character(anchor))
            return Result::Idle;
        ServiceRef<KeyboardHardware> keyboard(api, KeyboardHardwareService);
        if (!keyboard)
            return Result::Idle;
        const char* names[]{ "BO_Apply", "BO_Defaults" };
        if (legend != m_Legend || script.member(legend.address(), names[0]) != m_Items[0].Clip.address())
        {
            m_Items = {};
            ServiceRef<PreferenceStrings> prefs(api, PreferenceStringsService);
            for (std::size_t i = 0; i < m_Items.size(); ++i)
            {
                auto& item = m_Items[i];
                item.Clip = ClipHandle(script.member(legend.address(), names[i]));
                if (!item.Clip)
                    item.Clip = ClipHandle(script.duplicateClip(legend.address(), "_level4.Main.BackPrompt.Text", names[i], i ? "311" : "310"));
                if (!character(item.Clip))
                    return Result::Idle;
                item.Clip->Data->Flags &= ~PlayingFlag;
                item.Field = script.bindText(item.Clip.address(), nullptr, i ? "$BO_OPTION_DEFAULTS" : "$BO_OPTION_APPLY");
                if (!item.Field)
                    return Result::Idle;
                char keyName[32]{};
                if (prefs)
                    prefs->read(i ? "menu_defaults_key" : "menu_apply_key", keyName);
                item.Key = keyboard->code(keyName);
                if (item.Key <= 0)
                    item.Key = i ? 'R' : 'F';
            }
            m_Legend = legend;
        }
        ServiceRef<GamepadBindings> mapping(api, GamepadBindingsService);
        ServiceRef<GamepadPrompts> controller(api, GamepadPromptsService);
        ServiceRef<InputPolling> ports(api, InputPollingService);
        ServiceRef<PointerInput> pointer(api, PointerInputService);
        ServiceRef<MenuGlyphs> glyphs(api, MenuGlyphsService);
        const auto buttons = ports ? ports->read(0).Physical : GamepadButtons{};
        const auto layout = mapping ? mapping->layout() : GamepadLayout{};
        auto result = Result::Idle;
        for (std::size_t i = 0; i < m_Items.size(); ++i)
        {
            const auto command = static_cast<OptionCommand>(i);
            const bool offersPage = details && command == OptionCommand::Apply;
            auto& item = m_Items[i];
            const char* label = offersPage ? "blackout-interface/settings" : nullptr;
            if (!offersPage && actions)
                label = actions->label(command);
            showClip(item.Clip, label && *label);
            if (!label || !*label)
            {
                // a press that began while the prompt was hidden does not count
                item.Held = true;
                continue;
            }
            const bool enabled = offersPage || actions->enabled(command);
            item.Clip->Transform = anchor->Transform;
            item.Clip->Transform.X += 110.f;
            item.Clip->Transform.Y -= i ? 0.f : s_RowPitch;
            item.Clip->Colours[0] = std::bit_cast<std::uint32_t>(enabled ? 1.f : .45f);
            script.writeText(item.Field, label, true);
            const int logical = 2 + int(i);
            const int physical = layout.physical(logical);
            const bool pressed = physical < 8 ? buttons.Analog[physical] > 32 : (buttons.Digital & (1u << (physical - 8))) != 0;
            const bool held = keyboard->held(item.Key) || pressed;
            if (enabled && held && !item.Held)
            {
                if (offersPage)
                    result = Result::Details;
                else if (actions->invoke(command))
                {
                    if (ServiceRef<PreferenceFile> file(api, PreferenceFileService); file)
                        file->save();
                    script.changeSound();
                    result = Result::Invoked;
                }
            }
            item.Held = held;
            if (glyphs)
            {
                if (controller && pointer && !pointer->keyboardActive())
                    glyphs->place(script.CPU, item.Clip.address(), controller->physical(physical).Icon);
                else if (const auto key = keyboard->label(item.Key))
                    glyphs->place(script.CPU, item.Clip.address(), (std::string("K:") + key).c_str());
            }
        }
        return result;
    }
}
