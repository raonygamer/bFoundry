#include <foundry/input/controls/Chord.hpp>

#include <algorithm>

namespace foundry::input
{
    KeyChord KeyChord::Parse(std::string_view text) noexcept
    {
        KeyChord result;
        for (auto& part : result.Parts)
        {
            const auto next = text.find('+');
            part = DesktopKeys::Code(text.substr(0, next));
            if (!part)
                return {};
            if (next == std::string_view::npos)
                return result.Mask().any() ? result : KeyChord();
            text.remove_prefix(next + 1);
        }
        return {};
    }

    std::string KeyChord::Text(const DesktopKeys* labels) const
    {
        std::string text;
        for (auto key : Parts)
        {
            if (!key)
                break;
            if (!text.empty())
                text += labels ? " + " : "+";
            if (labels)
                text += key == keys::Escape ? "Esc" : labels->Label(key);
            else
                text += DesktopKeys::Name(key);
        }
        return text;
    }

    KeyMask KeyChord::Mask() const noexcept
    {
        KeyMask mask;
        bool ended = false;
        for (auto code : Parts)
        {
            if (!code)
            {
                ended = true;
                continue;
            }
            if (ended || code >= mask.size() || mask[code])
                return {};
            mask[code] = true;
        }
        if ((mask[keys::Shift] && (mask[keys::LeftShift] || mask[keys::RightShift])) ||
            (mask[keys::Control] && (mask[keys::LeftControl] || mask[keys::RightControl])) ||
            (mask[keys::Alt] && (mask[keys::LeftAlt] || mask[keys::RightAlt])))
            return {};
        return mask;
    }

    unsigned KeyChord::Size() const noexcept
    {
        return static_cast<unsigned>(std::ranges::find(Parts, 0u) - Parts.begin());
    }

    bool KeyChord::HasMouse() const noexcept
    {
        return std::ranges::any_of(Parts, DesktopKeys::IsMouse);
    }

    bool KeyCapture::Update(const KeyMask& keys) noexcept
    {
        if (keys.none())
        {
            armed = true;
            return cancelled || overflow || chord.Parts.front() != 0;
        }
        if (!armed || cancelled || overflow)
            return false;
        if (keys[keys::Escape])
        {
            cancelled = true;
            chord = {};
            return false;
        }
        if (keys.count() > ChordLimit)
        {
            overflow = true;
            chord = {};
            return false;
        }
        const auto previous = chord.Mask();
        if ((previous & keys) != previous)
            return false;
        auto count = chord.Size();
        const auto append = [&](KeyCode code)
        {
            if (keys[code] && !previous[code])
                chord.Parts[count++] = code;
        };
        for (auto code : { keys::Control, keys::Shift, keys::Alt })
            append(code);
        for (KeyCode code = 1; code < keys::Shift; ++code)
            append(code);
        return false;
    }

    bool ButtonCapture::Update(std::uint32_t device, ButtonMask down, bool cancel, std::chrono::steady_clock::time_point now) noexcept
    {
        if (cancel || (connection && device != connection))
        {
            chord = 0;
            cancelled = true;
        }
        if (cancelled || invalid)
            return !down && !cancel;
        if (!connection)
        {
            if (!down)
                connection = device;
            return false;
        }
        if (!down)
            return chord != 0;
        if (!ValidButtons(down))
        {
            invalid = true;
            chord = 0;
            return false;
        }
        if (!chord)
            began = now;
        if ((chord & down) == chord)
            chord = down;
        if (chord == ButtonBit(1) && now - began >= std::chrono::milliseconds(950))
        {
            chord = 0;
            cancelled = true;
        }
        return false;
    }
}
