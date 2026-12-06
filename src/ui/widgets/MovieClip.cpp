#include <foundry/ui/widgets/MovieClip.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/WorldLayout.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <bjit/Memory.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <utility>

namespace foundry::ui::widgets
{
    namespace
    {
        // A clip's colour transform: red, green, blue and alpha multiplied, then added.
        using ColourTransform = std::array<float, 8>;

        constexpr ColourTransform Unchanged = { 1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 0.f };
        // The most frames one update plays.
        constexpr int MostTicks = 4;
        // The most gotos a frame's script leads through at once.
        constexpr int MostGotos = 8;
        constexpr float DefaultFrame = 1.f / 30.f;
        // Apt draws at half intensity, which the game's gamma ramp brings back up (it is
        // built about twice as bright, 0x176360): the movies' shapes hold their colours
        // with 0x80 for full, alpha included, and are drawn at half; their text too.
        constexpr float AptIntensity = 0.5f;
        // Flash's gutter between a text field's bounds and its text.
        constexpr float TextGutter = 2.f;
        // How much lower than Flash's gutter Apt sets a field's text, at any size: measured
        // against Apt's own drawing of the pause menu, sizes 15 and 30.
        constexpr float TextDrop = 4.f;
        // A line's height by the text's size: measured against Apt's own drawing of the
        // difficulty page's description, size 15.
        constexpr float LineSpacing = 1.f;
        // An adjusted clip's translucent sheets, told from its solid parts by their alpha,
        // and how opaque darkening takes them.
        constexpr float SheetFrom = 0.5f;
        constexpr float SheetTo = 0.98f;
        constexpr float Darkened = 0.97f;

        // A multiline field's text in its lines: broken where it breaks, and, where the field
        // wraps, between words where the next would pass its width.
        std::vector<std::string_view> lines(const scene::Painter& painter, std::string_view text, const apt::TextCharacter& field, float size, scene::GameFont font)
        {
            std::vector<std::string_view> made;
            const float width = field.Bounds.Right - field.Bounds.Left - 2.f * TextGutter;
            while (!text.empty())
            {
                const std::size_t brk = field.Multiline != 0 ? text.find_first_of("\r\n") : std::string_view::npos;
                std::string_view paragraph = text.substr(0, brk);
                text = brk == std::string_view::npos ? std::string_view() : text.substr(brk + (text.substr(brk).starts_with("\r\n") ? 2 : 1));
                while (field.WordWrap != 0 && !paragraph.empty() && painter.measure(paragraph, size, font) > width)
                {
                    // The most words that fit, or the first word where none does.
                    std::size_t cut = paragraph.rfind(' ');
                    while (cut != std::string_view::npos && cut > 0 && painter.measure(paragraph.substr(0, cut), size, font) > width)
                    {
                        cut = paragraph.rfind(' ', cut - 1);
                    }
                    if (cut == std::string_view::npos || cut == 0)
                    {
                        cut = paragraph.find(' ');
                        if (cut == std::string_view::npos)
                        {
                            break;
                        }
                    }
                    made.push_back(paragraph.substr(0, cut));
                    paragraph = paragraph.substr(paragraph.find_first_not_of(' ', cut) == std::string_view::npos ? paragraph.size() : paragraph.find_first_not_of(' ', cut));
                }
                made.push_back(paragraph);
            }
            return made;
        }

        // ARGB as red, green, blue and alpha, by unit for 1.
        std::array<float, 4> channels(std::uint32_t argb, float unit) noexcept
        {
            const auto channel = [&](int shift)
            {
                return std::min(static_cast<float>((argb >> shift) & 0xFF) / unit, 1.f);
            };
            return { channel(16), channel(8), channel(0), channel(24) };
        }

        std::array<float, 4> halved(std::array<float, 4> colour) noexcept
        {
            for (int index = 0; index < 3; ++index)
            {
                colour[index] *= AptIntensity;
            }
            return colour;
        }

        // inner, then outer.
        ColourTransform combined(const ColourTransform& outer, const ColourTransform& inner) noexcept
        {
            ColourTransform result;
            for (int index = 0; index < 4; ++index)
            {
                result[index] = inner[index] * outer[index];
                result[4 + index] = inner[4 + index] * outer[index] + outer[4 + index];
            }
            return result;
        }

        scene::Colour applied(const ColourTransform& transform, const std::array<float, 4>& colour) noexcept
        {
            scene::Colour result;
            for (int index = 0; index < 4; ++index)
            {
                result[index] = std::clamp(colour[index] * transform[index] + transform[4 + index], 0.f, 1.f);
            }
            return result;
        }

        scene::Affine affine(const apt::Matrix& matrix) noexcept
        {
            return { matrix.A, matrix.B, matrix.C, matrix.D, matrix.X, matrix.Y };
        }

        float mix(float from, float to, float between) noexcept
        {
            return from + (to - from) * between;
        }
    }

    struct MovieClip::Clip
    {
        struct Pose
        {
            scene::Affine Matrix;
            ColourTransform Colour = Unchanged;
        };

