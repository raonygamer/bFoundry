#pragma once
#include "Catalog.hpp"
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
        std::uint64_t arrivals() const;
        blackout::TextureResolution resolve(const blackout::GuestTexture& texture, const blackout::TextureOriginal& original, std::uint64_t& key, blackout::ResolvedTexture& result);
        static void release(void* lease);
        // any thread
        Catalog& catalog();

        struct Candidate
        {
            std::filesystem::path File; // empty for a source that makes the image
            std::string Service;
            int Priority;
            bool operator==(const Candidate&) const = default;
        };

        using Choices = std::vector<Candidate>;

        // render thread: what could stand in for a texture, best first, as the renderer would be answered
        Choices choose(const blackout::TextureInfo& info);
        // any thread that has initialized COM: the first choice that yields an image. original is BGRA8 with every level the
        // texture has, needed only by choices that are sources
        static std::unique_ptr<Image> produce(const blackout::ModAPI& api, ImageFiles& files, const blackout::TextureInfo& info, const Choices& choices, const Image* original);

    private:
        struct File
        {
            std::filesystem::path Path;
            int Priority;
        };

        using Files = std::unordered_map<std::uint64_t, File>;

        struct Source
        {
            std::string Service;
            int Priority;
            bool Files; // a TextureFiles table rather than a TextureSource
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
        void index(const Folder& folder, const std::vector<std::filesystem::path>& found, Files& files);
        void remap(const Folder& folder, Files& files);
        void exportNext(ImageFiles& files);
        void write(ImageFiles& files, const std::filesystem::path& folder, std::uint64_t key, const Image& image);
        void process(ImageFiles& files, Job& job);
        void dump(ImageFiles& files, const Job& job);
        void trim();
        std::vector<Candidate> candidates(const blackout::TextureInfo& info);
        void restart();

        const blackout::ModAPI& m_API;
        Catalog m_Catalog;
        // the render thread's
        Registry m_Registry;
        std::vector<Source> m_Sources;
        std::unordered_set<std::string> m_Dumped; // directory and key already queued
        std::uint64_t m_Revision{ 1 }, m_Arrivals{ 1 }, m_SeenArrivals{};
        // shared with the worker
        std::mutex m_Mutex;
        std::condition_variable_any m_Wake;
        std::deque<Job> m_Jobs;
        std::unordered_map<std::uint64_t, Entry> m_Entries;
        std::shared_ptr<const Files> m_Files, m_Indexed;
        std::vector<Folder> m_ScanFolders;
        bool m_Scan{}, m_Scanning{};
        std::vector<std::string> m_Export; // directories still to receive the disc's textures
        std::size_t m_ExportNext{};
        std::uint64_t m_Generation{ 1 }, m_Order{};
        std::size_t m_Waiting{}; // bytes of finished images not yet picked up
        std::jthread m_Worker;
    };
}
