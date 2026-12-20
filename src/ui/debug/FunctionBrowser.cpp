#include <foundry/ui/debug/FunctionBrowser.hpp>

#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/ui/scene/Painter.hpp>

#include <algorithm>
#include <array>
#include <format>

namespace foundry::ui::debug
{
    using namespace scene;

    namespace
    {
        constexpr float Row = 22.f;                                                                                             ///< Body pitch.
        constexpr float Header = 28.f;                                                                                          ///< Height of commands, headings and footer.
        constexpr float Top = 2 * Header;                                                                                       ///< Start of scrollable content.
        constexpr auto Ink = RGBA(180, 210, 194);                                                                               ///< Guest code.
        constexpr auto White = RGBA(244, 249, 243);                                                                             ///< Selected text.
        constexpr auto Dim = RGBA(133, 161, 151);                                                                               ///< Addresses.
        constexpr auto Gold = RGBA(248, 203, 115);                                                                              ///< Rules.
        constexpr auto Pink = RGBA(245, 146, 201);                                                                              ///< Hooks and bindings.
        constexpr auto Teal = RGBA(94, 226, 197);                                                                               ///< Guest rewrites.
        constexpr auto Blue = RGBA(135, 195, 255);                                                                              ///< Host rewrites.
        constexpr auto Bar = RGBA(25, 53, 46);                                                                                  ///< Section trim.
        constexpr auto Focus = RGBA(48, 89, 76);                                                                                ///< Current selection.
        constexpr std::array<std::string_view, 6> Commands = { "BACK", "FOLLOW", "DISPATCH", "REFRESH", "EMIT", "INVALIDATE" }; ///< Toolbar order.

        /// @param layer Annotation key.
        /// @return Shared colour for guest and host instructions.
        Colour Tint(std::string_view layer)
        {
            if (layer == "RULE")
                return Gold;
            if (layer == "T1")
                return Teal;
            if (layer == "T2")
                return Blue;
            if (layer == "WATCH")
                return RGBA(199, 166, 249);
            if (layer == "BIND")
                return RGBA(255, 165, 125);
            if (layer == "PROBE")
                return RGBA(174, 196, 235);
            return Pink;
        }

        /// Common geometry for painting and hit tests.
        struct Columns
        {
            std::array<float, 4> Edges; ///< Left edges and right extent.
            std::size_t Rows;           ///< Whole rows.
            bool Compact;               ///< Use tabs.

            /// @param size Available tool extent.
            explicit Columns(Point size) :
                Edges{ 0.f, size.X * .26f, size.X * .62f, size.X },
                Rows(static_cast<std::size_t>(std::max(0.f, (size.Y - Top - Header) / Row))),
                Compact(size.X < 984.f)
            {
            }

            /// @param column Column number.
            /// @param tab Active compact view.
            /// @return Content rectangle for this column.
            Rect Body(std::size_t column, std::size_t tab) const
            {
                const float height = Row * static_cast<float>(Rows);
                if (Compact)
                    return { 0, Top, column == tab ? Edges.back() : 0.f, height };
                return { Edges[column], Top, Edges[column + 1] - Edges[column], height };
            }
        };
    }

    FunctionBrowser::FunctionBrowser(TextFont face) :
        font(face)
    {
    }

    FunctionBrowser::Address FunctionBrowser::Selected() const
    {
        return view && selected < view->Lines.size() ? view->Lines[selected].Address : 0;
    }

    std::size_t FunctionBrowser::Count(std::size_t column) const
    {
        if (column == 0)
            return matches.size();
        if (!Selected())
            return 0;
        if (column == 1)
            return view->Lines.size();
        return output.size();
    }

    void FunctionBrowser::Suspend()
    {
        if (Selected())
            restore = Selected();
        index.reset();
        view.reset();
        changes = {};
        compared = 0;
        std::vector<Output>().swap(output);
        std::vector<foundry::debug::FunctionEntry>().swap(matches);
        confirm = false;
    }

    std::uintptr_t FunctionBrowser::ComparedHost() const
    {
        return diff && (!compact || tab == 2) && Selected() ? view->Lines[owner].HostStart : 0;
    }

