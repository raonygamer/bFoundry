#include "FrameQueue.hpp"
#include <algorithm>

namespace cinematics
{
    namespace
    {
        std::atomic<std::uint64_t> s_Serial{};
        constexpr std::int64_t s_LookAhead = 65;
        constexpr std::int64_t s_MaximumLag = 100;
    }

    FrameQueue::FrameQueue(std::shared_ptr<const blackout::BufferedVideoDecoder> decoder, std::string path, ID3D12Device* device) :
        m_Decoder(std::move(decoder)),
        m_Path(std::move(path)),
        m_Device(device),
        m_Worker(&FrameQueue::run, this)
    {
    }

    FrameQueue::~FrameQueue()
    {
        stop();
        m_Worker.join();
    }

    void FrameQueue::attachDevice(ID3D12Device* device)
    {
        std::lock_guard lock(m_Mutex);
        if (!m_Device && device)
        {
            m_Device = device;
            m_Changed.notify_one();
        }
    }

    void FrameQueue::request(std::int64_t timestamp)
    {
        std::lock_guard lock(m_Mutex);
        m_Target = timestamp;
        m_Changed.notify_one();
    }

    void FrameQueue::rewind()
    {
        std::lock_guard lock(m_Mutex);
        ++m_Generation;
        m_Target = 0;
        m_Latest = -1;
        m_Changed.notify_one();
    }

    void FrameQueue::stop()
    {
        std::lock_guard lock(m_Mutex);
        m_Stop = true;
        m_Changed.notify_one();
    }

    std::shared_ptr<const DecodedFrame> FrameQueue::sample(std::int64_t timestamp)
    {
        std::lock_guard lock(m_Mutex);
        std::shared_ptr<DecodedFrame> best;
        for (const auto& image : m_Frames)
        {
            if (image && image->Generation == m_Generation && image->Timestamp <= timestamp && image->Timestamp >= timestamp - s_MaximumLag &&
                (!best || image->Timestamp > best->Timestamp))
                best = image;
        }
        return best;
    }

    void FrameQueue::run()
    {
        {
            std::unique_lock lock(m_Mutex);
            m_Changed.wait(lock, [&]
            {
                return m_Stop || m_Device;
            });
            if (m_Stop)
            {
                m_Finished.store(true);
                return;
            }
        }
        auto stream = m_Decoder->openOnDevice(m_Path.c_str(), m_Device.Get());
        unsigned generation = 0;
        bool ended = !stream;
        try
        {
            for (;;)
            {
                std::unique_lock lock(m_Mutex);
                m_Changed.wait(lock, [&]
                {
                    return m_Stop || generation != m_Generation || (!ended && m_Latest < m_Target + s_LookAhead);
                });
                if (m_Stop)
                    break;
                if (generation != m_Generation)
                {
                    generation = m_Generation;
                    lock.unlock();
                    ended = !stream || !m_Decoder->Streams.rewind(stream);
                    continue;
                }
                // Choose unused capacity first, otherwise recycle the oldest frame.
                auto slot = std::min_element(m_Frames.begin(), m_Frames.end(), [generation](const auto& a, const auto& b)
                {
                    if (!a || !b)
                        return !a && bool(b);
                    if (a->Generation != b->Generation)
                        return a->Generation != generation && b->Generation == generation;
                    return a->Timestamp < b->Timestamp;
                });
                auto image = std::move(*slot);
                const auto minimum = m_Target - s_MaximumLag;
                lock.unlock();
                if (!image || image.use_count() != 1)
                {
                    image = std::make_shared<DecodedFrame>();
                    image->Decoder = m_Decoder;
                }
                const blackout::VideoFrameTarget target{ image.get(), [](void* object, std::size_t size)
                {
                    auto& pixels = static_cast<DecodedFrame*>(object)->Pixels;
                    pixels.resize(size);
                    return pixels.data();
                }, minimum, m_Device.Get(), &image->Storage, &image->RGBA, &image->DestroyStorage, &image->Ready, &image->FenceValue };
                blackout::VideoFrame output{};
                const auto result = m_Decoder->nextInto(stream, output, target);
                lock.lock();
                if (generation != m_Generation)
                    continue;
                if (result == blackout::VideoResult::Skipped)
                    continue;
                if (result != blackout::VideoResult::Frame)
                {
                    ended = true;
                    continue;
                }
                image->Generation = generation;
                image->Timestamp = output.Milliseconds;
                image->Texture = { output.BGRA, output.Width, output.Height, output.Pitch, ++s_Serial };
                m_Latest = output.Milliseconds;
                *slot = std::move(image);
            }
        }
        catch (...)
        { /* Native surfaces remain available if the replacement fails. */
        }
        if (stream)
            m_Decoder->Streams.close(stream);
        {
            decltype(m_Frames) retired;
            {
                std::lock_guard lock(m_Mutex);
                retired.swap(m_Frames);
            }
        }
        m_Finished.store(true);
    }
}
