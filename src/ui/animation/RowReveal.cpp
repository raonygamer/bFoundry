#include <foundry/ui/animation/RowReveal.hpp>

#include <foundry/apt/Script.hpp>
#include <foundry/ui/ClipGeometry.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace foundry::ui::animation
{
    namespace
    {
        // Clips the runtime and the movies' scripts make sit at or above this depth.
        constexpr std::int32_t ScriptDepth = 16384;
        // The depths, ActionScript's, the copies are made at.
        constexpr std::int32_t FirstCopyDepth = 1024;
        // The member of the holder that names the flash copied.
        constexpr std::string_view SourceMember = "BO_RevealSource";
        // How close a flash sits to a row it covers, and its shape: a short, wide bar.
        constexpr float RowTolerance = 6.f;
        constexpr float LeastFlashHeight = 5.f;
        constexpr float MostFlashHeight = 40.f;
        constexpr float FlashWidthRatio = 4.f;
        constexpr float LeastFlashScale = 8.f;
        // How many frames into the page its flashes are still looked for, and the most a
        // copy starts after the first.
        constexpr std::uint32_t FlashSearchFrames = 20;
        constexpr std::size_t MostStagger = 9;
        constexpr std::size_t StaggerPerRow = 3;
        constexpr std::uint32_t MostParents = 32;

        // clip's path from level 0, as ActionScript names it.
        std::string pathOf(GPointer<apt::CIH> clip)
        {
            std::vector<std::string_view> names;
            for (std::uint32_t count = 0; clip && clip->Parent && count < MostParents; ++count, clip = clip->Parent)
            {
                names.push_back(clip->name());
            }
            std::string path = std::format("_level{}", apt::AnimationPool::MenuLevel);
            for (auto name = names.rbegin(); name != names.rend(); ++name)
            {
                path += '.';
                path += *name;
            }
            return path;
        }
    }

    bool RowReveal::looksLikeRowFlash(const MenuFrame& frame, GPointer<apt::CIH> part, std::span<const GPointer<apt::CIH>> rows, bool onRow)
    {
        if (!part->character() || !part->name().empty() || part->depth() >= ScriptDepth)
        {
            return false;
        }
        const GPointer<apt::CIH> child = part->firstChild();
        if (!child || std::abs(child->Matrix.A) < LeastFlashScale)
        {
            return false;
        }
        const float y = part->Matrix.Y;
        // A stock row the page does not show has its flash too, below the rows it shows.
        bool placed = false;
        if (onRow)
        {
            placed = std::ranges::any_of(rows, [y](GPointer<apt::CIH> row)
            {
                return std::abs(row->Matrix.Y - y) < RowTolerance;
            });
        }
        else
        {
            placed = y > rows.front()->Matrix.Y - RowTolerance;
        }
        if (!placed)
        {
            return false;
        }
        const std::optional<apt::Bounds> bounds = frame.Geometry.stageBounds(part, true);
        if (!bounds)
        {
            return false;
        }
        const float height = bounds->Bottom - bounds->Top;
        const float width = bounds->Right - bounds->Left;
        return height > LeastFlashHeight && height < MostFlashHeight && width > FlashWidthRatio * height;
    }

    void RowReveal::hideFlashes(const MenuFrame& frame, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, bool searching)
    {
        // Some pages use several characters for the same flash.
        for (GPointer<apt::CIH> part = holder->firstChild(); part; part = part->Next)
        {
            if (part->depth() >= ScriptDepth)
            {
                continue;
            }
            if ((m_Character && part->character() == m_Character) || (searching && looksLikeRowFlash(frame, part, rows, false)))
            {
                part->setVisible(false);
            }
        }
    }

    void RowReveal::update(const MenuFrame& frame, const SelectorLayout& selector, GPointer<apt::CIH> holder, std::span<const GPointer<apt::CIH>> rows, bool animated, const RowRevealStyle& style)
    {
        const GPointer<apt::SpriteInst> holderData = holder ? holder->sprite() : nullptr;
        if (!holderData || !holder->character() || rows.empty())
        {
            return;
        }
        const std::uint32_t at = holderData->Frame;
        if (holder != m_Holder || at < m_LastFrame)
        {
            *this = {};
            m_Holder = holder;
        }
        m_LastFrame = at;
        if (!animated)
        {
            hideFlashes(frame, holder, rows, true);
            for (const GPointer<apt::CIH> copy : m_Copies)
            {
                if (copy)
                {
                    copy->setVisible(false);
                }
            }
            return;
        }
        m_Geometry.update(frame, selector, holder, rows, style.Width, style.StageSpace);
        if (!m_Character)
        {
            GPointer<apt::CIH> source;
            if (style.FlashDepth >= 0)
            {
                source = holder->childAtDepth(style.FlashDepth);
            }
            else
            {
                for (GPointer<apt::CIH> part = holder->firstChild(); part; part = part->Next)
                {
                    if (looksLikeRowFlash(frame, part, rows, true))
                    {
                        source = part;
                        break;
                    }
                }
            }
            const GPointer<apt::SpriteInst> sourceData = source ? source->sprite() : nullptr;
            if (!sourceData || !source->character())
            {
                return;
            }
            const std::uint32_t age = sourceData->Frame;
            if (age >= source->character()->Count || age > at || !frame.Script.setMember(holder.as<apt::Value>(), SourceMember, source.as<apt::Value>()))
            {
                return;
            }
            m_Character = source->character();
            m_FirstFrame = at - age;
        }
        const std::uint32_t elapsed = at - m_FirstFrame;
        // The authored flashes go; the copies over the rows stand for them.
        hideFlashes(frame, holder, rows, elapsed < FlashSearchFrames);
        // Staggered starts, each copy playing the whole authored fade.
        const std::uint32_t duration = m_Character->Count;
        const std::size_t spread = std::min(MostStagger, StaggerPerRow * (rows.size() - 1));
        for (std::size_t index = rows.size(); index < m_Copies.size(); ++index)
        {
            if (m_Copies[index])
            {
                m_Copies[index]->setVisible(false);
            }
        }
        m_Copies.resize(rows.size());
        const std::string source = pathOf(holder) + "." + std::string(SourceMember);
        for (std::size_t index = 0; index < rows.size(); ++index)
        {
            const std::size_t start = rows.size() == 1 ? 0 : (index * spread + (rows.size() - 1) / 2) / (rows.size() - 1);
            GPointer<apt::CIH>& copy = m_Copies[index];
            if (elapsed < start || elapsed >= start + duration)
            {
                if (copy)
                {
                    copy->setVisible(false);
                }
                continue;
            }
            if (!copy)
            {
                copy = frame.Script.duplicateClip(holder, source, std::format("BO_Reveal{}", index), FirstCopyDepth + static_cast<std::int32_t>(index));
                if (!copy)
                {
                    continue;
                }
            }
            copy->setVisible(true);
            m_Geometry.alignFlash(frame, copy, rows[index]);
        }
    }
}
