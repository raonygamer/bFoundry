#include <foundry/ui/screens/LoadingScreen.hpp>

#include "LoadingScene.hpp"

#include <foundry/Logger.hpp>
#include <foundry/apt/AptValue.hpp>
#include <foundry/apt/MovieData.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

#include <bjit/Memory.hpp>
#include <bjit/Recompiler.hpp>

#include <cstring>
#include <optional>
#include <string_view>

namespace foundry::ui::screens
{
    namespace
    {
        // The front end's levels, as it names them where it loads a movie into one
        // (FrontEnd + 0x38BF + level * 10): the loading screen's, which the loader (0x122330)
        // loads it into and the end of a change of the game's state (0x20D392) empties.
        constexpr std::string_view LoadingLevel = "_level5";
        // In Loading.bin; a widescreen TV's is named with "_wide" after it.
        constexpr std::string_view Movie = "loading_screen";
        constexpr std::string_view WideSuffix = "_wide";

        std::string_view view(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 64)) : std::string_view();
        }
    }

    LoadingScreen::LoadingScreen(bjit::Recompiler& recompiler, scene::SceneManager& scenes) :
        m_Scenes(scenes),
        m_Hooks(recompiler)
    {
        if (!black::aptLoadMovie || !black::FrontEnd::emptyMovie)
        {
            Logger::warn("ui: loading screen: aptLoadMovie not found");
            return;
        }
        // aptLoadMovie(movie): the level's path in EAX, as "_level5".
        m_Hooks.hookInstruction(black::aptLoadMovie.address(), [this](bjit::InstructionContext& context)
        {
            if (view(bjit::toPointer<const char>(context.registerValue(bjit::Register::EAX))) != LoadingLevel)
            {
                return;
            }
            auto* const argument = bjit::toPointer<std::uint32_t>(context.registerValue(bjit::Register::ESP) + 4);
            std::string_view movie = view(bjit::toPointer<const char>(*argument));
            if (movie.ends_with(WideSuffix))
            {
                movie.remove_suffix(WideSuffix.size());
            }
            if (load(apt::sameName(movie, Movie)))
            {
                *argument = black::FrontEnd::emptyMovie.address();
            }
        });
    }

    LoadingScreen::~LoadingScreen()
    {
        takeOff();
    }

    bool LoadingScreen::load(bool loadingScreen)
    {
        if (!loadingScreen)
        {
            takeOff();
            return false;
        }
        const std::optional<apt::MovieData> data = apt::MovieData::find(Movie);
        const bjit::Address texture = data ? data->page(0) : 0;
        if (texture == 0)
        {
            Logger::warn("ui: loading screen: texture not loaded");
            takeOff();
            return false;
        }
        if (!m_Shown || !m_Scenes.contains(m_Shown))
        {
            m_Shown = &m_Scenes.push<LoadingScene>(texture);
            Logger::info("ui: loading screen");
        }
        return true;
    }

    void LoadingScreen::takeOff()
    {
        if (m_Shown && m_Scenes.contains(m_Shown))
        {
            m_Scenes.remove(*m_Shown);
        }
        m_Shown = nullptr;
    }
}