        // The movie whose character it is, which an import makes another than the parent's.
        const apt::MovieData* Movie = nullptr;
        Clip* Parent = nullptr;
        std::string Name;
        // Its character in its movie, and the one its parent placed, which an import
        // makes another.
        std::uint32_t Character = 0;
        std::uint32_t Placed = 0;
        GPointer<const apt::CharacterHeader> Data;
        // The last frame's pose and this one's, which the draw goes between.
        Pose Before;
        Pose After;
        // A sprite's: its timeline, its frame, whether it plays and its children by depth.
        apt::MovieData::Timeline Frames;
        std::uint32_t Frame = 0;
        bool Plays = true;
        // Moved by a script: the timeline no longer poses it.
        bool Scripted = false;
        // A mask, which clips the depths above it to its shape and is not drawn itself.
        // Unsupported: what it clips is drawn whole.
        bool Mask = false;
        // Hidden by a script, as _visible false hides it, children and all.
        bool Hidden = false;
        std::map<std::uint32_t, std::unique_ptr<Clip>> Children;
        // Made by a script, as duplicateMovieClip makes one: its parent's timeline neither
        // places nor removes it.
        bool Dynamic = false;
        // A text field's text, and the game's font it is drawn in. A string the game sets
        // ('&') is read as it is drawn, as Apt's text follows it.
        std::string Text;
        bool Live = false;
        scene::GameFont Font = 0;
        // What the text fields under it show in place of their own variables, where set.
        std::optional<std::string> Variable;

