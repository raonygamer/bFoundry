#include <foundry/ui/menus/FilmPageScene.hpp>

#include <foundry/Logger.hpp>
#include <foundry/ui/PageScripts.hpp>

#include <string>

namespace foundry::ui::menus
{
    namespace
    {
        constexpr std::string_view FilmFinished = "FmvHasFinished";
    }

    FilmPageScene::FilmPageScene(PageScripts& scripts, const Page& page) :
        MenuScene(scripts, std::string(page.MovieName)),
        m_Page(page)
    {
    }

    void FilmPageScene::prepare()
    {
        Button& button = addButton(std::string(m_Page.Button));
        setFocus(button);
        if (m_Page.SkipIsNative)
        {
            button.SelectNative = std::string(m_Page.Skip);
        }
        else
        {
            button.SelectFunction = [this]
            {
                scripts().call(m_Page.Skip);
            };
        }
        scripts().setVariable("FECurrentFmv", m_Page.Film);
        scripts().setVariable("FELoopFmv", 0);
    }

    void FilmPageScene::called(std::string_view function)
    {
        // The front end calls it each update while its film player rests, done, as it
        // still does from the film before until the page has asked for its own: Apt's page
        // takes it once prepared.
        if (function != FilmFinished || !prepared())
        {
            return;
        }
        const bool went = m_Page.NextPage.empty() ? scripts().call(m_Page.NextNative) : scripts().open(m_Page.NextPage);
        if (!went)
        {
            Logger::warn("ui: {}: {} failed", m_Page.Movie, FilmFinished);
        }
    }
}
