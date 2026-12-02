#include "TextRenderer.hpp"
#include "truetype/fonts/FontLibrary.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace fonts
{
    TextRenderer& TextRenderer::instance()
    {
        static TextRenderer s_Renderer;
        return s_Renderer;
    }

    bool TextRenderer::enqueue(std::shared_ptr<TextLayout> layout, const blackout::TextPaint& p)
    {
        const float values[]{ p.ReferenceWidth, p.ReferenceHeight, p.XX, p.XY, p.YX, p.YY, p.X, p.Y, p.Clip.Left, p.Clip.Top, p.Clip.Right, p.Clip.Bottom };
        if (!layout || !std::ranges::all_of(values, [](float v)
        {
            return std::isfinite(v);
        }) ||
            p.ReferenceWidth < 0 || p.ReferenceHeight < 0 || (!!p.ReferenceWidth != !!p.ReferenceHeight))
            return false;
        std::lock_guard lock(m_Mutex);
        if (m_Incoming.size() >= 8192)
            return false;
        m_Incoming.push_back({ std::move(layout), p });
        return true;
    }

    void TextRenderer::record(const blackout::OutputFrame& frame) noexcept
    {
        try
        {
            recordPending(frame);
        }
        catch (...)
        {
            m_Current.clear();
            m_Batches.clear();
            m_Vertices.clear();
            // Pending atlas transfers borrow upload ranges from this frame.
            m_Device.reset();
        }
    }

    void TextRenderer::recordPending(const blackout::OutputFrame& frame)
    {
        {
            std::lock_guard lock(m_Mutex);
            m_Incoming.swap(m_Current);
        }
        if (m_Current.empty())
            return;
        if (!m_Device || m_Device->Device.Get() != frame.Device)
        {
            auto gpu = std::make_unique<DeviceResources>();
            gpu->Device = frame.Device;
            gpu->Ready = gpu->Pipeline.initialize(*frame.Device) && gpu->Atlas.initialize(*frame.Device);
            m_Device = std::move(gpu);
        }
        if (m_Device->Ready)
        {
            m_Device->Pipeline.bind(frame, m_Device->Atlas);
            for (const auto& item : m_Current) append(frame, item);
            flush(frame);
        }
        m_Current.clear();
    }

    void TextRenderer::stop()
    {
        std::lock_guard lock(m_Mutex);
        m_Incoming.clear();
        m_Current.clear();
        m_Vertices.clear();
        m_Batches.clear();
        m_Device.reset();
    }

    void TextRenderer::append(const blackout::OutputFrame& frame, const Submission& item)
    {
        const auto& p = item.Paint;
        if (!(p.RGBA >> 24))
            return;
        const bool logical = p.ReferenceWidth > 0;
        const float sx = logical ? frame.ViewWidth / p.ReferenceWidth : 1, sy = logical ? frame.ViewHeight / p.ReferenceHeight : 1;
        const float left = logical ? frame.ViewLeft : 0, top = logical ? frame.ViewTop : 0;
        const float xx = sx * p.XX, xy = sy * p.XY, yx = sx * p.YX, yy = sy * p.YY;
        const float magnification = std::max(std::hypot(xx, xy), std::hypot(yx, yy));
        if (!std::isfinite(magnification) || magnification <= 0)
            return;
        D3D12_RECT clip{ 0, 0, static_cast<LONG>(frame.Width), static_cast<LONG>(frame.Height) };
        if (p.Clipped)
        {
            const auto edge = [](float v, LONG limit)
            {
                return static_cast<LONG>(std::clamp(v, 0.f, float(limit)));
            };
            clip = { edge(std::floor(left + sx * p.Clip.Left), clip.right), edge(std::floor(top + sy * p.Clip.Top), clip.bottom), edge(std::ceil(left + sx * p.Clip.Right), clip.right), edge(std::ceil(top + sy * p.Clip.Bottom), clip.bottom) };
            if (clip.right <= clip.left || clip.bottom <= clip.top)
                return;
        }
        const auto vertex = [&](float x, float y, float u, float v)
        {
            return TextVertex{ left + p.X * sx + xx * x + yx * y, top + p.Y * sy + xy * x + yy * y, u / GlyphAtlas::Size, v / GlyphAtlas::Size, p.RGBA };
        };
        auto& atlas = m_Device->Atlas;
        auto& factory = *FontLibrary::instance().engine().factory();
        for (const auto& run : item.Layout->runs())
        {
            const auto quarters = static_cast<std::uint16_t>(std::round(std::clamp(run.Size * magnification * 4.f, 1.f, 3072.f)));
            const auto logicalPerPixel = run.Size * 4.f / quarters;
            for (const auto& glyph : run.Glyphs)
            {
                AtlasGlyph cell;
                auto fetch = [&]
                {
                    return atlas.obtain(frame, factory, *run.Face.Get(), glyph.Index, quarters, run.Sideways, cell);
                };
                auto result = fetch();
                if (result == GlyphAtlas::Result::Flush)
                {
                    flush(frame);
                    result = fetch();
                }
                if (result != GlyphAtlas::Result::Found)
                    continue;
                const auto b = cell.Bounds;
                if (b.left >= b.right || b.top >= b.bottom)
                    continue;
                const float x0 = glyph.X + b.left * logicalPerPixel, x1 = glyph.X + b.right * logicalPerPixel;
                const float y0 = glyph.Y + b.top * logicalPerPixel, y1 = glyph.Y + b.bottom * logicalPerPixel;
                const float u = cell.X, v = cell.Y, u1 = u + b.right - b.left, v1 = v + b.bottom - b.top;
                if (m_Vertices.size() >= 65532)
                    flush(frame);
                if (m_Batches.empty() || !EqualRect(&m_Batches.back().Clip, &clip))
                    m_Batches.push_back({ clip, static_cast<std::uint32_t>(m_Vertices.size()), 0 });
                const auto a = vertex(x0, y0, u, v), c = vertex(x1, y1, u1, v1);
                m_Vertices.insert(m_Vertices.end(), { a, vertex(x1, y0, u1, v), c, a, c, vertex(x0, y1, u, v1) });
                m_Batches.back().Count += 6;
            }
        }
    }

    void TextRenderer::flush(const blackout::OutputFrame& frame)
    {
        m_Device->Atlas.upload(*frame.Commands);
        blackout::FrameUpload data{};
        auto bytes = m_Vertices.size() * sizeof(TextVertex);
        if (bytes && frame.allocate(bytes, alignof(TextVertex), data))
        {
            std::memcpy(data.Data, m_Vertices.data(), bytes);
            for (const auto& batch : m_Batches) m_Device->Pipeline.draw(frame, data, batch.First, batch.Count, batch.Clip);
        }
        m_Batches.clear();
        m_Vertices.clear();
        m_Device->Atlas.finishBatch();
    }
}
