#include "RowReveal.hpp"
#include <algorithm>
#include <cmath>
#include <string>

namespace ui
{
    namespace
    {
        uint32_t firstPlacement(ClipHandle holder, int depth)
        {
            uint32_t first = UINT32_MAX;
            visitPlacements(holder, UINT32_MAX, [&](unsigned frame, const FrameCommand& command)
            {
                if (command.Depth != static_cast<uint32_t>(depth))
                    return true;
                first = frame;
                return false;
            });
            return first;
        }

        float rowY(ClipHandle clip)
        {
            return clip->Transform.Y;
        }

        bool looksLikeRowFlash(const blackout::MenuFrame& frameAPI, ClipHandle part, std::span<const ClipHandle> rows, std::span<const float> authoredRows)
        {
            if (!blackout::movie::character(part) || named(part) || depth(part) >= 16384)
                return false;
            const auto child = firstChild(part);
            if (!child || std::abs(child->Transform.A) < 8.f)
                return false;
            const auto matchesY = [y = rowY(part)](float position)
            {
                return std::abs(position - y) < 6.f;
            };
            if (std::ranges::none_of(authoredRows, matchesY) && std::ranges::none_of(rows, matchesY, rowY))
                return false;
            float bounds[4]{};
            if (!frameAPI.stageBounds(part.address(), bounds, true))
                return false;
            const float h = bounds[3] - bounds[1], w = bounds[2] - bounds[0];
            return h > 5.f && h < 40.f && w > 4 * h;
        }
    }

    void RowReveal::update(const blackout::MenuFrame& frameAPI, ClipHandle holder, bool textAnim, std::span<const ClipHandle> rows, int sourceDepth, float widthScale, bool showSweep, bool revealRows, std::span<const float> authoredRows)
    {
        if (!holder || !blackout::movie::character(holder) || rows.empty())
            return;
        auto frame = holder->Data->Frame;
        if (holder != m_Holder || frame < m_LastFrame)
        {
            *this = {};
            m_Holder = holder;
        }
        m_LastFrame = frame;
        // The Options text and its flash share one clock, including when the native
        // player advances several frames at once. The navigation ring stays intact.
        constexpr unsigned framesPerRow = 2;
        if (revealRows)
        {
            if (!m_CheckedOpening)
            {
                m_OpeningFrame = firstPlacement(holder, sourceDepth);
                m_CheckedOpening = true;
            }
            if (!m_RowsRevealed && m_OpeningFrame != UINT32_MAX)
            {
                const size_t visible = frame < m_OpeningFrame ? 0 : 1 + (frame - m_OpeningFrame) / framesPerRow;
                for (size_t i = 0; i < rows.size(); ++i) showClip(rows[i], i < visible);
                m_RowsRevealed = visible >= rows.size();
            }
        }
        else if (m_CheckedOpening)
        {
            if (!m_RowsRevealed && m_OpeningFrame != UINT32_MAX)
                for (auto row : rows) showClip(row, true);
            m_CheckedOpening = false;
            m_RowsRevealed = false;
        }
        m_Geometry.update(frameAPI, holder, rows, widthScale, showSweep);
        if (!m_Character)
        {
            ClipHandle source;
            if (sourceDepth >= 0)
                source = childAtDepth(holder, sourceDepth);
            else
                for (auto part = firstChild(holder); part; part = part->Next)
                {
                    if (looksLikeRowFlash(frameAPI, part, rows, authoredRows))
                    {
                        source = part;
                        break;
                    }
                }
            if (!blackout::movie::character(source))
                return;
            auto age = source->Data->Frame;
            if (age >= character(source)->Count || age > frame)
                return;
            if (!frameAPI.setMember(holder.address(), "RC_RevealSource", source.address()))
                return;
            m_Character = character(source);
            m_FirstFrame = frame - age;
        }
        // Each authored square is replaced by the copies over the actual button rows.
        const bool ordered = revealRows && m_OpeningFrame != UINT32_MAX;
        const unsigned elapsed = frame - (ordered ? m_OpeningFrame : m_FirstFrame);
        for (auto part = firstChild(holder); part; part = part->Next)
        {
            if (depth(part) >= 16384)
                continue;
            // Some pages use several rectangle characters for the same row effect.
            if (character(part) == m_Character || (frame >= m_FirstFrame && frame - m_FirstFrame < 20 && looksLikeRowFlash(frameAPI, part, rows, authoredRows)))
                showClip(part, false);
        }
        // Stagger placement, but let each instance play the full authored fade.
        const auto duration = m_Character->Count;
        const size_t spread = std::min<size_t>(9, 3 * (rows.size() - 1));
        for (size_t i = rows.size(); i < m_Copies.size(); ++i)
            if (m_Copies[i])
                showClip(m_Copies[i], false);
        m_Copies.resize(rows.size());
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto start = ordered ? i * framesPerRow : rows.size() == 1 ? 0
                                                                             : (i * spread + (rows.size() - 1) / 2) / (rows.size() - 1);
            auto& part = m_Copies[i];
            if (elapsed < start || elapsed >= start + duration)
            {
                if (part)
                    showClip(part, false);
                continue;
            }
            if (!part)
            {
                auto name = "RC_Reveal" + std::to_string(i);
                auto depth = std::to_string(1024 + i);
                const char* path = textAnim ? "_level4.Main.TextAnim.RC_RevealSource" : "_level4.Main.RC_RevealSource";
                part = ClipHandle(frameAPI.duplicate(holder.address(), path, name.c_str(), depth.c_str()));
                if (!part)
                    continue;
            }
            showClip(part, true);
            m_Geometry.alignFlash(frameAPI, part, rows[i]);
        }
    }
}
