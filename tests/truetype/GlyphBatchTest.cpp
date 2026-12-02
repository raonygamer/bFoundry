#include "truetype/retail/GlyphBatch.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <vector>

namespace
{
    using Batch = retail::GlyphBatch;
    using Vertex = Batch::Vertex;

    Vertex corner(unsigned index, float origin, bool artwork)
    {
        const float x = (index & 1) * 9, y = (index >> 1) * 11;
        return { origin + x + .25f * y, 4 + y - .125f * x, ((artwork ? 40 : 22) + x) / 128, (188 + y) / 256, 0xff88, 17 };
    }

    bool same(const Vertex& a, const Vertex& b)
    {
        return a.X == b.X && a.Y == b.Y && a.U == b.U && a.V == b.V && a.Color == b.Color && a.Reserved == b.Reserved;
    }
}

int main()
{
    Batch batch(128, 256);
    batch.add({ 22, 188, 9, 11 });
    std::vector<Vertex> input;
    for (unsigned i = 0; i < 48; ++i)
    {
        const auto vertex = [&](unsigned index)
        {
            return corner(index, 12.f * i, i % 3 == 1);
        };
        if (!input.empty())
        {
            input.push_back(input.back());
            input.push_back(vertex(0));
        }
        for (unsigned j = 0; j < 4; ++j) input.push_back(vertex(j));
    }
    auto strip = input;
    batch.expand(Batch::Primitive::Strip, input, strip);
    for (std::size_t i = 0; i < strip.size(); ++i)
    {
        const bool artwork = input[i].U >= 40.f / 128;
        if (artwork ? !same(input[i], strip[i]) : strip[i].U < 2 || strip[i].Color != input[i].Color || strip[i].Reserved != input[i].Reserved)
            throw std::runtime_error("Unexpected glyph or artwork vertex");
        if (i && same(input[i - 1], input[i]) && !same(strip[i - 1], strip[i]))
            throw std::runtime_error("Strip connector became visible");
    }
    if (strip.front().X != -2.5f || strip.front().Y != 2.25f ||
        strip.front().U != 24 + 2.f / batch.tileExtent() || strip.front().V != 190 + 2.f / batch.tileExtent())
        throw std::runtime_error("Fringe shifted relative to the glyph outline");

    for (unsigned offset = 0; offset < 6; ++offset)
    {
        auto slice = std::span(input).subspan(offset, 256);
        Batch::Storage output;
        std::ranges::copy(slice, output.begin());
        batch.expand(Batch::Primitive::Strip, slice, output);
        if (!std::equal(output.begin() + 3, output.end() - 3, strip.begin() + offset + 3, same))
            throw std::runtime_error("Full buffer split changed glyph geometry");
    }
    const auto quad = std::span(input).first(4);
    std::array<Vertex, 4> output;
    std::ranges::copy(quad, output.begin());
    batch.expand(Batch::Primitive::Quads, quad, output);
    if (!std::equal(output.begin(), output.end(), strip.begin(), same))
        throw std::runtime_error("Quad and strip geometry differ");
}