        Clip* child(std::string_view name) const noexcept
        {
            if (name.starts_with('#'))
            {
                std::uint32_t depth = 0;
                const std::string_view digits = name.substr(1);
                const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), depth);
                const auto found = Children.find(depth);
                return error == std::errc() && end == digits.data() + digits.size() && found != Children.end() ? found->second.get() : nullptr;
            }
            for (const auto& [depth, child] : Children)
            {
                if (apt::sameName(child->Name, name))
                {
                    return child.get();
                }
            }
            return nullptr;
        }

        const std::string* variable() const noexcept
        {
            for (const Clip* at = this; at; at = at->Parent)
            {
                if (at->Variable)
                {
                    return &*at->Variable;
                }
            }
            return nullptr;
        }

        // Settles every clip at its pose: no motion between frames until the next.
        void settle() noexcept
        {
            Before = After;
            for (auto& [depth, child] : Children)
            {
                child->settle();
            }
        }

        std::string path() const
        {
            if (!Parent)
            {
                return {};
            }
            std::string above = Parent->path();
            return above.empty() ? Name : above + "." + Name;
        }

        std::optional<std::uint32_t> frameOf(std::string_view label) const
        {
            for (std::uint32_t frame = 0; Movie && frame < Frames.Count; ++frame)
            {
                std::optional<std::uint32_t> found;
                Movie->visit(Frames, frame, [&](std::uint32_t type, bjit::Address address)
                {
                    if (type == apt::FrameCommandType::Label && apt::sameName(Movie->text(GPointer<const apt::FrameLabel>(address)->Name), label))
                    {
                        found = frame;
                    }
                });
                if (found)
                {
                    return found;
                }
            }
            return std::nullopt;
        }
    };

    MovieClip::MovieClip(std::string movie) :
        m_Name(std::move(movie))
    {
        resolve();
    }

    MovieClip::~MovieClip() = default;

    const apt::MovieData* MovieClip::movie(std::string_view name)
    {
        for (auto& [movieName, data] : m_Movies)
        {
            if (apt::sameName(movieName, name))
            {
                return data ? &*data : nullptr;
            }
        }
        std::optional<apt::MovieData> found = apt::MovieData::find(name);
        if (!found)
        {
            // Looked for again next time: the front end may load its container later.
            return nullptr;
        }
        return &*m_Movies.emplace_back(std::string(name), std::move(found)).second;
    }

    bool MovieClip::resolve()
    {
        if (m_Main)
        {
            return true;
        }
        const apt::MovieData* const data = movie(m_Name);
        if (!data)
        {
            return false;
        }
        m_Main = std::make_unique<Clip>();
        m_Main->Movie = data;
        m_Main->Data = GPointer<const apt::CharacterHeader>(GPointer<const apt::MovieCharacter>::of(&data->movie()).address());
        m_Main->Frames = data->timeline(m_Main->Data);
        run(*m_Main, 0, true);
        m_Main->settle();
        return true;
    }

    void MovieClip::attached()
    {
        resolve();
    }

    MovieClip::Clip* MovieClip::find(std::string_view path) const
    {
        Clip* clip = m_Main.get();
        while (clip && !path.empty())
        {
            const std::size_t dot = path.find('.');
            const std::string_view name = path.substr(0, dot);
            path = dot == std::string_view::npos ? std::string_view() : path.substr(dot + 1);
            clip = clip->child(name);
        }
        return clip;
    }

    std::optional<std::string> MovieClip::shownText(std::string_view path) const
    {
        const Clip* const clip = find(path);
        if (!clip)
        {
            return std::nullopt;
        }
        const auto search = [this](const Clip& at, const auto& self) -> std::optional<std::string>
        {
            if (at.Data && at.Data->Type == apt::CharacterType::Text)
            {
                const apt::TextCharacter& field = *GPointer<const apt::TextCharacter>(at.Data.address());
                return at.Live ? shown(at, *at.Movie, field) : at.Text;
            }
            for (const auto& [depth, child] : at.Children)
            {
                if (std::optional<std::string> found = self(*child, self))
                {
                    return found;
                }
            }
            return std::nullopt;
        };
        return search(*clip, search);
    }

    void MovieClip::adjust(std::string path, Adjustment adjustment)
    {
        const auto found = std::ranges::find(m_Adjustments, path, &std::pair<std::string, Adjustment>::first);
        if (found != m_Adjustments.end())
        {
            found->second = adjustment;
            return;
        }
        m_Adjustments.emplace_back(std::move(path), adjustment);
    }

    std::optional<scene::Rect> MovieClip::bounds(std::string_view path) const
    {
        const Clip* const clip = find(path);
        if (!clip)
        {
            return std::nullopt;
        }
        const float between = std::clamp(m_Elapsed / frameLength(), 0.f, 1.f);
        float left = std::numeric_limits<float>::max();
        float top = left;
        float right = std::numeric_limits<float>::lowest();
        float bottom = right;
        const auto reach = [&](const Clip& at, const auto& self) -> void
        {
            if (at.Hidden || at.Mask || !at.Data)
            {
                return;
            }
            std::optional<apt::Bounds> own;
            if (at.Data->Type == apt::CharacterType::Shape)
            {
                own = GPointer<const apt::ShapeCharacter>(at.Data.address())->Bounds;
            }
            else if (at.Data->Type == apt::CharacterType::Text)
            {
                own = GPointer<const apt::TextCharacter>(at.Data.address())->Bounds;
            }
            if (own)
            {
                const scene::Affine world = staged(at, between);
                for (const scene::Point corner : { scene::Point{ own->Left, own->Top }, scene::Point{ own->Right, own->Top }, scene::Point{ own->Right, own->Bottom }, scene::Point{ own->Left, own->Bottom } })
                {
                    const scene::Point placed = world.apply(corner);
                    left = std::min(left, placed.X);
                    top = std::min(top, placed.Y);
                    right = std::max(right, placed.X);
                    bottom = std::max(bottom, placed.Y);
                }
            }
            for (const auto& [depth, child] : at.Children)
            {
                self(*child, self);
            }
        };
        reach(*clip, reach);
        if (!(right >= left && bottom >= top))
        {
            return std::nullopt;
        }
        return scene::Rect{ left, top, right - left, bottom - top };
    }

    std::optional<std::string> MovieClip::findImported(std::string_view parent, std::string_view name) const
    {
        std::vector<std::string> found = findImports(parent, name);
        return found.empty() ? std::nullopt : std::optional(std::move(found.front()));
    }

    std::vector<std::string> MovieClip::findImports(std::string_view parent, std::string_view name) const
    {
        std::vector<std::string> found;
        const Clip* const start = find(parent);
        if (!start)
        {
            return found;
        }
        const auto search = [name, &found](const Clip& at, const std::string& path, const auto& self) -> void
        {
            for (const auto& [depth, child] : at.Children)
            {
                const std::string own = (path.empty() ? std::string() : path + ".") + (child->Name.empty() ? "#" + std::to_string(depth) : child->Name);
                const std::optional<apt::MovieData::Imported> imported = at.Movie ? at.Movie->imported(child->Placed) : std::nullopt;
                if (imported && imported->Name.starts_with(name))
                {
                    found.push_back(own);
                    continue;
                }
                self(*child, own, self);
            }
        };
        search(*start, std::string(parent), search);
        return found;
    }

    bool MovieClip::has(std::string_view path) const
    {
        return find(path) != nullptr;
    }

    std::optional<std::uint32_t> MovieClip::frame(std::string_view path) const
    {
        const Clip* const clip = find(path);
        return clip ? std::optional(clip->Frame) : std::nullopt;
    }

    bool MovieClip::playing(std::string_view path) const
    {
        const Clip* const clip = find(path);
        return clip && clip->Plays && clip->Frames.Count > 1;
    }

    std::optional<std::uint32_t> MovieClip::frameCount(std::string_view path) const
    {
        const Clip* const clip = find(path);
        return clip ? std::optional(clip->Frames.Count) : std::nullopt;
    }

    std::optional<std::uint32_t> MovieClip::frameOf(std::string_view path, std::string_view label) const
    {
        const Clip* const clip = find(path);
        return clip ? clip->frameOf(label) : std::nullopt;
    }

    bool MovieClip::play(std::string_view path)
    {
        Clip* const clip = find(path);
        if (clip)
        {
            clip->Plays = true;
        }
        return clip != nullptr;
    }

    bool MovieClip::stop(std::string_view path)
    {
        Clip* const clip = find(path);
        if (clip)
        {
            clip->Plays = false;
        }
        return clip != nullptr;
    }

    bool MovieClip::goTo(std::string_view path, std::uint32_t frame, bool plays)
    {
        Clip* const clip = find(path);
        if (!clip || clip->Frames.Count == 0)
        {
            return false;
        }
        clip->Plays = plays;
        go(*clip, frame);
        flush();
        return true;
    }

    std::optional<scene::Point> MovieClip::position(std::string_view path) const
    {
        const Clip* const clip = find(path);
        return clip ? std::optional(scene::Point{ clip->After.Matrix.X, clip->After.Matrix.Y }) : std::nullopt;
    }

    bool MovieClip::moveTo(std::string_view path, scene::Point at)
    {
        Clip* const clip = find(path);
        if (!clip)
        {
            return false;
        }
        clip->Scripted = true;
        clip->After.Matrix.X = at.X;
        clip->After.Matrix.Y = at.Y;
        return true;
    }

    bool MovieClip::setVisible(std::string_view path, bool visible)
    {
        Clip* const clip = find(path);
        if (!clip)
        {
            return false;
        }
        clip->Hidden = !visible;
        return true;
    }

    bool MovieClip::setAlpha(std::string_view path, float alpha)
    {
        Clip* const clip = find(path);
        if (!clip)
        {
            return false;
        }
        clip->Scripted = true;
        clip->Before.Colour[3] = alpha;
        clip->After.Colour[3] = alpha;
        return true;
    }

    void MovieClip::standIn(std::string path, Widget& widget)
    {
        widget.Inline = false;
        m_StandIns.push_back({ .Path = std::move(path), .Target = widget.ref(), .Replaces = true });
        placeStandIns();
    }

    void MovieClip::pin(std::string path, Widget& widget)
    {
        m_StandIns.push_back({ .Path = std::move(path), .Target = widget.ref(), .Replaces = false });
        placeStandIns();
    }

    std::optional<scene::Affine> MovieClip::transform(std::string_view path) const
    {
        const Clip* const clip = find(path);
        if (!clip)
        {
            return std::nullopt;
        }
        return staged(*clip, std::clamp(m_Elapsed / frameLength(), 0.f, 1.f));
    }

    scene::Affine MovieClip::staged(const Clip& clip, float between) noexcept
    {
        scene::Affine world;
        for (const Clip* at = &clip; at; at = at->Parent)
        {
            const scene::Affine& from = at->Before.Matrix;
            const scene::Affine& to = at->After.Matrix;
            world = scene::Affine{ mix(from.A, to.A, between), mix(from.B, to.B, between), mix(from.C, to.C, between), mix(from.D, to.D, between), mix(from.X, to.X, between), mix(from.Y, to.Y, between) } * world;
        }
        return world;
    }

    void MovieClip::placeStandIns()
    {
        const apt::MovieCharacter* const stageOf = m_Main ? &m_Main->Movie->movie() : nullptr;
        if (m_StandIns.empty() || !stageOf || stageOf->Width == 0 || stageOf->Height == 0)
        {
            return;
        }
        // From the stage to the widget's units, as the draw fits the stage to it.
        const scene::Point size = widget().Size;
        const scene::Point units = { size.X / static_cast<float>(stageOf->Width), size.Y / static_cast<float>(stageOf->Height) };
        const float between = std::clamp(m_Elapsed / frameLength(), 0.f, 1.f);
        for (const StandIn& standIn : m_StandIns)
        {
            Widget* const target = standIn.Target.get();
            if (!target)
            {
                continue;
            }
            const Clip* const clip = find(standIn.Path);
            // Hidden with the clip, or with a clip it is in, as a script's _visible hides it.
            bool shown = clip != nullptr;
            for (const Clip* at = clip; at && shown; at = at->Parent)
            {
                shown = !at->Hidden;
            }
            target->Visible = shown;
            if (!clip)
            {
                continue;
            }
            const scene::Affine world = staged(*clip, between);
            target->Anchor = {};
            target->Position = { world.X * units.X, world.Y * units.Y };
            target->Scale = { world.A * units.X, world.D * units.Y };
        }
    }

    bool MovieClip::duplicate(std::string_view path, std::string name, std::uint32_t depth)
    {
        Clip* const source = find(path);
        Clip* const parent = source ? source->Parent : nullptr;
        if (!parent || parent->Children.contains(depth))
        {
            return false;
        }
        std::unique_ptr<Clip> made = make(*parent->Movie, source->Placed, parent, std::move(name));
        made->Dynamic = true;
        made->Before = source->Before;
        made->After = source->After;
        parent->Children[depth] = std::move(made);
        return true;
    }

    bool MovieClip::setVariable(std::string_view path, std::string variable)
    {
        Clip* const clip = find(path);
        if (!clip)
        {
            return false;
        }
        clip->Variable = std::move(variable);
        // The fields already there show it now; those made later find it.
        refreshText(*clip);
        return true;
    }

    void MovieClip::setText(std::function<std::string(std::string_view)> text)
    {
        m_Text = std::move(text);
        if (m_Main)
        {
            refreshText(*m_Main);
        }
    }

    void MovieClip::refreshText(Clip& clip)
    {
        if (clip.Data && clip.Data->Type == apt::CharacterType::Text)
        {
            const apt::TextCharacter& field = *GPointer<const apt::TextCharacter>(clip.Data.address());
            clip.Text = shown(clip, *clip.Movie, field);
            clip.Live = source(clip, *clip.Movie, field).starts_with('&');
        }
        for (auto& [depth, child] : clip.Children)
        {
            refreshText(*child);
        }
    }

    void MovieClip::follow(std::string path, std::string like, scene::Point offset)
    {
        m_Followers.push_back({ .Path = std::move(path), .Like = std::move(like), .Offset = offset });
        flush();
    }

    void MovieClip::onFrame(std::string path, std::uint32_t frame, std::function<void()> handler)
    {
        m_Handlers.push_back({ .Path = std::move(path), .Frame = frame, .Handler = std::move(handler) });
    }

    void MovieClip::flush()
    {
        // Handlers run once the timelines are settled, as they may change any clip.
        std::vector<std::size_t> due;
        due.swap(m_Due);
        for (const std::size_t index : due)
        {
            if (index < m_Handlers.size() && m_Handlers[index].Handler)
            {
                const std::function<void()> handler = m_Handlers[index].Handler;
                handler();
            }
        }
        for (const Follower& follower : m_Followers)
        {
            Clip* const clip = find(follower.Path);
            const Clip* const anchor = find(follower.Like);
            if (!clip || !anchor)
            {
                continue;
            }
            clip->Scripted = true;
            clip->Before = anchor->Before;
            clip->After = anchor->After;
            for (Clip::Pose* pose : { &clip->Before, &clip->After })
            {
                pose->Matrix.X += follower.Offset.X;
                pose->Matrix.Y += follower.Offset.Y;
            }
        }
    }

    float MovieClip::frameLength() const noexcept
    {
        const apt::MovieData* const data = m_Main ? m_Main->Movie : nullptr;
        return data && data->movie().FrameMilliseconds != 0 ? static_cast<float>(data->movie().FrameMilliseconds) / 1000.f : DefaultFrame;
    }

    std::unique_ptr<MovieClip::Clip> MovieClip::make(const apt::MovieData& data, std::uint32_t character, Clip* parent, std::string name)
    {
        if (const std::optional<apt::MovieData::Imported> imported = data.imported(character))
        {
            const apt::MovieData* const from = movie(imported->Movie);
            const std::optional<std::uint32_t> exported = from ? from->exported(imported->Name) : std::nullopt;
            if (exported)
            {
                std::unique_ptr<Clip> clip = make(*from, *exported, parent, std::move(name));
                clip->Placed = character;
                return clip;
            }
            if (!from)
            {
                Logger::warn("ui: movie {} not loaded for {}'s {}", imported->Movie, m_Name, imported->Name);
            }
        }
        auto clip = std::make_unique<Clip>();
        clip->Movie = &data;
        clip->Parent = parent;
        clip->Name = std::move(name);
        clip->Character = character;
        clip->Placed = character;
        clip->Data = data.character(character);
        if (!clip->Data)
        {
            return clip;
        }
        switch (clip->Data->Type)
        {
        case apt::CharacterType::Sprite:
            clip->Frames = data.timeline(clip->Data);
            run(*clip, 0, true);
            break;
        case apt::CharacterType::Text: {
            const apt::TextCharacter& field = *GPointer<const apt::TextCharacter>(clip->Data.address());
            clip->Text = shown(*clip, data, field);
            clip->Live = source(*clip, data, field).starts_with('&');
            const GPointer<const apt::CharacterHeader> font = data.character(field.Font);
            const GPointer<fixes::layout::Game> game = black::Game::current ? *black::Game::current : nullptr;
            if (font && font->Type == apt::CharacterType::Font && game && black::Game::fontNamed)
            {
                clip->Font = black::Game::fontNamed(game, data.pointer(GPointer<const apt::FontCharacter>(font.address())->Name)).address();
            }
            break;
        }
        default:
            break;
        }
        clip->settle();
        return clip;
    }

    void MovieClip::run(Clip& clip, std::uint32_t frame, bool live)
    {
        clip.Movie->visit(clip.Frames, frame, [&](std::uint32_t type, bjit::Address address)
        {
            if (type == apt::FrameCommandType::PlaceObject)
            {
                place(clip, *GPointer<const apt::PlaceObject>(address));
            }
            else if (type == apt::FrameCommandType::RemoveObject)
            {
                clip.Children.erase(GPointer<const apt::RemoveObject>(address)->Depth);
            }
        });
        if (live)
        {
            act(clip, frame);
        }
    }

    void MovieClip::act(Clip& clip, std::uint32_t frame)
    {
        const apt::MovieData& data = *clip.Movie;
        const std::vector<apt::MovieData::ClipCall>* script = nullptr;
        data.visit(clip.Frames, frame, [&](std::uint32_t type, bjit::Address address)
        {
            if (type == apt::FrameCommandType::Action)
            {
                script = this->script(data, *GPointer<const apt::FrameAction>(address));
            }
            else if (type == apt::FrameCommandType::StartSound)
            {
                const GPointer<const apt::CharacterHeader> sound = data.character(GPointer<const apt::StartSound>(address)->Character);
                if (sound && sound->Type == apt::CharacterType::Sound)
                {
                    const std::uint32_t number = GPointer<const apt::SoundCharacter>(sound.address())->Number;
                    if (Sound)
                    {
                        Sound(number);
                    }
                    else if (black::FrontEnd::playSound)
                    {
                        black::FrontEnd::playSound(number);
                    }
                }
            }
        });
        if (!m_Handlers.empty())
        {
            const std::string path = clip.path();
            for (std::size_t index = 0; index < m_Handlers.size(); ++index)
            {
                if (m_Handlers[index].Frame == frame && apt::sameName(m_Handlers[index].Path, path))
                {
                    m_Due.push_back(index);
                }
            }
        }
        if (!script || m_Gotos >= MostGotos)
        {
            return;
        }
        ++m_Gotos;
        for (const apt::MovieData::ClipCall& call : *script)
        {
            Clip* const target = from(clip, call.Target);
            if (!target)
            {
                continue;
            }
            switch (call.Kind)
            {
            case apt::MovieData::ClipCall::Method::Play:
                target->Plays = true;
                break;
            case apt::MovieData::ClipCall::Method::Stop:
                target->Plays = false;
                break;
            case apt::MovieData::ClipCall::Method::GoTo: {
                const std::optional<std::uint32_t> to = call.Frame ? call.Frame : target->frameOf(call.Label);
                target->Plays = call.Plays;
                // A script that goes to its own frame again goes no further.
                if (to && target->Frames.Count != 0 && !(target == &clip && *to == frame))
                {
                    go(*target, *to);
                }
                break;
            }
            }
        }
        --m_Gotos;
    }

    const std::vector<apt::MovieData::ClipCall>* MovieClip::script(const apt::MovieData& data, const apt::FrameAction& action)
    {
        auto found = m_Scripts.find(action.Actions);
        if (found == m_Scripts.end())
        {
            found = m_Scripts.emplace(action.Actions, data.clipScript(action)).first;
        }
        return found->second ? &*found->second : nullptr;
    }

    MovieClip::Clip* MovieClip::from(Clip& clip, std::string_view path) const
    {
        Clip* at = &clip;
        while (at && !path.empty())
        {
            const std::size_t dot = path.find('.');
            const std::string_view name = path.substr(0, dot);
            path = dot == std::string_view::npos ? std::string_view() : path.substr(dot + 1);
            if (name == "_root")
            {
                at = m_Main.get();
            }
            else if (name == "_parent")
            {
                at = at->Parent;
            }
            else
            {
                at = at->child(name);
            }
        }
        return at;
    }

    void MovieClip::place(Clip& parent, const apt::PlaceObject& command)
    {
        std::unique_ptr<Clip>& slot = parent.Children[command.Depth];
        const bool character = (command.Flags & apt::PlaceObject::HasCharacter) != 0;
        const bool created = character && (!slot || (command.Flags & apt::PlaceObject::Move) == 0 || slot->Placed != command.Character);
        if (created)
        {
            std::string name = (command.Flags & apt::PlaceObject::HasName) != 0 ? std::string(parent.Movie->text(command.Name)) : std::string();
            slot = make(*parent.Movie, command.Character, &parent, std::move(name));
            slot->Mask = (command.Flags & apt::PlaceObject::HasClipDepth) != 0;
        }
        else if (!slot)
        {
            parent.Children.erase(command.Depth);
            return;
        }
        else if (slot->Scripted)
        {
            return;
        }
        Clip::Pose& pose = slot->After;
        if ((command.Flags & apt::PlaceObject::HasMatrix) != 0)
        {
            pose.Matrix = affine(command.Transform);
        }
        if ((command.Flags & apt::PlaceObject::HasColour) != 0)
        {
            const std::array<float, 4> multiply = channels(command.Multiply, 255.f);
            const std::array<float, 4> add = channels(command.Add, 255.f);
            pose.Colour = { multiply[0], multiply[1], multiply[2], multiply[3], add[0], add[1], add[2], add[3] };
        }
        if (created)
        {
            slot->Before = pose;
        }
    }

    void MovieClip::advance(Clip& clip)
    {
        // The clips already there play their frame first; what this frame places starts at
        // its first. A clip of one frame still holds clips that play.
        for (auto& [depth, child] : clip.Children)
        {
            if (child->Frames.Count > 1 || !child->Children.empty())
            {
                advance(*child);
            }
        }
        if (clip.Frames.Count <= 1 || !clip.Plays)
        {
            return;
        }
        if (clip.Frame + 1 < clip.Frames.Count)
        {
            run(clip, ++clip.Frame, true);
        }
        else
        {
            go(clip, 0);
        }
    }

    void MovieClip::go(Clip& clip, std::uint32_t frame)
    {
        frame = std::min(frame, clip.Frames.Count - 1);
        if (frame > clip.Frame)
        {
            // Only the frame it goes to runs its script, as in Flash.
            while (clip.Frame < frame)
            {
                ++clip.Frame;
                run(clip, clip.Frame, clip.Frame == frame);
            }
            return;
        }

        // Back: the display list as the frames up to it leave it. The clips that stay
        // with the same character keep playing; the others start again.
        struct Planned
        {
            std::uint32_t Character = 0;
            std::string Name;
            bool Mask = false;
            Clip::Pose Pose;
        };

        const apt::MovieData& data = *clip.Movie;
        std::map<std::uint32_t, Planned> plan;
        for (std::uint32_t at = 0; at <= frame; ++at)
        {
            data.visit(clip.Frames, at, [&](std::uint32_t type, bjit::Address address)
            {
                if (type == apt::FrameCommandType::RemoveObject)
                {
                    plan.erase(GPointer<const apt::RemoveObject>(address)->Depth);
                    return;
                }
                if (type != apt::FrameCommandType::PlaceObject)
                {
                    return;
                }
                const apt::PlaceObject& command = *GPointer<const apt::PlaceObject>(address);
                const auto found = plan.find(command.Depth);
                if ((command.Flags & apt::PlaceObject::HasCharacter) != 0 && (found == plan.end() || (command.Flags & apt::PlaceObject::Move) == 0 || found->second.Character != command.Character))
                {
                    plan[command.Depth] = { .Character = command.Character, .Name = (command.Flags & apt::PlaceObject::HasName) != 0 ? std::string(data.text(command.Name)) : std::string(), .Mask = (command.Flags & apt::PlaceObject::HasClipDepth) != 0, .Pose = {} };
                }
                else if (found == plan.end())
                {
                    return;
                }
                Clip::Pose& pose = plan[command.Depth].Pose;
                if ((command.Flags & apt::PlaceObject::HasMatrix) != 0)
                {
                    pose.Matrix = affine(command.Transform);
                }
                if ((command.Flags & apt::PlaceObject::HasColour) != 0)
                {
                    const std::array<float, 4> multiply = channels(command.Multiply, 255.f);
                    const std::array<float, 4> add = channels(command.Add, 255.f);
                    pose.Colour = { multiply[0], multiply[1], multiply[2], multiply[3], add[0], add[1], add[2], add[3] };
                }
            });
        }
        std::erase_if(clip.Children, [&](const auto& entry)
        {
            if (entry.second->Dynamic)
            {
                return false;
            }
            const auto found = plan.find(entry.first);
            return found == plan.end() || found->second.Character != entry.second->Placed;
        });
        clip.Frame = frame;
        for (auto& [depth, planned] : plan)
        {
            std::unique_ptr<Clip>& slot = clip.Children[depth];
            if (!slot)
            {
                slot = make(data, planned.Character, &clip, std::move(planned.Name));
                slot->Mask = planned.Mask;
            }
            if (!slot->Scripted)
            {
                slot->After = planned.Pose;
                slot->Before = planned.Pose;
            }
        }
        act(clip, frame);
    }

    std::string_view MovieClip::source(const Clip& clip, const apt::MovieData& data, const apt::TextCharacter& field)
    {
        const std::string* const given = clip.variable();
        const std::string_view variable = given ? std::string_view(*given) : data.text(field.Variable);
        return variable.empty() ? data.text(field.Text) : variable;
    }

    std::string MovieClip::shown(const Clip& clip, const apt::MovieData& data, const apt::TextCharacter& field) const
    {
        const std::string_view source = MovieClip::source(clip, data, field);
        return m_Text ? m_Text(source) : textFor(source);
    }

    std::string MovieClip::textFor(std::string_view source)
    {
        if (source.starts_with('$'))
        {
            if (std::optional<std::string> text = PageScripts::gameString(source.substr(1)))
            {
                return std::move(*text);
            }
        }
        if (source.starts_with('&'))
        {
            return PageScripts::string(source.substr(1)).value_or(std::string());
        }
        // A leading '_' shows what follows it as it is, as "_$" shows "$" (0x11868E).
        if (source.size() > 1 && source.starts_with('_'))
        {
            return std::string(source.substr(1));
        }
        return std::string(source);
    }

    void MovieClip::update(const scene::FrameTime& time, scene::SceneInput&)
    {
        if (!resolve() || !Playing)
        {
            return;
        }
        const float length = frameLength();
        m_Elapsed += time.Delta * std::max(Speed, 0.f);
        for (int tick = 0; m_Elapsed >= length; ++tick)
        {
            m_Elapsed -= length;
            if (tick == MostTicks * std::max(static_cast<int>(Speed), 1))
            {
                m_Elapsed = 0.f;
                break;
            }
            step();
        }
        placeStandIns();
    }

    bool MovieClip::step()
    {
        if (!resolve())
        {
            return false;
        }
        m_Main->settle();
        advance(*m_Main);
        flush();
        return true;
    }

    void MovieClip::draw(scene::Painter& painter)
    {
        const apt::MovieCharacter* const stageOf = m_Main ? &m_Main->Movie->movie() : nullptr;
        if (!stageOf || stageOf->Width == 0 || stageOf->Height == 0)
        {
            return;
        }
        const scene::Point size = widget().Size;
        const scene::Affine base = painter.transform();
        const scene::Affine stage = scene::Affine::scaling({ size.X / static_cast<float>(stageOf->Width), size.Y / static_cast<float>(stageOf->Height) });
        m_Standing.clear();
        for (const StandIn& standIn : m_StandIns)
        {
            const Clip* const clip = standIn.Replaces ? find(standIn.Path) : nullptr;
            if (const Widget* const target = standIn.Target.get(); clip && target)
            {
                m_Standing.emplace_back(clip, target);
            }
        }
        m_Adjusted.clear();
        for (const auto& [path, adjustment] : m_Adjustments)
        {
            if (const Clip* const clip = find(path))
            {
                m_Adjusted.emplace_back(clip, adjustment);
            }
        }
        draw(painter, *m_Main, base * stage, Unchanged, std::clamp(m_Elapsed / frameLength(), 0.f, 1.f));
        painter.setTransform(base);
    }

    void MovieClip::draw(scene::Painter& painter, const Clip& clip, const scene::Affine& parent, const ColourTransform& outer, float between) const
    {
        const scene::Affine& from = clip.Before.Matrix;
        const scene::Affine& to = clip.After.Matrix;
        scene::Affine matrix = { mix(from.A, to.A, between), mix(from.B, to.B, between), mix(from.C, to.C, between), mix(from.D, to.D, between), mix(from.X, to.X, between), mix(from.Y, to.Y, between) };
        ColourTransform own;
        for (std::size_t index = 0; index < own.size(); ++index)
        {
            own[index] = mix(clip.Before.Colour[index], clip.After.Colour[index], between);
        }
        if (clip.Mask || clip.Hidden)
        {
            return;
        }
        const auto adjustmentOf = [this](const Clip* of) -> const Adjustment*
        {
            const auto found = std::ranges::find(m_Adjusted, of, &std::pair<const Clip*, Adjustment>::first);
            return found == m_Adjusted.end() ? nullptr : &found->second;
        };
        if (const Adjustment* const adjusted = m_Adjusted.empty() ? nullptr : adjustmentOf(&clip))
        {
            matrix.X += adjusted->Offset.X;
            matrix.Y += adjusted->Offset.Y;
        }
        if (const Adjustment* const sheet = m_Adjusted.empty() || !clip.Parent ? nullptr : adjustmentOf(clip.Parent); sheet && own[3] > SheetFrom && own[3] < SheetTo)
        {
            own[3] = std::lerp(own[3], std::max(own[3], Darkened), std::clamp(sheet->Darken, 0.f, 1.f));
        }
        const ColourTransform colour = combined(outer, own);
        for (const auto& [standing, target] : m_Standing)
        {
            if (standing == &clip)
            {
                // At its depth, as the widget's tree lays it out on the clip, as faded and
                // tinted as the clip is.
                const float opacity = painter.opacity();
                const scene::Colour tint = painter.tint();
                painter.setOpacity(opacity * std::clamp(colour[3], 0.f, 1.f));
                painter.setTint({ tint[0] * colour[0], tint[1] * colour[1], tint[2] * colour[2], tint[3] });
                target->drawTree(painter);
                painter.setOpacity(opacity);
                painter.setTint(tint);
                return;
            }
        }
        const scene::Affine world = parent * matrix;
        if (!clip.Data)
        {
            return;
        }
        switch (clip.Data->Type)
        {
        case apt::CharacterType::Sprite:
        case apt::CharacterType::Movie:
            for (const auto& [depth, child] : clip.Children)
            {
                draw(painter, *child, world, colour, between);
            }
            break;
        case apt::CharacterType::Shape: {
            const GPointer<const apt::Geometry> geometry = clip.Movie->geometry(clip.Character, *GPointer<const apt::ShapeCharacter>(clip.Data.address()));
            if (!geometry || !geometry->Meshes)
            {
                break;
            }
            painter.setTransform(world);
            for (std::uint32_t index = 0; index < geometry->Count; ++index)
            {
                const apt::Mesh& mesh = geometry->Meshes[index];
                if (!mesh.Corners || !mesh.Corners->Vertices || (mesh.Fill != apt::Mesh::SolidFill && mesh.Fill != apt::Mesh::TexturedFill))
                {
                    continue;
                }
                const scene::Colour tint = applied(colour, halved(channels(mesh.Colour, 128.f)));
                const GPointer<const apt::Vertex> vertices = mesh.Corners->Vertices;
                const GPointer<const apt::TexturedTriangles> textured = mesh.textured();
                if (mesh.Corners->Kind == apt::Triangles::Lines)
                {
                    // A hairline: a unit of the canvas across, however the clip is scaled.
                    const float scale = world.uniformScale();
                    for (std::uint32_t corner = 0; corner + 1 < mesh.Corners->Count && scale > 0.f; corner += 2)
                    {
                        painter.line({ vertices[corner].X, vertices[corner].Y }, { vertices[corner + 1].X, vertices[corner + 1].Y }, tint, 1.f / scale);
                    }
                    continue;
                }
                if (mesh.Corners->Kind != apt::Triangles::TriangleList)
                {
                    continue;
                }
                for (std::uint32_t corner = 0; corner + 2 < mesh.Corners->Count; corner += 3)
                {
                    const std::array<scene::Point, 3> corners = { scene::Point{ vertices[corner].X, vertices[corner].Y }, scene::Point{ vertices[corner + 1].X, vertices[corner + 1].Y }, scene::Point{ vertices[corner + 2].X, vertices[corner + 2].Y } };
                    if (!textured)
                    {
                        painter.triangle(corners[0], corners[1], corners[2], tint);
                        continue;
                    }
                    const apt::MovieData::Texturing texturing = clip.Movie->texturing(*textured);
                    const scene::Affine mapping = affine(texturing.Mapping);
                    painter.texturedTriangle(texturing.Texture, corners, { mapping.apply(corners[0]), mapping.apply(corners[1]), mapping.apply(corners[2]) }, tint);
                }
            }
            break;
        }
        case apt::CharacterType::Text: {
            const apt::TextCharacter& field = *GPointer<const apt::TextCharacter>(clip.Data.address());
            const std::string live = clip.Live ? shown(clip, *clip.Movie, field) : std::string();
            const std::string& text = clip.Live ? live : clip.Text;
            if (text.empty())
            {
                break;
            }
            painter.setTransform(world);
            const scene::TextAlign align = field.Align == apt::TextCharacter::AlignRight ? scene::TextAlign::Right : field.Align == apt::TextCharacter::AlignCentre ? scene::TextAlign::Centre
                                                                                                                                                                    : scene::TextAlign::Left;
            const float x = align == scene::TextAlign::Left ? field.Bounds.Left + TextGutter : align == scene::TextAlign::Right ? field.Bounds.Right - TextGutter
                                                                                                                                : (field.Bounds.Left + field.Bounds.Right) * 0.5f;
            const float size = field.Size * TextScale;
            const scene::Colour shade = applied(colour, halved(channels(field.Colour, 255.f)));
            if (field.Multiline == 0 && field.WordWrap == 0)
            {
                painter.text(text, { x, field.Bounds.Top + TextGutter + TextDrop }, size, shade, align, false, clip.Font);
                break;
            }
            float y = field.Bounds.Top + TextGutter + TextDrop;
            for (const std::string_view line : lines(painter, text, field, size, clip.Font))
            {
                painter.text(line, { x, y }, size, shade, align, false, clip.Font);
                y += size * LineSpacing;
            }
            break;
        }
        default:
            break;
        }
    }
}
