#include <foundry/ui/scene/DirectCanvas.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace foundry::ui::scene
{
    bool DrawList::Replay(DirectCanvas& canvas) const
    {
        for (const auto& command : commands)
        {
            const Path* const path = command.Type == Command::Kind::Path ? paths[command.Texture].get() : nullptr;
            if (!canvas.Emit(command, std::string_view(characters).substr(command.TextStart, command.TextLength), path))
            {
                return false;
            }
        }
        return true;
    }

    DirectCanvas::DirectCanvas(text::NativeFont& nativeFont) noexcept :
        font(nativeFont)
    {
    }

    std::shared_ptr<const foundry::host::render::DirectFrame> DirectCanvas::Build(const DrawList& list, foundry::host::render::Extent pixels, float scale)
    {
        if (!pixels.Width || !pixels.Height || !(scale > 0.f))
        {
            return {};
        }
        factor = scale;
        frame.Size = pixels;
        const auto generation = font.GetGeneration();
        frame.Vertices.clear();
        frame.Batches.clear();
        clips.assign(1, { 0, 0, pixels.Width, pixels.Height });
        newClip = true;
        if (!list.Replay(*this) || clips.size() != 1 || generation != font.GetGeneration())
        {
            return {};
        }
        if (!image || revision != font.GetRevision())
        {
            const auto bytes = font.GetTexels();
            if (bytes.empty())
            {
                return {};
            }
            auto snapshot = std::make_shared<foundry::host::render::DirectImage>();
            snapshot->Size = { font.GetExtent(), font.GetExtent() };
            snapshot->Texels.assign(bytes.begin(), bytes.end());
            // The one-pixel padding above and left of the first glyph supplies solid coverage.
            snapshot->Texels[3] = std::byte{ 255 };
            image = std::move(snapshot);
            revision = font.GetRevision();
        }
        frame.Image = image;
        // A new glyph may have enlarged the atlas during layout.
        const float uv = 1.f / static_cast<float>(font.GetExtent());
        for (auto& vertex : frame.Vertices)
        {
            vertex.U *= uv;
            vertex.V *= uv;
        }
        return std::make_shared<foundry::host::render::DirectFrame>(std::move(frame));
    }

    void DirectCanvas::Vertex(Point position, Point uv)
    {
        if (newClip)
        {
            frame.Batches.push_back({ clips.back(), static_cast<std::uint32_t>(frame.Vertices.size()), 0 });
            newClip = false;
        }
        frame.Vertices.push_back({ position.X, position.Y, uv.X, uv.Y, colour });
        frame.Batches.back().Count++;
    }

    void DirectCanvas::Quad(Point a, Point b, Point uv0, Point uv1)
    {
        Vertex(a, uv0);
        Vertex({ b.X, a.Y }, { uv1.X, uv0.Y });
        Vertex(b, uv1);
        Vertex(a, uv0);
        Vertex(b, uv1);
        Vertex({ a.X, b.Y }, { uv0.X, uv1.Y });
    }

    void DirectCanvas::Glyphs(Point offset)
    {
        for (const auto& glyph : glyphs)
        {
            Quad(offset + Point{ glyph.Left, glyph.Top }, offset + Point{ glyph.Right, glyph.Bottom }, { glyph.U0, glyph.V0 }, { glyph.U1, glyph.V1 });
        }
    }

    bool DirectCanvas::Emit(const DrawList::Command& command, std::string_view line, const Path* path)
    {
        using Kind = DrawList::Command::Kind;
        const auto& v = command.Values;
        const Point a = { v[0] * factor, v[1] * factor };
        const Point b = { v[2] * factor, v[3] * factor };
        const auto& clip = clips.back();
        if (command.Type == Kind::Clip)
        {
            const float x = static_cast<float>(clip.X);
            const float y = static_cast<float>(clip.Y);
            const float right = x + static_cast<float>(clip.Width);
            const float bottom = y + static_cast<float>(clip.Height);
            const float left = std::clamp(std::round(a.X), x, right);
            const float top = std::clamp(std::round(a.Y), y, bottom);
            clips.push_back({ static_cast<int>(left), static_cast<int>(top), static_cast<std::uint32_t>(std::clamp(std::round(a.X + b.X), left, right) - left), static_cast<std::uint32_t>(std::clamp(std::round(a.Y + b.Y), top, bottom) - top) });
            newClip = true;
            return true;
        }
        if (command.Type == Kind::ClipEnd)
        {
            if (clips.size() == 1)
            {
                return false;
            }
            clips.pop_back();
            newClip = true;
            return true;
        }
        if (!clip.Width || !clip.Height)
        {
            return true;
        }
        colour = 0;
        for (std::size_t i = 0; i < 4; i++)
        {
            colour |= static_cast<std::uint32_t>(std::round(std::clamp(command.Tint[i], 0.f, 1.f) * 255.f)) << (8 * i);
        }
        switch (command.Type)
        {
        case Kind::Rectangle:
            Quad(a, a + b);
            break;
        case Kind::Triangle:
            Vertex(a);
            Vertex(b);
            Vertex({ v[4] * factor, v[5] * factor });
            break;
        case Kind::Line: {
            const Point delta = b - a;
            const float length = std::hypot(delta.X, delta.Y);
            if (length > 0.f)
            {
                const Point normal = Point{ -delta.Y, delta.X } * (0.5f * factor * v[4] / length);
                Vertex(a - normal);
                Vertex(b - normal);
                Vertex(b + normal);
                Vertex(a - normal);
                Vertex(b + normal);
                Vertex(a + normal);
            }
            break;
        }
        case Kind::Text: {
            if (command.Font.Native != &font)
            {
                return false;
            }
            glyphs.clear();
            font.Layout(line, v[2] * factor, 1.f, glyphs);
            const Point origin = { std::round(a.X), std::round(a.Y) };
            if (command.Shadow)
            {
                const auto tint = colour;
                colour &= 0xFF000000;
                Glyphs(origin + Point{ 1.f, 1.f });
                colour = tint;
            }
            Glyphs(origin);
            break;
        }
        case Kind::Path: {
            corners.clear();
            path->Tessellate(Affine::Scaling({ factor, factor }) * Affine{ v[0], v[1], v[2], v[3], v[4], v[5] }, corners);
            const auto solid = colour;
            const float opacity = std::clamp(command.Tint[3], 0.f, 1.f) * 255.f;
            for (const Path::Vertex& corner : corners)
            {
                colour = (solid & 0x00FFFFFF) | static_cast<std::uint32_t>(std::round(opacity * corner.Coverage)) << 24;
                Vertex(corner.Position);
            }
            break;
        }
        default:
            return false;
        }
        return true;
    }
}
