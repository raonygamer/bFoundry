#include <blackout/ui/animation/PreviewStage.hpp>

#include <blackout/apt/AptValue.hpp>
#include <blackout/ui/ClipGeometry.hpp>

#include <algorithm>
#include <bit>
#include <cmath>

namespace blackout::ui::animation
{
    namespace
    {
        // How long the window takes to open or close.
        constexpr float OpenSeconds = .35f;
        constexpr float StageWidth = 640.f;
        // The opening once open, as fractions of the view's width.
        constexpr float WindowLeft = .045f;
        constexpr float WindowRight = .53f;
        constexpr std::int32_t LeftCurtainDepth = 1;
        constexpr std::string_view MainName = "Main";
        constexpr std::string_view SelectorName = "ButtonSelector";
        // The selector's parts by depth; its box and the sweep over it span the two ticks.
        constexpr std::int32_t SelectorBox = 1;
        constexpr std::int32_t SelectorLeftArm = 3;
        constexpr std::int32_t SelectorRightTick = 7;
        constexpr std::int32_t SelectorLeftTick = 9;
        constexpr std::int32_t SelectorSweep = 11;
        // How long the curtains stand before that place counts as their rest; the menu's own
        // overshoot pauses for less.
        constexpr float RestingSeconds = .5f;
        // Once the preview is gone, how long a page stands at rest before its curtains are
        // its own again, and the longest they are held for it.
        constexpr float ArrivedSeconds = .15f;
        constexpr float LongestHeld = 2.5f;
        // The longest step the window takes, so that a stall does not jump it.
        constexpr float LongestStep = .1f;
        // In stage units.
        constexpr float StillWithin = .05f;
        constexpr float AtRestWithin = .5f;
        // The curtains' translucent sheets, told from their solid rails by alpha, and how
        // solid they become.
        constexpr float SheetFrom = .5f;
        constexpr float SheetTo = .98f;
        constexpr float Darkened = .97f;
        // Bounds the walk up from a clip to the page.
        constexpr std::uint32_t MostLevels = 32;

        float alpha(GPointer<const apt::CIH> clip) noexcept
        {
            return std::bit_cast<float>(clip->CXForm.Words[0]);
        }

        bool sheet(GPointer<const apt::CIH> clip) noexcept
        {
            const float value = alpha(clip);
            return value > SheetFrom && value < SheetTo;
        }

        bool sheeted(GPointer<const apt::CIH> curtain) noexcept
        {
            for (GPointer<apt::CIH> child = curtain->firstChild(); child; child = child->Next)
            {
                if (sheet(child))
                {
                    return true;
                }
            }
            return false;
        }
    }

    bool PreviewStage::Curtains::closeTo(const Curtains& other, float within) const noexcept
    {
        return std::abs(Left - other.Left) <= within && std::abs(Right - other.Right) <= within;
    }

    void PreviewStage::clear() noexcept
    {
        m_Wanted = m_Held = false;
        m_Main = nullptr;
        m_Values.clear();
        m_Time = m_Shift = 0.f;
    }

    void PreviewStage::bind(const MenuFrame& frame, std::int32_t curtainDepth, GPointer<apt::CIH> holder, std::vector<bjit::Address> values)
    {
        const GPointer<apt::CIH> main = frame.Main;
        const GPointer<apt::CIH> left = main->childAtDepth(LeftCurtainDepth);
        const GPointer<apt::CIH> right = main->childAtDepth(curtainDepth);
        // Asked of hidden curtains too, which have bounds all the same.
        const std::optional<apt::Bounds> first = left ? frame.Geometry.stageBounds(left, true) : std::nullopt;
        const std::optional<apt::Bounds> second = right ? frame.Geometry.stageBounds(right, true) : std::nullopt;
        if (!first || !second || !(first->Right > first->Left) || !(second->Right > second->Left))
        {
            m_Main = nullptr;
            return;
        }
        // Another layout's curtains are not held where these rest.
        if (m_CurtainDepth != curtainDepth)
        {
            m_Held = false;
        }
        m_Main = main;
        m_Holder = holder;
        m_Values = std::move(values);
        m_CurtainDepth = curtainDepth;
        m_Inset = ClipGeometry::stageInset();
        m_LeftEdge = first->Right - left->Matrix.X * main->Matrix.A;
        m_RightEdge = second->Left - right->Matrix.X * main->Matrix.A;
    }