    void FunctionBrowser::BuildOutput()
    {
        compared = ComparedHost();
        expandedGuest = 0;
        expanded = 0;
        changes = {};
        if (compared)
        {
            changes = view->Compare(*GetRunner().Machine, view->Lines[owner]);
        }
        LayoutOutput();
    }

    void FunctionBrowser::LayoutOutput()
    {
        output.clear();
        for (std::size_t i = 0; i < view->Lines.size(); ++i)
        {
            const auto& line = view->Lines[i];
            if (line.Owner && line.Owner != line.Address)
                continue;
            const auto edits = changes.Rows.find(line.Address);
            const auto prefix = line.Notes.size() + 1;
            if (edits == changes.Rows.end())
            {
                for (std::size_t offset = 0; offset < prefix + line.Host.size(); ++offset)
                    output.push_back({ i, offset });
                continue;
            }
            for (std::size_t offset = 0; offset < prefix; ++offset)
                output.push_back({ i, offset });
            const auto& instructions = edits->second;
            for (std::size_t j = 0; j < instructions.size();)
            {
                auto last = j;
                while (last < instructions.size() && instructions[last].Sign == '-' && instructions[last].Stage == instructions[j].Stage)
                    ++last;
                if (last - j <= 8)
                {
                    output.push_back({ i, prefix + j });
                    ++j;
                    continue;
                }
                for (auto start = j; start < j + 3; ++start)
                    output.push_back({ i, prefix + start });
                j += 3;
                output.push_back({ i, prefix + j, last - j - 2 });
                if (expandedGuest != line.Address || expanded != prefix + j)
                    j = last - 2;
                for (; j < last; ++j)
                    output.push_back({ i, prefix + j });
            }
        }
    }

    void FunctionBrowser::Select(std::size_t row)
    {
        first[2] = 0;
        selected = row;
        owner = row;
        confirm = false;
        if (Selected())
        {
            const auto source = view->Lines[row].Owner;
            const auto found = std::ranges::lower_bound(view->Lines, source, {}, &foundry::debug::GuestLine::Address);
            if (source && found != view->Lines.end() && found->Address == source)
                owner = static_cast<std::size_t>(found - view->Lines.begin());
            if (output.empty() || ComparedHost() != compared)
                BuildOutput();
            first[2] = static_cast<std::size_t>(std::ranges::lower_bound(output, owner, {}, &Output::Guest) - output.begin());
        }
    }

    void FunctionBrowser::Visit(Address target, Action action)
    {
        auto& machine = *GetRunner().Machine;
        const auto previous = restore ? std::exchange(restore, 0u) : Selected();
        const bool retain = entry == target && previous;
        entry = target;
        if (action != Action::Inspect)
            index = std::make_unique<foundry::debug::FunctionIndex>(machine, GetRuntime().GetSymbols());
        view = std::make_unique<foundry::debug::FunctionView>(machine, *index, entry, action, original);
        changes = {};
        compared = 0;
        output.clear();
        status = view->Error;
        if (status.empty() && action != Action::Inspect)
            status = std::format("{} {} block(s)", action == Action::Emit ? "Emitted" : "Retired", view->Changed);
        const auto it = std::ranges::lower_bound(matches, entry, {}, &foundry::debug::FunctionEntry::Address);
        if (it != matches.end() && it->Address == entry)
            it->Cached = machine.GetTranslationAt(entry).has_value();
        const auto row = std::ranges::lower_bound(view->Lines, retain ? previous : entry, {}, &foundry::debug::GuestLine::Address);
        Select(row == view->Lines.end() ? 0 : static_cast<std::size_t>(row - view->Lines.begin()));
        if (!retain)
            first[1] = selected;
    }

    bool FunctionBrowser::Back()
    {
        if (compact && tab)
        {
            --tab;
            return true;
        }
        if (!index || history.empty())
            return false;
        const auto previous = history.back();
        history.pop_back();
        Visit(previous);
        return true;
    }

