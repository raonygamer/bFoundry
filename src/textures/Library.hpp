#pragma once
#include "Image.hpp"
#include "Registry.hpp"
#include <blackout/Textures.hpp>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace textures
{
    class ImageFiles;

    // Answers the renderer. Folders, files, decoding and sources run on one worker thread, and the renderer only
    // picks up what is finished.
    class Library
    {
    public:
        explicit Library(const blackout::ModAPI& api);
        Library(const Library&) = delete;
        Library& operator=(const Library&) = delete;
        ~Library();

        // render thread
        std::uint64_t revision();
        blackout::TextureResolution resolve(const blackout::GuestTexture& texture, const blackout::TextureOriginal& original, std::uint64_t& key, blackout::ResolvedTexture& result);
        static void release(void* lease);

    private:
        using Files = std::unordered_map<std::uint64_t, std::filesystem::path>;

        struct Source
        {
            std::string Service;
            int Priority;
        };

        struct Candidate
        {
            std::filesystem::path File; // empty for a source
            std::string Service;
            int Priority;
        };

        struct Job
        {
            std::uint64_t Generation{};
            blackout::TextureInfo Info{};
            std::vector<Candidate> Candidates;
            std::vector<std::string> Dumps;
            std::shared_ptr<Image> Original;
        };

        struct Entry
        {
            std::unique_ptr<Image> Result; // empty while loading
            bool Missing{};
            std::uint64_t Order{};
        };

        void run(std::stop_token stop);
        void scan(const std::vector<Folder>& folders, std::uint64_t generation, std::stop_token stop);
        void process(ImageFiles& files, Job& job);
        std::unique_ptr<Image> produce(ImageFiles& files, Job& job);
        void dump(ImageFiles& files, const Job& job);
        void trim();
        std::vector<Candidate> candidates(const blackout::TextureInfo& info);
        void restart();

        const blackout::ModAPI& m_API;
        // the render thread's
        Registry m_Registry;
        std::vector<Source> m_Sources;
        std::unordered_set<std::string> m_Dumped; // directory and key already queued
        std::uint64_t m_Revision{ 1 };
        // shared with the worker
        std::mutex m_Mutex;
        std::condition_variable_any m_Wake;
        std::deque<Job> m_Jobs;
        std::unordered_map<std::uint64_t, Entry> m_Entries;
        std::shared_ptr<const Files> m_Files, m_Indexed;
        std::vector<Folder> m_ScanFolders;
        bool m_Scan{}, m_Scanning{};
        std::uint64_t m_Generation{ 1 }, m_Order{};
        std::size_t m_Waiting{}; // bytes of finished images not yet picked up
        std::jthread m_Worker;
    };
}
