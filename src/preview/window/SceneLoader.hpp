#pragma once
#include "Viewpoints.hpp"
#include "preview/level/PreviewScene.hpp"
#include "preview/render/SceneResources.hpp"
#include "textures/Library.hpp"
#include <blackout/ModAPI.hpp>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <variant>
#include <vector>

namespace preview
{
    // Reads the units of a viewpoint from the disc, puts replacements in place of its textures and makes it ready for the
    // GPU, on a thread of its own, so the render thread only records copies. It keeps the scene it read, so a change of
    // replacements only makes the textures it touches again. The latest view asked for wins.
    class SceneLoader
    {
    public:
        using Choices = std::vector<textures::Library::Choices>; // one for each texture of the scene

        // a scene read, whose textures the render thread chooses replacements for
        struct Read
        {
            std::size_t View;
            std::vector<blackout::TextureInfo> Identities; // empty when the disc has nothing to draw there
        };

        // the scene with the replacements chosen, ready to be recorded
        struct Prepared
        {
            std::size_t View;
            std::unique_ptr<SceneResources> Scene; // null when it could not be made
        };

        // new textures for some slots of the scene prepared
        struct Patched
        {
            std::size_t View;
            std::unique_ptr<TextureUpload> Textures;
        };

        using Result = std::variant<Read, Prepared, Patched>;
        using Change = std::pair<std::uint32_t, textures::Library::Choices>; // a slot and what replaces it now, if anything

        explicit SceneLoader(const blackout::ModAPI& api);
        void load(std::size_t view);
        // the scene read last, with these replacements; choices.size() is that of its identities
        void prepare(std::size_t view, ComPtr<ID3D12Device> device, Choices choices);
        void patch(std::size_t view, ComPtr<ID3D12Device> device, std::vector<Change> changes);
        // lets the scene go
        void clear();
        // finished work, oldest first
        std::optional<Result> take();
        void stop();

    private:
        struct Load
        {
            std::size_t View;
        };

        struct Prepare
        {
            std::size_t View;
            ComPtr<ID3D12Device> Device;
            Choices Choices;
        };

        struct Patch
        {
            std::size_t View;
            ComPtr<ID3D12Device> Device;
            std::vector<Change> Changes;
        };

        struct Clear
        {
        };

        using Job = std::variant<Load, Prepare, Patch, Clear>;

        void post(Job job);
        void run(std::stop_token stop);
        std::optional<Result> work(Job& job);
        std::unique_ptr<PreviewScene> read(const Viewpoint& view) const;
        // the image for a slot under these choices, the original when none yields one
        const textures::Image* produce(textures::ImageFiles& files, std::size_t slot, const textures::Library::Choices& choices);

        const blackout::ModAPI& m_API;
        std::mutex m_Mutex;
        std::condition_variable_any m_Wake;
        std::deque<Job> m_Jobs;
        std::deque<Result> m_Finished;
        std::jthread m_Worker; // started by the first job
        // the worker's alone
        std::unique_ptr<PreviewScene> m_Scene;
        std::optional<std::size_t> m_SceneView;
        std::vector<std::unique_ptr<textures::Image>> m_Replaced; // what stands in each slot, when something does
    };
}
