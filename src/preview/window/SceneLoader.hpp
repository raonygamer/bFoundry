#pragma once
#include "Viewpoints.hpp"
#include "preview/level/PreviewScene.hpp"
#include <blackout/ModAPI.hpp>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace preview
{
    // Reads the units of a viewpoint from the disc on a thread of its own. The latest request wins.
    class SceneLoader
    {
    public:
        struct Result
        {
            std::size_t View;
            std::unique_ptr<PreviewScene> Scene; // null when the disc has nothing to draw there
        };

        explicit SceneLoader(const blackout::ModAPI& api);
        void request(std::size_t view);
        // the finished load of the last request, once
        std::optional<Result> take();
        void stop();

    private:
        void run(std::stop_token stop);
        std::unique_ptr<PreviewScene> load(const Viewpoint& view) const;

        const blackout::ModAPI& m_API;
        std::mutex m_Mutex;
        std::condition_variable_any m_Wake;
        std::optional<std::size_t> m_Wanted;
        std::optional<Result> m_Finished;
        std::jthread m_Worker; // started by the first request
    };
}