    void FunctionBrowser::Activate(std::size_t button)
    {
        const bool armed = std::exchange(confirm, false);
        if (button == 3)
        {
            index.reset();
            return;
        }
        if (!entry)
            return;
        switch (button)
        {
        case 0:
            Back();
            break;
        case 1:
            if (Selected() && view->Lines[selected].Target)
            {
                if (history.size() >= 64)
                    history.erase(history.begin());
                history.push_back(entry);
                Visit(view->Lines[selected].Target);
                tab = 1;
            }
            break;
        case 2:
            original = !original;
            Visit(entry);
            break;
        case 4:
            Visit(entry, Action::Emit);
            break;
        case 5:
            if (armed)
                Visit(entry, Action::Invalidate);
            else
                confirm = true;
            break;
        default:
            break;
        }
    }

    void FunctionBrowser::Update(Point size, std::optional<Point> cursor, bool click, int wheel, std::string_view filter)
    {
        const Columns layout(size);
        compact = layout.Compact;
        pointer = cursor.value_or(Point{ -1, -1 });
        if (!index || query != filter)
        {
            if (!index)
                index = std::make_unique<foundry::debug::FunctionIndex>(*GetRunner().Machine, GetRuntime().GetSymbols());
            const bool refresh = query == filter && entry;
            query = filter;
            std::string error;
            matches = index->Search(query, error);
            if (!refresh)
            {
                first[0] = 0;
                history.clear();
                tab = 0;
                confirm = false;
            }
            if (refresh)
                Visit(entry);
            else if (!matches.empty())
                Visit(matches.front().Address);
            else
            {
                entry = 0;
                view.reset();
                changes = {};
                compared = 0;
                output.clear();
                status = "No matches";
            }
            if (!error.empty())
                status = error;
        }
        if (ComparedHost() != compared)
            Select(selected);
        if (click && pointer.X >= 0 && pointer.X < size.X && pointer.Y >= 0)
        {
            if (pointer.Y < Header)
            {
                Activate(static_cast<std::size_t>(pointer.X * Commands.size() / size.X));
                return;
            }
            if (pointer.Y < Top && pointer.X >= size.X - Header * 2)
            {
                diff = !diff;
                if (Selected())
                {
                    output.clear();
                    Select(selected);
                }
                return;
            }
            if (pointer.Y < Top && compact)
            {
                tab = static_cast<std::size_t>(pointer.X * 3.f / size.X);
                return;
            }
        }
        for (std::size_t column = 0; column < 3; ++column)
        {
            const auto body = layout.Body(column, tab);
            const bool inside = body.Width > 0 && body.Contains(pointer);
            const auto count = Count(column);
            auto& start = first[column];
            const auto delta = inside ? -std::clamp(wheel, -6, 6) * 3 : 0;
            start = static_cast<std::size_t>(std::clamp(static_cast<int>(start) + delta, 0, static_cast<int>(count - std::min(layout.Rows, count))));
            if (!inside || !click)
                continue;
            const auto row = start + static_cast<std::size_t>((pointer.Y - Top) / Row);
            if (row < count && column == 0)
            {
                history.clear();
                Visit(matches[row].Address);
                tab = 1;
            }
            else if (row < count && column == 1)
            {
                tab = 2;
                Select(row);
            }
            else if (row < count && column == 2)
            {
                const auto link = output[row];
                if (link.Fold)
                {
                    const auto focus = view->Lines[link.Guest].Address;
                    expandedGuest = expandedGuest == focus && expanded == link.Offset ? 0 : focus;
                    expanded = link.Offset;
                    LayoutOutput();
                    return;
                }
                const auto keep = first[2];
                const auto previous = compared;
                Select(link.Guest);
                if (previous == compared)
                    first[2] = keep;
                if (selected < first[1] || selected >= first[1] + layout.Rows)
                    first[1] = selected;
                tab = 1;
            }
            return;
        }
    }

