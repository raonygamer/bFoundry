#include <foundry/input/controls/Bindings.hpp>

#include <foundry/input/controls/ModAction.hpp>
#include <foundry/settings/Settings.hpp>

#include <string>

namespace foundry::input
{
    namespace
    {
        constexpr std::string_view Section = "controller";                                                                                         ///< Settings section for the physical controller.
        constexpr std::string_view Key = "controller_layout";                                                                                      ///< Fallback button permutation.
        constexpr std::array GestureNames = { "tap", "double_tap", "hold", "swipe_up", "swipe_down", "swipe_left", "swipe_right", "two_fingers" }; ///< Stable touchpad settings.
        static_assert(GestureNames.size() == std::tuple_size_v<GestureBindings>);
    }

    /// Shares the saved assignments and per-port release state under the bindings lock.
    struct Bindings::State
    {
        /// One physical input stream. Replacing the connected device discards its pending chords.
        struct Port
        {
            BindingResolver Resolver; ///< Input state before mapping.
            std::uint32_t Device = 0; ///< Physical connection.
            ButtonMask Extra = 0;     ///< Last auxiliary sample for the menu.
            ButtonMask Suppress = 0;  ///< Ignore a menu gesture until release.
            bool Active = false;      ///< Gameplay owns this stream.
        };

        GamepadLayout Layout;           ///< Fallback single-button permutation.
        ButtonMap Buttons = {};         ///< Active physical controls.
        GestureBindings Shortcuts;      ///< Optional additive touch actions.
        std::array<Port, 4> Ports = {}; ///< Isolated controller streams.
        std::uint64_t Revision = 0;     ///< Incremented on every edit.
    };

    Bindings::Bindings(Settings& store, std::function<std::int32_t()> pressedButton, std::function<bool()> captureCancelled) :
        settings(store),
        pressed(std::move(pressedButton)),
        cancelled(std::move(captureCancelled)),
        data(std::make_shared<State>())
    {
        for (std::size_t i = 0; i < GestureNames.size(); ++i)
            data->Shortcuts[i] = settings.Text("touchpad", GestureNames[i], "");
        const std::string saved = settings.Text(Section, Key, GamepadLayout::Buttons);
        if (saved.size() == GamepadLayout::Count && std::ranges::is_permutation(saved, GamepadLayout::Buttons))
            std::ranges::copy(saved, data->Layout.Keys.begin());
        else
            settings.SetText(Section, Key, data->Layout.GetText());
        for (unsigned i = 0; i < GamepadLayout::Count; ++i)
        {
            const auto mask = settings.Integer(Section, "buttons_" + std::to_string(i), -1, -1, AllButtons);
            if (mask < 0 || !ValidButtons(static_cast<ButtonMask>(mask)))
                data->Buttons[i] = ButtonBit(data->Layout.Physical(i));
            else
                data->Buttons[i] = static_cast<ButtonMask>(mask);
        }
    }

    GamepadLayout Bindings::GetLayout() const
    {
        std::scoped_lock lock(mutex);
        return data->Layout;
    }

    GamepadLayout Bindings::GetTriggerLayout() const
    {
        std::scoped_lock lock(mutex);
        auto result = data->Layout;
        for (const unsigned action : { 7u, 15u })
        {
            const auto sources = data->Buttons[action] & (ButtonBit(6) | ButtonBit(7));
            result.Keys[action] = std::has_single_bit(sources) ? GamepadLayout::Buttons[std::countr_zero(sources)] : '-';
        }
        return result;
    }

    ButtonMask Bindings::GetButtons(std::size_t action) const
    {
        std::scoped_lock lock(mutex);
        return action < data->Buttons.size() ? data->Buttons[action] : 0;
    }

    std::uint64_t Bindings::GetRevision() const
    {
        std::scoped_lock lock(mutex);
        return data->Revision;
    }

    bool Bindings::HasDoubleTap() const
    {
        std::scoped_lock lock(mutex);
        return !data->Shortcuts[1].empty() || std::ranges::any_of(data->Buttons, [](ButtonMask mask)
        {
            return mask & ButtonBit(PadInput::DoubleTap);
        });
    }

    std::string Bindings::GetGesture(std::size_t index) const
    {
        std::scoped_lock lock(mutex);
        return index < data->Shortcuts.size() ? data->Shortcuts[index] : std::string();
    }

    void Bindings::SetGesture(std::size_t index, std::string_view id)
    {
        if (index >= GestureNames.size() || (!id.empty() && id.find('/') == std::string_view::npos && (id.size() != 1 || GamepadLayout::Buttons.find(id[0]) == std::string_view::npos)))
            return;
        std::scoped_lock lock(mutex);
        data->Shortcuts[index] = id;
        settings.SetText("touchpad", GestureNames[index], id);
        ++data->Revision;
    }

