#include "MenuPointer.hpp"
#include "input/keyboard/KeyboardPad.hpp"
#include "ui/menu/FullscreenScenes.hpp"
#include <blackout/Context.hpp>
#include <blackout/ServiceRef.hpp>

namespace input
{
    MenuPointer MenuPointer::s_Instance;

    bool MenuPointer::start(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::WindowPointer> window(api, blackout::WindowPointerService);
        blackout::ServiceRef<blackout::SceneSnapshot> snapshot(api, blackout::SceneSnapshotService);
        if (!window)
            return true; // Earlier hosts handle the retail cursor themselves.
        s_Instance.m_Window = &*window;
        s_Instance.m_Snapshot = snapshot ? &*snapshot : nullptr;
        static constexpr blackout::MovieInputPass s_Pass{ [](const blackout::MovieInputFrame& frame)
        {
            s_Instance.update(frame);
        } };
        return api.publishService(blackout::MovieInputPassService, &s_Pass);
    }

    void MenuPointer::stop()
    {
        s_Instance.m_Page.release(s_Instance.m_Snapshot);
        if (s_Instance.m_Window)
            s_Instance.m_Window->setMenuMode(false);
        s_Instance = {};
    }

    void MenuPointer::update(const blackout::MovieInputFrame& frame)
    {
        const blackout::GPointer<ui::MovieFrontend> frontend(frame.Frame.CPU.ebp);
        const bool menu = m_Page.update(frontend.resolve(), m_Snapshot);
        m_Window->setMenuMode(menu);
        const auto wheel = m_Window->takeWheel();
        float x{}, y{};
        bool down{};
        const bool pointer = menu && !ui::FullscreenScenes::active() && m_Window->readVisible(x, y, down);
        const bool click = down && !m_Down;
        m_Down = down;
        if (pointer && frontend->Page.WaitingForStart && click)
            KeyboardPad::tapConfirm();
        if (!pointer || frontend->Page.WaitingForStart || !frontend->acceptsInput())
        {
            m_Navigation.reset();
            return;
        }
        if (!frontend->toStage(x, y))
        {
            m_Navigation.reset();
            return;
        }
        if (auto command = m_Navigation.update(frame, x, y, down, click, wheel, frontend->Page.Input != 0))
            frontend->Page.Input = command;
    }
}
