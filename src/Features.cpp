#include "Features.hpp"

#include "cinematics/IntroSkip.hpp"
#include "display/FieldOfView.hpp"
#include "settings/Settings.hpp"

namespace blackout
{
    Features::Features(bjit::Recompiler& recompiler, const std::filesystem::path& settings) :
        m_Hooks(recompiler)
    {
        Settings values(settings);
        display::widenView(m_Hooks, values);
        cinematics::skipIntros(m_Hooks, values);
        values.save();
    }
}