    const PreviewStage::Curtains* PreviewStage::rest() const
    {
        const auto found = m_Rests.find(m_CurtainDepth);
        return found == m_Rests.end() ? nullptr : &found->second;
    }

    float PreviewStage::openness() const noexcept
    {
        return m_Time * m_Time * (3.f - 2.f * m_Time);
    }

    PreviewStage::Page PreviewStage::find(GPointer<apt::CIH> root) const
    {
        // The page may have been loaded again since the last step, so its clip is looked
        // for among the live ones.
        Page loaded;
        for (GPointer<apt::CIH> child = root->firstChild(); child; child = child->Next)
        {
            const bool bound = child == m_Main;
            if (!bound && !(m_Held && apt::sameName(child->name(), MainName)))
            {
                continue;
            }
            const Page page = { child, child->childAtDepth(LeftCurtainDepth), child->childAtDepth(m_CurtainDepth) };
            if (!page.Left || !page.Right || !(child->Matrix.A > 0.f && child->Matrix.D > 0.f))
            {
                continue;
            }
            if (bound)
            {
                return page;
            }
            if (sheeted(page.Left) && sheeted(page.Right))
            {
                loaded = page;
            }
        }
        return loaded;
    }

    void PreviewStage::hold(const Curtains& pose, bool bound, float seconds)
    {
        m_Still = pose.closeTo(m_Seen, StillWithin) ? m_Still + seconds : 0.f;
        m_Seen = pose;
        m_Unwanted = m_Wanted || m_Time > 0.f ? 0.f : m_Unwanted + seconds;
        // A page standing still is at its rest, with or without the window: the menu's own
        // overshoot pauses for less.
        if (bound && m_Still >= RestingSeconds)
        {
            m_Rests[m_CurtainDepth] = pose;
        }
        if (m_Wanted)
        {
            m_Held = rest() != nullptr;
        }
        else if (m_Held && !(m_Time > 0.f))
        {
            m_Held = !(bound && m_Still >= ArrivedSeconds && pose.closeTo(*rest(), AtRestWithin)) && m_Unwanted < LongestHeld;
        }
    }

    void PreviewStage::present(GPointer<apt::CIH> root)
    {
        if (!m_Main || !root)
        {
            return;
        }
        const Page page = find(root);
        if (!page.Main)
        {
            // Gone before the window closed over it.
            if (!m_Wanted)
            {
                clear();
            }
            return;
        }
        const Clock::time_point now = Clock::now();
        const float seconds = std::min(std::chrono::duration<float>(now - m_Last).count(), LongestStep);
        m_Last = now;
        m_Time = std::clamp(m_Time + (m_Wanted ? seconds : -seconds) / OpenSeconds, 0.f, 1.f);
        const Curtains pose = { page.Left->Matrix.X, page.Right->Matrix.X };
        hold(pose, page.Main == m_Main, seconds);
        m_Shift = 0.f;
        if (!m_Wanted && !(m_Time > 0.f) && !m_Held)
        {
            return;
        }
        const Curtains* const rested = rest();
        const Curtains base = m_Held ? *rested : pose;
        const float scale = page.Main->Matrix.A;
        const float width = StageWidth + 2.f * m_Inset;
        const float left = m_LeftEdge + base.Left * scale;
        const float right = m_RightEdge + base.Right * scale;
        // Open, the curtains stand at the window's edges whatever the page's own do, so
        // that while pages change under the window only the options slide.
        const float openLeft = WindowLeft * width - m_Inset;
        const float openRight = WindowRight * width - m_Inset;
        const float open = openness();
        // The options move over by as much as their page's curtain at rest is short of the
        // window, and keep their own slide; they stop short of the window where the menu's
        // own slide would overshoot into it. A layout not yet seen at rest keeps its options
        // out of the window.
        if (rested)
        {
            m_Shift = (openRight - (m_RightEdge + rested->Right * scale)) * open;
            m_Shift += std::max(0.f, rested->Right - pose.Right) * scale * (m_Held ? 1.f : open);
        }
        else
        {
            m_Shift = std::max(0.f, openRight - right) * open;
        }
        arrange(page, { base.Left + (openLeft - left) * open / scale, base.Right + (openRight - right) * open / scale }, open);
    }

