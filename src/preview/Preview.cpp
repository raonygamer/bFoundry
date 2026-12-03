#include "Preview.hpp"
#include "window/PreviewWindow.hpp"
#include <blackout/OutputPass.hpp>
#include <memory>
#include <string>

namespace preview
{
    namespace
    {
        std::unique_ptr<PreviewWindow> s_Window;

        constexpr blackout::OutputPass s_Pass{ [](const blackout::OutputFrame& frame)
        {
            s_Window->record(frame);
        } };
    }

    bool Preview::start(const blackout::ModAPI& api)
    {
        s_Window = std::make_unique<PreviewWindow>(api);
        // before text and other overlays, which belong over the window
        return api.publishService((std::string(blackout::TargetOutputPassPrefix) + "10.blackout-preview").c_str(), &s_Pass);
    }

    void Preview::stop()
    {
        if (s_Window)
            s_Window->stop();
    }

    void Preview::show(const Opening& opening)
    {
        if (s_Window)
            s_Window->request(opening);
    }

    void Preview::hide()
    {
        if (s_Window)
            s_Window->request({});
    }

    void Preview::advance()
    {
        if (s_Window)
            s_Window->advance();
    }
}