    void Bindings::ResetGestures()
    {
        for (std::size_t i = 0; i < GestureNames.size(); ++i)
            SetGesture(i, {});
    }

    ButtonMask Bindings::GetExtra(std::uint32_t port) const
    {
        std::scoped_lock lock(mutex);
        return port < data->Ports.size() ? data->Ports[port].Extra : 0;
    }

    DesktopActions Bindings::Filter(std::uint32_t port, std::uint32_t device, const DesktopKeys* keys, const KeyboardMapping* mapping, foundry::host::ControllerPad& pad, ButtonMask extra, bool enabled) noexcept
    {
        if (port >= data->Ports.size())
            return {};
        std::scoped_lock lock(mutex);
        auto& stream = data->Ports[port];
        if (stream.Device != device)
        {
            stream = {};
            stream.Device = device;
        }
        stream.Extra = extra;
        if (!enabled)
        {
            if (stream.Active)
                stream.Resolver = {};
            stream.Active = false;
            stream.Suppress = extra;
            if (!port)
                ModAction::Suspend();
            return {};
        }
        stream.Active = true;
        stream.Suppress &= extra;
        return stream.Resolver.Filter(keys, mapping, pad, &data->Buttons, extra & ~stream.Suppress, port == 0, std::chrono::steady_clock::now(), &data->Shortcuts);
    }

    void Bindings::Store()
    {
        settings.SetText(Section, Key, data->Layout.GetText());
        for (unsigned i = 0; i < data->Buttons.size(); ++i)
        {
            const auto mask = data->Buttons[i];
            const std::int64_t value = mask == ButtonBit(data->Layout.Physical(i)) ? -1 : static_cast<std::int64_t>(mask);
            settings.SetInteger(Section, "buttons_" + std::to_string(i), value);
        }
        ++data->Revision;
    }

    bool Bindings::Change(std::size_t action, ButtonMask buttons)
    {
        if (action >= GamepadLayout::Count || !ValidButtons(buttons))
            return false;
        {
            std::scoped_lock lock(mutex);
            auto& assignments = data->Buttons;
            if (buttons == assignments[action])
                return true;
            if (buttons)
            {
                const auto other = std::ranges::find(assignments, buttons);
                if (other != assignments.end())
                    *other = assignments[action];
                if (std::has_single_bit(buttons) && buttons < ButtonBit(PadInput::Click))
                {
                    const auto owner = data->Layout.Action(std::countr_zero(buttons));
                    if (owner >= 0)
                        std::swap(data->Layout.Keys[action], data->Layout.Keys[owner]);
                }
            }
            assignments[action] = buttons;
            Store();
        }
        settings.Save();
        return true;
    }

    void Bindings::Remap(const GamepadLayout& layout, std::array<std::uint8_t, 8>& analog, std::uint16_t& buttons) noexcept
    {
        if (layout.IsOriginal())
        {
            return;
        }
        std::array<std::uint8_t, 8> outputs = {};
        std::uint16_t digital = 0;
        for (std::int32_t i = 0; i < static_cast<std::int32_t>(GamepadLayout::Count); i++)
        {
            const std::int32_t source = layout.Physical(i);
            const std::uint8_t pressure = source < 8 ? analog[source] : static_cast<std::uint8_t>((buttons >> (source - 8) & 1) * 255);
            if (i < 8)
            {
                outputs[i] = pressure;
            }
            else if (pressure >= 32)
            {
                digital |= static_cast<std::uint16_t>(1u << (i - 8));
            }
        }
        analog = outputs;
        buttons = digital;
    }

    std::int32_t Bindings::TakeButton(GamepadCapture& state)
    {
        if (state.Done)
        {
            return -1;
        }
        const std::int32_t button = pressed();
        if (cancelled())
        {
            state.Finishing = true;
        }
        if (button < 0)
        {
            state.Armed = true;
            state.Done = state.Finishing;
            return -1;
        }
        if (!state.Armed || state.Finishing)
        {
            return -1;
        }
        state.Finishing = true;
        return button;
    }

    void Bindings::Capture(GamepadCapture& state, std::int32_t action)
    {
        if (action < 0 || static_cast<std::size_t>(action) >= GamepadLayout::Count)
        {
            state.Done = true;
        }
        const std::int32_t button = TakeButton(state);
        if (button < 0)
        {
            return;
        }
        Change(action, ButtonBit(button));
    }

    void Bindings::Reset()
    {
        std::scoped_lock lock(mutex);
        data->Layout = {};
        for (unsigned i = 0; i < data->Buttons.size(); ++i)
            data->Buttons[i] = ButtonBit(i);
        Store();
    }
}
