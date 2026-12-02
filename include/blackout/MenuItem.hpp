#pragma once

namespace blackout
{
    enum class ControlKind
    {
        Value,
        Bind,
        PadBind
    };

    struct MenuItem
    {
        int Page, GroupOrder, Order;
        const char *Group, *Label;
        ControlKind Kind;
        int Control;
        // SettingValues service for stepped controls.
        const char* Provider;

        template <class T>
        constexpr MenuItem(int page, int groupOrder, int order, const char* group, const char* label, ControlKind kind, T control, const char* provider = nullptr) :
            Page(page),
            GroupOrder(groupOrder),
            Order(order),
            Group(group),
            Label(label),
            Kind(kind),
            Control(static_cast<int>(control)),
            Provider(provider)
        {
        }
    };
}
