#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <foundry/text/reconstruction/FontTable.hpp>
#include <foundry/text/reconstruction/Outline.hpp>
#include <foundry/text/reconstruction/ScalableFont.hpp>
#include <limits>
#include <optional>
#include <string>
#include <tuple>

namespace foundry::text
{
    namespace
    {
        constexpr int EM = 2048;
        constexpr std::uint32_t Checksum = 0xb1b0afba;

        int units(double value)
        {
            return int(std::lround(std::clamp(value * EM, -16000., 16000.)));
        }

        // The small font's ©, ® and ™, which it draws too small to trace, the C and R
        // touching their rings: traced from the big font's instead.
        constexpr std::array<std::uint16_t, 3> Borrowed = { 0xA9, 0xAE, 0x2122 };

        // The big font's glyph of code, where it is one borrowed, fitted into cell; none
        // otherwise.
        std::optional<Outline> borrow(const BitmapFace* big, std::uint16_t code, GlyphCell cell)
        {
            if (!big || std::ranges::find(Borrowed, code) == Borrowed.end())
                return std::nullopt;
            const auto found = big->Glyphs.find(code);
            if (found == big->Glyphs.end() || !found->second.Cell.H || !found->second.Cell.W)
                return std::nullopt;
            const GlyphCell from = found->second.Cell;
            std::optional<Outline> outline = OutlineTracer::trace(*big, from);
            if (!outline || outline->empty())
                return std::nullopt;
            const double across = double(cell.W) / from.W, down = double(cell.H) / from.H;
            for (auto& contour : *outline)
                for (auto& point : contour)
                {
                    point.X *= across;
                    point.Y *= down;
                }
            return outline;
        }

        struct Bounds
        {
            int Left = {}, Bottom = {}, Right = {}, Top = {};

            void write(FontTable& table) const
            {
                for (int n : { Left, Bottom, Right, Top }) table.word(n);
            }
        };

        struct GlyphData
        {
            FontTable Data;
            Bounds Box;
            int Advance = {}, Points = {}, Contours = {};
        };

        GlyphData encode(const BitmapFace& face, const BitmapGlyph& glyph, const Outline& outline, float baseline)
        {
            GlyphData result;
            result.Advance = std::max(0, units(glyph.Advance * face.ScaleX));
            if (outline.empty())
                return result;
            std::vector<int> ends, xs, ys;
            std::vector<std::uint8_t> flags;
            for (auto& contour : outline)
            {
                if (contour.size() < 3 || xs.size() + contour.size() > 32767)
                    return {};
                for (auto& p : contour)
                {
                    xs.push_back(units((glyph.Left + p.X / face.Width) * face.ScaleX));
                    ys.push_back(units(baseline - (glyph.Top + p.Y / face.Height) * face.ScaleY));
                    flags.push_back(p.OnCurve);
                }
                ends.push_back(static_cast<int>(xs.size()) - 1);
            }
            auto [left, right] = std::minmax_element(xs.begin(), xs.end());
            auto [bottom, top] = std::minmax_element(ys.begin(), ys.end());
            result.Box = { *left, *bottom, *right, *top };
            result.Points = static_cast<int>(xs.size());
            result.Contours = static_cast<int>(ends.size());
            auto& table = result.Data;
            table.word(result.Contours);
            result.Box.write(table);
            for (int end : ends) table.word(end);
            table.word(0);
            table.Bytes.insert(table.Bytes.end(), flags.begin(), flags.end());
            for (auto* axis : { &xs, &ys })
            {
                int last = 0;
                for (int p : *axis)
                {
                    table.word(p - last);
                    last = p;
                }
            }
            return result;
        }

        void searchHeader(FontTable& table, unsigned count, unsigned stride)
        {
            auto power = std::bit_floor(count);
            table.word(power * stride);
            table.word(std::bit_width(power) - 1);
            table.word((count - power) * stride);
        }

