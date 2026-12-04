#pragma once
#include "Viewpoints.hpp"
#include "preview/level/PreviewScene.hpp"
#include "textures/Library.hpp"
#include <blackout/ModAPI.hpp>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace preview
{
    // Reads the units of a viewpoint from the disc, and puts replacements in place of its textures, on a thread of its
    // own. The latest request wins.
    class SceneLoader
    {
    public:
        struct Result
        {
            std::size_t View;
            std::unique_ptr<PreviewScene> Scene; // null when the disc has nothing to draw there
            bool Replaced{};                     // its textures are those the game would draw
        };

        using Choices = std::vector<textures::Library::Choices>; // one for each texture of the scene

        explicit SceneLoader(const blackout::ModAPI& api);
        void request(std::size_t view);
        // puts what was chosen, on the render thread, in place of the textures of a read scene
        void replace(Result result, Choices choices);
        // the finished work of the last request, once
        std::optional<Result> take();
        void stop();

    private:
        struct Replacing
        {
            Result Scene;
            Choices Choices;
        };

        void start();
        void run(std::stop_token stop);
        std::unique_ptr<PreviewScene> load(const Viewpoint& view) const;
        void substitute(PreviewScene& scene, const Choices& choices) const;

        const blackout::ModAPI& m_API;
        std::mutex m_Mutex;
        std::condition_variable_any m_Wake;
        std::optional<std::size_t> m_Wanted;
        std::optional<Replacing> m_Replacing;
        std::optional<Result> m_Finished;
        std::jthread m_Worker; // started by the first request
    };
}
