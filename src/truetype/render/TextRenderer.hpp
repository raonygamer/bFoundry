#pragma once
#include "TextPipeline.hpp"
#include "truetype/layout/TextLayout.hpp"
#include <mutex>

namespace fonts
{
    class TextRenderer
    {
    public:
        static TextRenderer& instance();
        bool enqueue(std::shared_ptr<TextLayout> layout, const blackout::TextPaint& paint);
        void record(const blackout::OutputFrame& frame) noexcept;
        void stop();

    private:
        struct Submission
        {
            std::shared_ptr<TextLayout> Layout;
            blackout::TextPaint Paint;
        };

        struct Batch
        {
            D3D12_RECT Clip;
            std::uint32_t First, Count;
        };

        struct DeviceResources
        {
            ComPtr<ID3D12Device> Device;
            TextPipeline Pipeline;
            GlyphAtlas Atlas;
            bool Ready{};
        };

        void recordPending(const blackout::OutputFrame& frame);
        void append(const blackout::OutputFrame& frame, const Submission& submission);
        void flush(const blackout::OutputFrame& frame);
        std::mutex m_Mutex;
        std::vector<Submission> m_Incoming, m_Current;
        std::unique_ptr<DeviceResources> m_Device;
        std::vector<TextVertex> m_Vertices;
        std::vector<Batch> m_Batches;
    };
}