    void FunctionBrowser::Draw(Painter& painter, Point size) const
    {
        const Columns layout(size);
        const auto text = [&](std::string_view value, float x, float y, Colour colour, TextAlign align = TextAlign::Left)
        {
            painter.Text(value, { x, y }, 15.f, colour, align, false, font);
        };
        const float width = size.X / Commands.size();
        const auto* current = Selected() ? &view->Lines[selected] : nullptr;
        for (std::size_t i = 0; i < Commands.size(); ++i)
        {
            auto name = Commands[i];
            if (i == 5 && confirm)
                name = "CONFIRM";
            if (i == 2 && original)
                name = "ORIGINAL";
            if (width < 104.f)
            {
                if (i == 2)
                    name = original ? "ORIG" : "LIVE";
                if (i == 3)
                    name = "SYNC";
                if (i == 5)
                    name = confirm ? "SURE?" : "DROP";
            }
            const Rect box = { width * static_cast<float>(i), 0, width - 1.f, Header - 1.f };
            const bool enabled = i == 3 || (entry && (i != 0 || !history.empty() || (layout.Compact && tab)) && (i != 1 || (current && current->Target)));
            painter.Rectangle(box, enabled && box.Contains(pointer) ? Focus : Bar);
            const auto colour = i == 5 ? Pink : White;
            text(name, box.GetCentre().X, 5, enabled ? colour : Dim, TextAlign::Centre);
        }
        constexpr auto Host = foundry::debug::FunctionView::HostName;
        const std::array<std::string, 3> names = {
            std::format("LIST  {}", matches.size()),
            std::format("i386  {:08X}", entry),
            current && current->Block ? std::format("{}  {:08X}", Host, current->Block) : std::format("{}  /  COLD", Host),
        };
        std::string hovered;
        for (std::size_t column = 0; column < 3; ++column)
        {
            const Rect body = layout.Body(column, tab);
            const float titleX = layout.Compact ? size.X * static_cast<float>(column) / 3.f : body.X;
            auto title = std::string_view(names[column]);
            if (size.X < 610.f && column > 0)
                title = column == 1 ? "i386" : Host;
            text(title, titleX + 7, Header + 5, !layout.Compact || column == tab ? White : Dim);
            if (body.Width <= 0.f)
                continue;
            painter.PushClip(body);
            painter.Rectangle({ body.X, Top, 1, body.Height }, Bar);
            const auto until = std::min(first[column] + layout.Rows, Count(column));
            for (std::size_t i = first[column]; i < until; ++i)
            {
                const float x = body.X + 7;
                const float y = Top + static_cast<float>(i - first[column]) * Row;
                const Rect line = { body.X + 1, y, body.Width - 1, Row };
                if (line.Contains(pointer))
                    painter.Rectangle(line, Bar);
                if (column == 0)
                {
                    const auto& item = matches[i];
                    if (entry == item.Address)
                        painter.Rectangle(line, Focus);
                    text(std::format("{:08X}", item.Address), x, y + 3, item.Cached ? Teal : Dim);
                    if (line.Contains(pointer))
                        hovered = std::format("{}  /  {}  /  {}", item.Name, item.Source, item.Cached ? "cached" : "no entry");
                    if (item.Source == "call" && index)
                    {
                        const auto bytes = index->Code(item.Address);
                        std::string preview = "CALL   ";
                        for (const auto byte : bytes.first(std::min<std::size_t>(6, bytes.size())))
                            std::format_to(std::back_inserter(preview), "{:02X} ", std::to_integer<unsigned>(byte));
                        text(preview, x + 81, y + 3, Dim);
                    }
                    else
                        text(item.Name, x + 81, y + 3, entry == item.Address ? White : Ink);
                }
                else if (column == 1)
                {
                    const auto& item = view->Lines[i];
                    if (line.Contains(pointer))
                        hovered = std::format("{}   /   {}", item.Bytes, item.Text);
                    if (i == selected)
                        painter.Rectangle(line, Focus);
                    else if (item.Owner && current && current->Owner == item.Owner)
                        painter.Rectangle(line, Bar);
                    text(std::format("{:08X}", item.Address), x, y + 3, item.Block ? Ink : Dim);
                    auto colour = item.Block ? White : Dim;
                    if (!item.Notes.empty())
                    {
                        const auto layer = item.Notes.front().Stage;
                        colour = Tint(layer);
                        float marker = 0;
                        for (const auto& note : item.Notes)
                        {
                            if (line.Contains(pointer))
                                hovered += std::format("   /   {} {}", note.Stage, note.Text);
                            if (marker < 12.f)
                                painter.Rectangle({ line.X + 1, y + 2 + marker, 3, 4 }, Tint(note.Stage));
                            marker += 4.f;
                        }
                        text(layer, x + 79, y + 3, colour);
                    }
                    text(item.Text, x + 128, y + 3, colour);
                }
                else if (current)
                {
                    const auto [guest, offset, fold] = output[i];
                    const auto& code = view->Lines[guest];
                    const auto& notes = code.Notes;
                    const auto tint = notes.empty() ? Ink : Tint(notes.front().Stage);
                    if (guest == owner)
                        painter.Rectangle(line, offset == 0 ? Focus : Bar);
                    if (fold)
                    {
                        const auto action = expandedGuest == code.Address && expanded == offset ? "COLLAPSE" : "EXPAND";
                        painter.Rectangle(line, line.Contains(pointer) ? Focus : Bar);
                        text(std::format("{}   {} removed instructions", action, fold), x, y + 3, Gold);
                    }
                    else if (offset == 0)
                    {
                        const auto label = code.Block ? code.Bytes : "not emitted";
                        text(std::format("{:08X}   {}", code.Address, label), x, y + 3, code.Block ? tint : Dim);
                        if (line.Contains(pointer))
                            hovered = code.Text;
                    }
                    else if (offset <= notes.size())
                    {
                        const auto& note = notes[offset - 1];
                        const auto label = note.Stage == "T1" && changes.Rows.contains(code.Address) ? "i386 rewrite" : std::string_view(note.Text);
                        text(std::format("{}  {}", note.Stage, label), x, y + 3, Tint(note.Stage));
                        if (line.Contains(pointer))
                            hovered = note.Text;
                    }
                    else if (const auto edits = changes.Rows.find(code.Address); edits != changes.Rows.end())
                    {
                        const auto& edit = edits->second[offset - notes.size() - 1];
                        if (edit.Sign == ' ')
                        {
                            text(std::format("{:012X}", edit.Host), x, y + 3, Dim);
                            text(edit.Text, x + 119, y + 3, Ink);
                        }
                        else
                        {
                            const bool removed = edit.Sign == '-';
                            painter.Rectangle(line, removed ? RGBA(145, 42, 48, 78) : RGBA(24, 122, 79, 84));
                            text(std::format("{} {}", edit.Sign, edit.Stage), x, y + 3, Tint(edit.Stage));
                            text(edit.Text, x + 82, y + 3, removed ? RGBA(255, 184, 174) : Tint(edit.Stage));
                        }
                        if (line.Contains(pointer))
                        {
                            const auto address = edit.Host ? std::format("{:016X}", edit.Host) : std::format("{:08X}", code.Address);
                            hovered = std::format("{}  {} {}  {}", address, edit.Sign, edit.Stage, edit.Text);
                        }
                    }
                    else
                    {
                        const auto& host = code.Host[offset - notes.size() - 1];
                        text(std::format("{:012X}", host.Address), x, y + 3, Dim);
                        text(host.Text, x + 119, y + 3, notes.empty() ? White : tint);
                        if (line.Contains(pointer))
                            hovered = std::format("{:016X}   {}", host.Address, host.Text);
                    }
                }
            }
            painter.PopClip();
        }
        const Rect toggle = { size.X - Header * 2, Header + 1, Header * 2, Header - 2 };
        painter.Rectangle(toggle, diff ? Focus : Bar);
        text("DIFF", size.X - Header, Header + 5, diff ? Teal : Dim, TextAlign::Centre);
        if (toggle.Contains(pointer))
            hovered = diff ? "Selected block   /   - removed    + inserted    /    Click for cached code only" : "Click to compare the selected block";
        std::string footer = status.empty() ? changes.Error : status;
        if (confirm)
            footer = std::format("Retire cached blocks from {:08X}? Click CONFIRM.", entry);
        else if (!hovered.empty())
            footer = hovered;
        else if (footer.empty() && current)
        {
            if (view->Limited)
                footer = "Inspection limit reached. Choose a smaller region.";
            else
                footer = std::format("{}  {} {} {} {}   {}{}", current->Bypass ? "ORIGINAL" : "DISPATCH", current->Debug ? "PROBES" : "", current->T1 ? "T1" : "", current->T2 ? "T2" : "", view->Indirect ? "/ INDIRECT JUMP" : "", current->Text, current->Block ? "" : std::format("  /  EMIT for {}", Host));
        }
        text(footer, 8, size.Y - Header + 6, confirm ? Pink : Gold);
    }
}
