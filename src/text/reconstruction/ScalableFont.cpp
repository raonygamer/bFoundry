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
        constexpr int EM = 2048;                       ///< TrueType design units per em.
        constexpr std::uint32_t Checksum = 0xb1b0afba; ///< Required checksum of the assembled TrueType font.

        /// Quantizes a metric in ems with headroom for signed coordinate deltas.
        ///
        /// @param value Metric in ems.
        /// @return Rounded design units limited to plus or minus 16000.
        int Units(double value)
        {
            return int(std::lround(std::clamp(value * EM, -16000., 16000.)));
        }

        /// Characters whose outlines may come from the larger face.
        ///
        /// @note The small font draws ©, ® and ™ too small to trace reliably. The C and R touch their rings.
        constexpr std::array<std::uint16_t, 3> Borrowed = { 0xA9, 0xAE, 0x2122 };

        /// Traces a borrowed large glyph and scales it to fit the target cell.
        ///
        /// @param big Optional larger bitmap face.
        /// @param code Character code to look up.
        /// @param cell Destination rectangle controlling the horizontal and vertical scale.
        /// @return Rescaled outline, or no value for other characters, an unavailable source or a failed trace.
        std::optional<Outline> Borrow(const BitmapFace* big, std::uint16_t code, GlyphCell cell)
        {
            if (!big || std::ranges::find(Borrowed, code) == Borrowed.end())
                return std::nullopt;
            const auto found = big->Glyphs.find(code);
            if (found == big->Glyphs.end() || !found->second.Cell.H || !found->second.Cell.W)
                return std::nullopt;
            const GlyphCell from = found->second.Cell;
            std::optional<Outline> outline = OutlineTracer::Trace(*big, from);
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

        /// Glyph or font bounds in upward-positive design coordinates.
        struct Bounds
        {
            int Left = {},   ///< Minimum x.
                Bottom = {}, ///< Minimum y.
                Right = {},  ///< Maximum x.
                Top = {};    ///< Maximum y.

            /// Writes the bounds in TrueType coordinate order.
            ///
            /// @param table Destination for four signed words.
            void Write(FontTable& table) const
            {
                for (int n : { Left, Bottom, Right, Top }) table.Word(n);
            }
        };

        /// Encoded simple glyph with metrics for the font-wide tables.
        struct GlyphData
        {
            FontTable Data;    ///< Glyph record for the glyf table.
            Bounds Box;        ///< Bounds including control points.
            int Advance = {},  ///< Horizontal advance in design units.
                Points = {},   ///< Encoded point count.
                Contours = {}; ///< Encoded contour count.
        };

        /// Converts cell coordinates to baseline-relative TrueType data.
        ///
        /// @param face Source atlas dimensions and scale.
        /// @param glyph Bearings and pen advance for the character.
        /// @param outline Contours relative to the glyph cell.
        /// @param baseline Baseline measured down from the top in ems.
        /// @return Simple glyph, advance alone for whitespace or an empty record for unsupported geometry.
        GlyphData Encode(const BitmapFace& face, const BitmapGlyph& glyph, const Outline& outline, float baseline)
        {
            GlyphData result;
            result.Advance = std::max(0, Units(glyph.Advance * face.ScaleX));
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
                    xs.push_back(Units((glyph.Left + p.X / face.Width) * face.ScaleX));
                    ys.push_back(Units(baseline - (glyph.Top + p.Y / face.Height) * face.ScaleY));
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
            table.Word(result.Contours);
            result.Box.Write(table);
            for (int end : ends) table.Word(end);
            table.Word(0);
            table.Bytes.insert(table.Bytes.end(), flags.begin(), flags.end());
            for (auto* axis : { &xs, &ys })
            {
                int last = 0;
                for (int p : *axis)
                {
                    table.Word(p - last);
                    last = p;
                }
            }
            return result;
        }

        /// Appends search range, entry selector and range shift for a sorted record array.
        ///
        /// @param table Destination immediately after the count field.
        /// @param count Positive record count.
        /// @param stride Record size in bytes.
        void SearchHeader(FontTable& table, unsigned count, unsigned stride)
        {
            auto power = std::bit_floor(count);
            table.Word(power * stride);
            table.Word(std::bit_width(power) - 1);
            table.Word((count - power) * stride);
        }

        /// Builds the format 4 mapping for basic multilingual plane characters.
        ///
        /// @param codes Character codes in ascending order mapped to glyph indices.
        /// @return Encoded cmap table.
        FontTable CharacterMap(const std::map<std::uint16_t, int>& codes)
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
            t.Word(0);
            t.Word(1);
            t.Word(3);
            t.Word(1);
            t.Wide(12);
            t.Word(4);
            t.Word(static_cast<int>(16 + 8 * ranges.size()));
            t.Word(0);
            t.Word(static_cast<int>(2 * ranges.size()));
            SearchHeader(t, static_cast<unsigned>(ranges.size()), 2);
            for (auto r : ranges) t.Word(r.Last);
            t.Word(0);
            for (auto r : ranges) t.Word(r.First);
            for (auto r : ranges) t.Word(r.Delta);
            for (std::size_t i = 0; i < ranges.size(); ++i) t.Word(0);
            return t;
        }

        /// Encodes the regular face names and a space-free PostScript name.
        ///
        /// @param family Family name widened one byte at a time.
        /// @return TrueType name table with US English records.
        FontTable Names(std::string_view family)
        {
            FontTable t, strings;
            std::string postscript(family);
            std::erase(postscript, ' ');
            const std::array<std::pair<int, std::string_view>, 6> records = { { { 1, family }, { 2, "Regular" }, { 3, postscript }, { 4, family }, { 5, "Version 1.0" }, { 6, postscript } } };
            t.Word(0);
            t.Word(records.size());
            t.Word(6 + 12 * records.size());
            for (auto [id, name] : records)
            {
                for (int v : { 3, 1, 0x409, id, int(name.size() * 2), int(strings.Bytes.size()) }) t.Word(v);
                for (auto c : name) strings.Word(static_cast<unsigned char>(c));
            }
            t.Bytes.insert(t.Bytes.end(), strings.Bytes.begin(), strings.Bytes.end());
            return t;
        }

        /// Encoded font tables in directory tag order.
        using Tables = std::map<std::string, FontTable>;

        /// Writes the table directory, appends aligned tables and adjusts the global checksum.
        ///
        /// @param tables Tables to pad in place, including a head table with a zero checksum adjustment.
        /// @return Complete TrueType byte stream.
        std::vector<std::uint8_t> Assemble(Tables& tables)
        {
            FontTable sfnt;
            sfnt.Wide(0x10000);
            sfnt.Word(static_cast<int>(tables.size()));
            SearchHeader(sfnt, static_cast<unsigned>(tables.size()), 16);
            std::size_t offset = 12 + 16 * tables.size(), head = 0;
            for (auto& [tag, data] : tables)
            {
                sfnt.Tag(tag);
                sfnt.Wide(data.GetChecksum());
                sfnt.Wide(static_cast<std::uint32_t>(offset));
                sfnt.Wide(static_cast<std::uint32_t>(data.Bytes.size()));
                if (tag == "head")
                    head = offset;
                data.Pad();
                offset += data.Bytes.size();
            }
            for (auto& [tag, data] : tables) sfnt.Bytes.insert(sfnt.Bytes.end(), data.Bytes.begin(), data.Bytes.end());
            sfnt.Patch(head + 8, Checksum - sfnt.GetChecksum());
            return std::move(sfnt.Bytes);
        }
    }

    std::vector<std::uint8_t> ScalableFont::Build(const BitmapFace& face, std::string_view family, std::uint64_t fingerprint, const BitmapFace* big)
    {
        if (face.Glyphs.empty() || face.Glyphs.size() > 4096 || face.Width <= 0 || face.Height <= 0 || family.empty() || family.size() > 100)
            return {};
        const auto baseline = face.GetBaseline();
        std::map<GlyphCell, std::optional<Outline>> outlines;
        std::map<std::tuple<GlyphCell, float, float, float>, int> aliases;
        std::vector<GlyphData> glyphs(1);
        std::map<std::uint16_t, int> codes;
        for (auto& [code, g] : face.Glyphs)
        {
            if (code == 0 || code == 65535 || (code >= 0xd800 && code <= 0xdfff) || g.Artwork)
                continue;
            if (g.Cell.H && g.Cell.W)
                if (const auto lent = Borrow(big, code, g.Cell))
                {
                    auto glyph = Encode(face, g, *lent, baseline);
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
                it->second = blank ? std::optional<Outline>(Outline{}) : OutlineTracer::Trace(face, g.Cell);
            if (!it->second)
                continue;
            auto glyph = Encode(face, g, *it->second, baseline);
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
        tables["BKID"].Wide(static_cast<std::uint32_t>(fingerprint >> 32));
        tables["BKID"].Wide(static_cast<std::uint32_t>(fingerprint));
        auto& loca = tables["loca"];
        auto& glyf = tables["glyf"];
        auto& hmtx = tables["hmtx"];
        Bounds box;
        int maxPoints = 0, maxContours = 0, maxAdvance = 0, minRight = 0, maxExtent = 0, totalAdvance = 0;
        for (auto& g : glyphs)
        {
            loca.Wide(static_cast<std::uint32_t>(glyf.Bytes.size()));
            glyf.Bytes.insert(glyf.Bytes.end(), g.Data.Bytes.begin(), g.Data.Bytes.end());
            glyf.Pad();
            hmtx.Word(g.Advance);
            hmtx.Word(g.Box.Left);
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
        loca.Wide(static_cast<std::uint32_t>(glyf.Bytes.size()));
        auto& head = tables["head"];
        head.Wide(0x10000);
        head.Wide(0x10000);
        head.Wide(0);
        head.Wide(0x5f0f3cf5);
        head.Word(3);
        head.Word(EM);
        // Deterministic OpenType timestamps at the Unix epoch.
        for (int i = 0; i < 2; ++i)
        {
            head.Wide(0);
            head.Wide(2082844800u);
        }
        box.Write(head);
        for (int n : { 0, 8, 2, 1, 0 }) head.Word(n);
        const int ascent = std::max(1, Units(baseline)), descent = std::min(0, ascent - Units(face.LineSpacing));
        const int gap = Units(face.LineSpacing) - ascent + descent;
        const int count = static_cast<int>(glyphs.size());
        auto& hhea = tables["hhea"];
        hhea.Wide(0x10000);
        for (int n : { ascent, descent, gap, maxAdvance, box.Left, minRight, maxExtent, 1, 0, 0, 0, 0, 0, 0, 0, count }) hhea.Word(n);
        auto& maxp = tables["maxp"];
        maxp.Wide(0x10000);
        for (int n : { count, maxPoints, maxContours, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0 }) maxp.Word(n);
        auto& os = tables["OS/2"];
        os.Word(4);
        os.Word(totalAdvance / count);
        os.Word(400);
        os.Word(5);
        os.Word(0);
        for (int n : { 1331, 1331, 0, 143, 1331, 1331, 0, 983, 102, 512, 0 }) os.Word(n);
        os.Bytes.resize(42);
        os.Wide(1);
        os.Wide(0);
        os.Wide(0);
        os.Wide(0);
        os.Tag("BLKO");
        os.Word(0xc0);
        for (int n : { int(codes.begin()->first), int(codes.rbegin()->first), ascent, descent, gap, box.Top, -box.Bottom }) os.Word(n);
        os.Wide(0);
        os.Wide(0);
        auto glyphHeight = [&](std::uint16_t code)
        {
            auto it = codes.find(code);
            return it == codes.end() ? 0 : glyphs[it->second].Box.Top;
        };
        for (int n : { glyphHeight('x'), glyphHeight('H'), 0, 32, 1 }) os.Word(n);
        auto& post = tables["post"];
        post.Wide(0x30000);
        post.Bytes.resize(32);
        auto& gasp = tables["gasp"];
        for (int n : { 1, 1, 65535, 10 }) gasp.Word(n);
        tables["cmap"] = CharacterMap(codes);
        tables["name"] = Names(family);
        return Assemble(tables);
    }

}