    bool PreviewStage::stays(bjit::Address clip) const noexcept
    {
        return std::ranges::contains(m_Values, clip);
    }

    void PreviewStage::arrange(const Page& page, const Curtains& curtains, float open)
    {
        const GPointer<apt::CIH> main = page.Main;
        const float slide = m_Shift / main->Matrix.A;
        for (GPointer<apt::CIH> child = main->firstChild(); child; child = child->Next)
        {
            if (child == page.Left || child == page.Right)
            {
                move(child, (child == page.Left ? curtains.Left : curtains.Right) - child->Matrix.X);
                darken(child, open);
            }
            else if (apt::sameName(child->name(), SelectorName))
            {
                narrow(child, slide);
            }
            else if (child == m_Holder && child->Matrix.A > 0.f)
            {
                for (GPointer<apt::CIH> row = child->firstChild(); row; row = row->Next)
                {
                    if (!stays(row.address()))
                    {
                        move(row, slide / child->Matrix.A);
                    }
                }
            }
            else if (!stays(child.address()))
            {
                move(child, slide);
            }
        }
    }

    void PreviewStage::move(GPointer<apt::CIH> clip, float distance)
    {
        keep(clip);
        clip->Matrix.X += distance;
    }

    void PreviewStage::narrow(GPointer<apt::CIH> selector, float distance)
    {
        // The left side moves over and the right side stays by the values.
        const GPointer<apt::CIH> left = selector->childAtDepth(SelectorLeftTick);
        const GPointer<apt::CIH> right = selector->childAtDepth(SelectorRightTick);
        if (!left || !right || !(selector->Matrix.A > 0.f))
        {
            return;
        }
        const float start = left->Matrix.X;
        const float end = right->Matrix.X;
        const float own = distance / selector->Matrix.A;
        if (!(end - start > own))
        {
            return;
        }
        const float squeeze = (end - start - own) / (end - start);
        for (GPointer<apt::CIH> part = selector->firstChild(); part; part = part->Next)
        {
            const std::int32_t layer = part->depth();
            if (layer == SelectorLeftArm || layer == SelectorLeftTick)
            {
                move(part, own);
            }
            else if (layer == SelectorBox || layer == SelectorSweep)
            {
                keep(part);
                apt::Matrix& matrix = part->Matrix;
                matrix.X = start + own + (matrix.X - start) * squeeze;
                matrix.A *= squeeze;
            }
        }
    }

    void PreviewStage::darken(GPointer<apt::CIH> curtain, float open)
    {
        for (GPointer<apt::CIH> child = curtain->firstChild(); child; child = child->Next)
        {
            if (!sheet(child))
            {
                continue;
            }
            const float value = alpha(child);
            keep(child);
            child->CXForm.Words[0] = std::bit_cast<std::uint32_t>(std::lerp(value, std::max(value, Darkened), open));
        }
    }

    void PreviewStage::keep(GPointer<apt::CIH> clip)
    {
        m_Changes.push_back({ clip, clip->Matrix, clip->CXForm.Words[0] });
    }

    void PreviewStage::restore()
    {
        // Last first, so that a clip changed twice gets its own pose back.
        for (auto change = m_Changes.rbegin(); change != m_Changes.rend(); ++change)
        {
            change->Clip->Matrix = change->Matrix;
            change->Clip->CXForm.Words[0] = change->Alpha;
        }
        m_Changes.clear();
    }

    float PreviewStage::offset(GPointer<const apt::CIH> clip) const noexcept
    {
        if (!m_Main)
        {
            return 0.f;
        }
        GPointer<const apt::CIH> node = clip;
        for (std::uint32_t level = 0; node && level < MostLevels; ++level, node = node->Parent)
        {
            if (stays(node.address()))
            {
                return 0.f;
            }
            if (node->Parent != m_Main)
            {
                continue;
            }
            const std::int32_t layer = node->depth();
            return layer == LeftCurtainDepth || layer == m_CurtainDepth ? 0.f : m_Shift;
        }
        return 0.f;
    }
}