        FontTable characterMap(const std::map<std::uint16_t, int>& codes)
        {
            struct Segment
            {
                int First, Last, Delta;
            };

            std::vector<Segment> ranges;
            for (auto [code, index] : codes)
            {
                int delta = index - code;
                if (!ranges.empty() && ranges.back().Last + 1 == code && ranges.back().Delta == delta)
                    ranges.back().Last = code;
                else
                    ranges.push_back({ code, code, delta });
            }
            ranges.push_back({ 65535, 65535, 1 });
            FontTable t;
            t.word(0);
            t.word(1);
            t.word(3);
            t.word(1);
            t.wide(12);
            t.word(4);
            t.word(static_cast<int>(16 + 8 * ranges.size()));
            t.word(0);
            t.word(static_cast<int>(2 * ranges.size()));
            searchHeader(t, static_cast<unsigned>(ranges.size()), 2);
            for (auto r : ranges) t.word(r.Last);
            t.word(0);
            for (auto r : ranges) t.word(r.First);
            for (auto r : ranges) t.word(r.Delta);
            for (std::size_t i = 0; i < ranges.size(); ++i) t.word(0);
            return t;
        }

        FontTable names(std::string_view family)
        {
            FontTable t, strings;
            std::string postscript(family);
            std::erase(postscript, ' ');
            const std::array<std::pair<int, std::string_view>, 6> records = { { { 1, family }, { 2, "Regular" }, { 3, postscript }, { 4, family }, { 5, "Version 1.0" }, { 6, postscript } } };
            t.word(0);
            t.word(records.size());
            t.word(6 + 12 * records.size());
            for (auto [id, name] : records)
            {
                for (int v : { 3, 1, 0x409, id, int(name.size() * 2), int(strings.Bytes.size()) }) t.word(v);
                for (auto c : name) strings.word(static_cast<unsigned char>(c));
            }
            t.Bytes.insert(t.Bytes.end(), strings.Bytes.begin(), strings.Bytes.end());
            return t;
        }

        using Tables = std::map<std::string, FontTable>;

        std::vector<std::uint8_t> assemble(Tables& tables)
        {
            FontTable sfnt;
            sfnt.wide(0x10000);
            sfnt.word(static_cast<int>(tables.size()));
            searchHeader(sfnt, static_cast<unsigned>(tables.size()), 16);
            std::size_t offset = 12 + 16 * tables.size(), head = 0;
            for (auto& [tag, data] : tables)
            {
                sfnt.tag(tag);
                sfnt.wide(data.checksum());
                sfnt.wide(static_cast<std::uint32_t>(offset));
                sfnt.wide(static_cast<std::uint32_t>(data.Bytes.size()));
                if (tag == "head")
                    head = offset;
                data.pad();
                offset += data.Bytes.size();
            }
            for (auto& [tag, data] : tables) sfnt.Bytes.insert(sfnt.Bytes.end(), data.Bytes.begin(), data.Bytes.end());
            sfnt.patch(head + 8, Checksum - sfnt.checksum());
            return std::move(sfnt.Bytes);
        }
    }

