#include "Features.hpp"

#include "cinematics/IntroSkip.hpp"
#include "display/FieldOfView.hpp"
#include "ui/options/OptionCatalog.hpp"

namespace blackout
{
    Features::Features(bjit::Recompiler& recompiler, const std::filesystem::path& settings, ui::options::OptionCatalog& options) :
        m_Hooks(recompiler),
        m_Settings(settings)
    {
        cinematics::setSkipIntros(m_Settings.flag("cinematics", "skip_intros", false));
        display::setFieldOfView(static_cast<int>(m_Settings.integer("display", "fov", display::ConsoleFieldOfView, display::LeastFieldOfView, display::MostFieldOfView)));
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
