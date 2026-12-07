#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/ConfirmScene.hpp>
#include <foundry/ui/screens/MenuPageScene.hpp>

#include <foundry/ui/screens/TitleMenu.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

namespace foundry::events
{
    class EventBus;
}

namespace foundry::ui::screens
{
    // The title menu, in place of the front end's blacktitlemenu and blacktitlemenu2 movies:
    // under the logo, a row per button, the set the movie had and QUIT, which mods change as
    // it is made (TitleMenuBuilding), and the SELECT, CONFIRM and QUIT prompts. It asks for
    // the front end's second film, looped, and the attract mode; Confirm does what the
    // focused button does, and Back quits, as QUIT does: the native confirmation asks first.
    // See docs/front-end-pages.md.
    class FOUNDRY_API TitleMenuScene final : public MenuPageScene
    {
    public:
        // The front end's names for the movies, in their container.
        static constexpr std::string_view ContinueMovie = "blacktitlemenu";
        static constexpr std::string_view NewProfileMovie = "blacktitlemenu2";

        // Publishes TitleMenuBuilding with the set's buttons, then makes the menu of what
        // the handlers leave. QUIT asks confirmations, whose YES calls exit.
        static std::unique_ptr<PageScene> make(events::EventBus& events, TitleMenuSet set, std::shared_ptr<Confirmations> confirmations, std::function<void()> exit);

        TitleMenuScene(std::vector<MenuButton> buttons, std::size_t focus, MenuCallback quit);

        void prepare(fixes::layout::FrontEnd& frontEnd) override;

    protected:
        bool confirm(fixes::layout::FrontEnd& frontEnd, std::size_t row) override;
        bool goBack(fixes::layout::FrontEnd& frontEnd) override;

    private:
        std::vector<MenuButton> m_Buttons;
        MenuCallback m_Quit;
    };
}