    std::vector<std::uint8_t> ScalableFont::build(const BitmapFace& face, std::string_view family, std::uint64_t fingerprint, const BitmapFace* big)
    {
        if (face.Glyphs.empty() || face.Glyphs.size() > 4096 || face.Width <= 0 || face.Height <= 0 || family.empty() || family.size() > 100)
            return {};
        const auto baseline = face.baseline();
        std::map<GlyphCell, std::optional<Outline>> outlines;
        std::map<std::tuple<GlyphCell, float, float, float>, int> aliases;
        std::vector<GlyphData> glyphs(1);
        std::map<std::uint16_t, int> codes;
        for (auto& [code, g] : face.Glyphs)
        {
            if (code == 0 || code == 65535 || (code >= 0xd800 && code <= 0xdfff) || g.Artwork)
                continue;
            if (g.Cell.H && g.Cell.W)
                if (const auto lent = borrow(big, code, g.Cell))
                {
                    auto glyph = encode(face, g, *lent, baseline);
                    if (glyph.Points)
                    {
                        codes.emplace(code, static_cast<int>(glyphs.size()));
                        glyphs.push_back(std::move(glyph));
                        continue;
                    }
                }
            auto key = std::tuple{ g.Cell, g.Left, g.Top, g.Advance };
            if (auto it = aliases.find(key); it != aliases.end())
            {
                codes.emplace(code, it->second);
                continue;
            }
            const bool blank = !g.Cell.H;
            if (blank && code != 32 && code != 160)
                continue;
            auto [it, inserted] = outlines.try_emplace(g.Cell);
            if (inserted)
                it->second = blank ? std::optional<Outline>(Outline{}) : OutlineTracer::trace(face, g.Cell);
            if (!it->second)
                continue;
            auto glyph = encode(face, g, *it->second, baseline);
            if (!blank && !glyph.Points)
                continue;
            int index = static_cast<int>(glyphs.size());
            aliases.emplace(key, index);
            codes.emplace(code, index);
            glyphs.push_back(std::move(glyph));
        }
        if (glyphs.size() < 2)
            return {};
        Tables tables;
        tables["BKID"].wide(static_cast<std::uint32_t>(fingerprint >> 32));
        tables["BKID"].wide(static_cast<std::uint32_t>(fingerprint));
        auto& loca = tables["loca"];
        auto& glyf = tables["glyf"];
        auto& hmtx = tables["hmtx"];
        Bounds box;
        int maxPoints = 0, maxContours = 0, maxAdvance = 0, minRight = 0, maxExtent = 0, totalAdvance = 0;
        for (auto& g : glyphs)
        {
            loca.wide(static_cast<std::uint32_t>(glyf.Bytes.size()));
            glyf.Bytes.insert(glyf.Bytes.end(), g.Data.Bytes.begin(), g.Data.Bytes.end());
            glyf.pad();
            hmtx.word(g.Advance);
            hmtx.word(g.Box.Left);
            box.Left = std::min(box.Left, g.Box.Left);
            box.Right = std::max(box.Right, g.Box.Right);
            box.Bottom = std::min(box.Bottom, g.Box.Bottom);
            box.Top = std::max(box.Top, g.Box.Top);
            maxAdvance = std::max(maxAdvance, g.Advance);
            totalAdvance += g.Advance;
            minRight = std::min(minRight, g.Advance - g.Box.Right);
            maxExtent = std::max(maxExtent, g.Box.Right);
            maxPoints = std::max(maxPoints, g.Points);
            maxContours = std::max(maxContours, g.Contours);
        }
        if (!maxPoints)
            return {};
        loca.wide(static_cast<std::uint32_t>(glyf.Bytes.size()));
        auto& head = tables["head"];
        head.wide(0x10000);
        head.wide(0x10000);
        head.wide(0);
        head.wide(0x5f0f3cf5);
        head.word(3);
        head.word(EM);
        // Deterministic OpenType timestamps at the Unix epoch.
        for (int i = 0; i < 2; ++i)
        {
            head.wide(0);
            head.wide(2082844800u);
        }
        box.write(head);
        for (int n : { 0, 8, 2, 1, 0 }) head.word(n);
        const int ascent = std::max(1, units(baseline)), descent = std::min(0, ascent - units(face.LineSpacing));
        const int gap = units(face.LineSpacing) - ascent + descent;
        const int count = static_cast<int>(glyphs.size());
        auto& hhea = tables["hhea"];
        hhea.wide(0x10000);
        for (int n : { ascent, descent, gap, maxAdvance, box.Left, minRight, maxExtent, 1, 0, 0, 0, 0, 0, 0, 0, count }) hhea.word(n);
        auto& maxp = tables["maxp"];
        maxp.wide(0x10000);
        for (int n : { count, maxPoints, maxContours, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0 }) maxp.word(n);
        auto& os = tables["OS/2"];
        os.word(4);
        os.word(totalAdvance / count);
        os.word(400);
        os.word(5);
        os.word(0);
        for (int n : { 1331, 1331, 0, 143, 1331, 1331, 0, 983, 102, 512, 0 }) os.word(n);
        os.Bytes.resize(42);
        os.wide(1);
        os.wide(0);
        os.wide(0);
        os.wide(0);
        os.tag("BLKO");
        os.word(0xc0);
        for (int n : { int(codes.begin()->first), int(codes.rbegin()->first), ascent, descent, gap, box.Top, -box.Bottom }) os.word(n);
        os.wide(0);
        os.wide(0);
        auto glyphHeight = [&](std::uint16_t code)
        {
            auto it = codes.find(code);
            return it == codes.end() ? 0 : glyphs[it->second].Box.Top;
        };
        for (int n : { glyphHeight('x'), glyphHeight('H'), 0, 32, 1 }) os.word(n);
        auto& post = tables["post"];
        post.wide(0x30000);
        post.Bytes.resize(32);
        auto& gasp = tables["gasp"];
        for (int n : { 1, 1, 65535, 10 }) gasp.word(n);
        tables["cmap"] = characterMap(codes);
        tables["name"] = names(family);
        return assemble(tables);
    }

}
