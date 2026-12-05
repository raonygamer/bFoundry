#include "Features.hpp"

#include "cinematics/IntroSkip.hpp"
#include "display/FieldOfView.hpp"
#include "interface/MenuTiming.hpp"
#include "ui/options/OptionCatalog.hpp"

namespace blackout
{
    Features::Features(bjit::Recompiler& recompiler, const GSymbolTable& symbols, const std::filesystem::path& settings, ui::options::OptionCatalog& options) :
        m_Hooks(recompiler),
        m_Settings(settings),
        m_Interface(recompiler, symbols)
    {
        using interface::MenuTiming;
        cinematics::setSkipIntros(m_Settings.flag("cinematics", "skip_intros", false));
        display::setFieldOfView(static_cast<int>(m_Settings.integer("display", "fov", display::ConsoleFieldOfView, display::LeastFieldOfView, display::MostFieldOfView)));
        MenuTiming::setAnimations(m_Settings.flag("interface", "menu_animations", true));
        MenuTiming::setSpeed(static_cast<std::int32_t>(m_Settings.integer("interface", "animation_speed", MenuTiming::LeastSpeed, MenuTiming::LeastSpeed, MenuTiming::MostSpeed)));
        m_Settings.save();
        const auto save = [this]
        {
            m_Settings.save();
        };
        if (cinematics::skipIntros(m_Hooks))
        {
            options.add({ "GENERAL", { ui::options::OptionRow::toggle("SKIP INTRO FILMS", &cinematics::skipsIntros, [this](bool skipping)
            {
                cinematics::setSkipIntros(skipping);
                m_Settings.setFlag("cinematics", "skip_intros", skipping);
            }) },
                          save });
        }
        if (m_Interface.timed())
        {
            options.add({ "INTERFACE", { ui::options::OptionRow::toggle("MENU ANIMATIONS", &MenuTiming::animations, [this](bool playing)
            {
                MenuTiming::setAnimations(playing);
                m_Settings.setFlag("interface", "menu_animations", playing);
            }),
                                         ui::options::OptionRow::range("ANIMATION SPEED", MenuTiming::LeastSpeed, MenuTiming::MostSpeed, 1, "X", &MenuTiming::speed, [this](std::int32_t speed)
            {
                MenuTiming::setSpeed(speed);
                m_Settings.setInteger("interface", "animation_speed", MenuTiming::speed());
            }) },
                          save });
        }
        if (display::widenView(m_Hooks))
        {
            options.add({ "DISPLAY", { ui::options::OptionRow::range("FIELD OF VIEW", display::LeastFieldOfView, display::MostFieldOfView, 5, "", &display::fieldOfView, [this](std::int32_t degrees)
            {
                display::setFieldOfView(degrees);
                m_Settings.setInteger("display", "fov", display::fieldOfView());
            }) },
                          save });
        }
    }
}
