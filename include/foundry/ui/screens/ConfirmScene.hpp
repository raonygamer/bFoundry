#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/screens/MenuPageScene.hpp>

#include <foundry/ui/screens/TitleMenu.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace foundry::ui::screens
{
    // What a confirmation asks: its title and its text, the page NO and Back go back to, and
    // what YES does, on the title's thread, which returns whether it acted.
    struct FOUNDRY_API Confirmation
    {
        MenuLabel Title;
        MenuLabel Body;
        std::string Return;
        MenuCallback Yes;
    };

    // The confirmation a page of the runtime's has asked, which the front end's next
    // ConfirmWarning shows natively. Where none is asked, as for the pause menu's, the game's
    // own movie shows, which its pages set up.
    class FOUNDRY_API Confirmations
    {
    public:
        void Ask(Confirmation confirmation)
        {
            asked = std::move(confirmation);
        }

        std::optional<Confirmation> Take() noexcept
        {
            return std::exchange(asked, std::nullopt);
        }

    private:
        std::optional<Confirmation> asked;
    };

    // The front end's confirmation, in place of the confirmwarning movie where the runtime
    // asked it: a menu page with the confirmation's title in the heading, its text under it,
    // and YES and NO, NO focused. YES does what the confirmation says; NO and Back go back
    // to the page that asked. See docs/front-end-pages.md.
    class FOUNDRY_API ConfirmScene final : public MenuPageScene
    {
    public:
        // The front end's name for the movie, in its container, and for its page.
        static constexpr std::string_view Movie = "confirmwarning";
        static constexpr std::string_view Page = "ConfirmWarning";

        // The confirmation asked, or none, where none is.
        static std::unique_ptr<PageScene> Make(Confirmations& confirmations);

        explicit ConfirmScene(Confirmation request);

    protected:
        bool Confirm(black::FrontEnd& frontEnd, std::size_t row) override;
        bool GoBack(black::FrontEnd& frontEnd) override;

    private:
        Confirmation confirmation;
    };
}
