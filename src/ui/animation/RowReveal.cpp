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
        std::string PathOf(GPointer<apt::CIH> clip)
        {
            std::vector<std::string_view> names;
            for (std::uint32_t count = 0; clip && clip->Parent && count < MostParents; ++count, clip = clip->Parent)
            {
                names.push_back(clip->GetName());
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

    bool RowReveal::LooksLikeRowFlash(const MenuFrame& frame, GPointer<apt::CIH> part, std::span<const GPointer<apt::CIH>> rows, bool onRow)
    {
        if (!part->GetCharacter() || !part->GetName().empty() || part->GetDepth() >= ScriptDepth)
        {
            return false;
        }
        const GPointer<apt::CIH> child = part->GetFirstChild();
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
        const std::optional<apt::Bounds> bounds = frame.Geometry.StageBounds(part, true);
        if (!bounds)
        {
            return false;
        }
        const float height = bounds->Bottom - bounds->Top;
        const float width = bounds->Right - bounds->Left;
        return height > LeastFlashHeight && height < MostFlashHeight && width > FlashWidthRatio * height;
    }

    void RowReveal::HideFlashes(const MenuFrame& frame, GPointer<apt::CIH> container, std::span<const GPointer<apt::CIH>> rows, bool searching)
    {
        // Some pages use several characters for the same flash.
        for (GPointer<apt::CIH> part = container->GetFirstChild(); part; part = part->Next)
        {
            if (part->GetDepth() >= ScriptDepth)
            {
                continue;
            }
            if ((character && part->GetCharacter() == character) || (searching && LooksLikeRowFlash(frame, part, rows, false)))
            {
                part->SetVisible(false);
            }
        }
    }

    void RowReveal::Update(const MenuFrame& frame, const SelectorLayout& selector, GPointer<apt::CIH> container, std::span<const GPointer<apt::CIH>> rows, bool animated, const RowRevealStyle& style)
    {
        const GPointer<apt::SpriteInst> holderData = container ? container->GetSprite() : nullptr;
        if (!holderData || !container->GetCharacter() || rows.empty())
        {
            return;
        }
        const std::uint32_t at = holderData->Frame;
        if (container != holder || at < lastFrame)
        {
            *this = {};
            holder = container;
        }
        lastFrame = at;
        if (!animated)
        {
            HideFlashes(frame, container, rows, true);
            for (const GPointer<apt::CIH> copy : copies)
            {
                if (copy)
                {
                    copy->SetVisible(false);
                }
            }
            return;
        }
        geometry.Update(frame, selector, container, rows, style.Width, style.StageSpace);
        if (!character)
        {
            GPointer<apt::CIH> source;
            if (style.FlashDepth >= 0)
            {
                source = container->ChildAtDepth(style.FlashDepth);
            }
            else
            {
                for (GPointer<apt::CIH> part = container->GetFirstChild(); part; part = part->Next)
                {
                    if (LooksLikeRowFlash(frame, part, rows, true))
                    {
                        source = part;
                        break;
                    }
                }
            }
            const GPointer<apt::SpriteInst> sourceData = source ? source->GetSprite() : nullptr;
            if (!sourceData || !source->GetCharacter())
            {
                return;
            }
            const std::uint32_t age = sourceData->Frame;
            if (age >= source->GetCharacter()->Count || age > at || !frame.Script.SetMember(container.As<apt::Value>(), SourceMember, source.As<apt::Value>()))
            {
                return;
            }
            character = source->GetCharacter();
            firstFrame = at - age;
        }
        const std::uint32_t elapsed = at - firstFrame;
        // The authored flashes go; the copies over the rows stand for them.
        HideFlashes(frame, container, rows, elapsed < FlashSearchFrames);
        // Staggered starts, each copy playing the whole authored fade.
        const std::uint32_t duration = character->Count;
        const std::size_t spread = std::min(MostStagger, StaggerPerRow * (rows.size() - 1));
        for (std::size_t index = rows.size(); index < copies.size(); ++index)
        {
            if (copies[index])
            {
                copies[index]->SetVisible(false);
            }
        }
        copies.resize(rows.size());
        const std::string source = PathOf(container) + "." + std::string(SourceMember);
        for (std::size_t index = 0; index < rows.size(); ++index)
        {
            const std::size_t start = rows.size() == 1 ? 0 : (index * spread + (rows.size() - 1) / 2) / (rows.size() - 1);
            GPointer<apt::CIH>& copy = copies[index];
            if (elapsed < start || elapsed >= start + duration)
            {
                if (copy)
                {
                    copy->SetVisible(false);
                }
                continue;
            }
            if (!copy)
            {
                copy = frame.Script.DuplicateClip(container, source, std::format("BO_Reveal{}", index), FirstCopyDepth + static_cast<std::int32_t>(index));
                if (!copy)
                {
                    continue;
                }
            }
            copy->SetVisible(true);
            geometry.AlignFlash(frame, copy, rows[index]);
        }
    }
}
