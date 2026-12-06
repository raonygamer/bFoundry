#include <foundry/ui/menus/ConfirmWarningScene.hpp>

#include <foundry/black/Black.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <iterator>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie, in InGameOn.bin.
        constexpr std::string_view MovieName = "confirmwarning";
        constexpr std::string_view Yes = "Main.Yes";
        constexpr std::string_view No = "Main.No";
        constexpr std::string_view Setup = "SetupConfirmWarning";
        // Its sounds are the mission's, PAudio's, from 1: the front end's for the same.
        constexpr std::uint32_t FrontEndSounds[] = { 8, 6, 7, 10, 5, 4 };
    }

    ConfirmWarningScene::ConfirmWarningScene(PageScripts& scripts, Confirmation confirmation) :
        MenuScene(scripts, std::string(MovieName)),
        m_Confirmation(std::move(confirmation))
    {
        if (m_Confirmation.FrontEndSounds)
        {
            clip().Sound = [](std::uint32_t number)
            {
                if (black::FrontEnd::playSound)
                {
                    black::FrontEnd::playSound(number >= 1 && number <= std::size(FrontEndSounds) ? FrontEndSounds[number - 1] : number);
                }
            };
        }
    }

    bool ConfirmWarningScene::ask(PageScripts& scripts, Confirmation& asked, Confirmation confirmation, std::string_view setup)
    {
        if (!scripts.open(Movie))
        {
            return false;
        }
        asked = std::move(confirmation);
        scripts.call(Setup, { setup });
        return true;
    }

    void ConfirmWarningScene::setTexts(std::uint32_t title, std::uint32_t message)
    {
        if (!black::StringTable::lookup || !black::StringTable::current || !black::ConfirmWarning::setText)
        {
            return;
        }
        for (const auto& [binding, id] : { std::pair{ black::ConfirmWarning::title.address(), title }, std::pair{ black::ConfirmWarning::body.address(), message } })
        {
            const GPointer<const char> text = black::StringTable::lookup.withRegisters({ { bjit::Register::ECX, *black::StringTable::current } }, id);
            black::ConfirmWarning::setText.withRegisters({ { bjit::Register::EAX, binding }, { bjit::Register::EBX, text.address() } });
        }
    }

    void ConfirmWarningScene::prepare()
    {
        Button& yes = addButton(std::string(Yes));
        Button& no = addButton(std::string(No));
        setFocus(no);
        yes.Up = &no;
        yes.Down = &no;
        no.Up = &yes;
        no.Down = &yes;
        yes.SelectNative = m_Confirmation.YesNative;
        yes.SelectFunction = m_Confirmation.Yes;
        no.SelectPage = m_Confirmation.NoPage;
        setPageBack(m_Confirmation.NoPage);
    }
}
