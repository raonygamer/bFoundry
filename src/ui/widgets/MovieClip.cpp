#include <foundry/ui/widgets/MovieClip.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/fixes/WorldLayout.hpp>
#include <foundry/ui/TextBindings.hpp>
#include <foundry/ui/widgets/Widget.hpp>

#include <bjit/Memory.hpp>

#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

namespace foundry::ui::widgets
{
    namespace
    {
        // A clip's colour transform: red, green, blue and alpha multiplied, then added.
        using ColourTransform = std::array<float, 8>;

        constexpr ColourTransform Unchanged = { 1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 0.f };
        // The longest timeline a script's loop or a sprite's ticks walk at once.
        constexpr int MostTicks = 4;
        constexpr float DefaultFrame = 1.f / 30.f;
        // Flash's gutter between a text field's bounds and its text.
        constexpr float TextGutter = 2.f;

        // ARGB as red, green, blue and alpha, by unit for 1.
        std::array<float, 4> channels(std::uint32_t argb, float unit) noexcept
        {
            const auto channel = [&](int shift)
            {
                return std::min(static_cast<float>((argb >> shift) & 0xFF) / unit, 1.f);
            };
            return { channel(16), channel(8), channel(0), channel(24) };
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

        std::uint32_t Character = 0;
        GPointer<const apt::CharacterHeader> Data;
        // The last frame's pose and this one's, which the draw goes between.
        Pose Before;
        Pose After;
        // A sprite's: its timeline, its frame and its children by depth.
        apt::MovieData::Timeline Frames;
        std::uint32_t Frame = 0;
        std::map<std::uint32_t, std::unique_ptr<Clip>> Children;
        // A text field's text, and the game's font it is drawn in.
        std::string Text;
        scene::GameFont Font = 0;

        // Settles every clip at its pose: no motion between frames until the next.
        void settle() noexcept
        {
            Before = After;
            for (auto& [depth, child] : Children)
            {
                child->settle();
            }
        }
    };

    MovieClip::MovieClip(std::string movie) :
        m_Name(std::move(movie))
    {
        resolve();
    }

    MovieClip::~MovieClip() = default;

    bool MovieClip::resolve()
    {
        if (m_Main)
        {
            return true;
        }
        m_Data = apt::MovieData::find(m_Name);
        if (!m_Data)
        {
            return false;
        }
        m_Main = std::make_unique<Clip>();
        m_Main->Data = GPointer<const apt::CharacterHeader>(GPointer<const apt::MovieCharacter>::of(&m_Data->movie()).address());
        m_Main->Frames = m_Data->timeline(m_Main->Data);
        run(*m_Main, 0);
        m_Main->settle();
        return true;
    }

    void MovieClip::attached()
    {
        resolve();
    }

    std::optional<std::uint32_t> MovieClip::frameOf(std::string_view label) const
    {
        if (!m_Main)
        {
            return std::nullopt;
        }
        for (std::uint32_t frame = 0; frame < m_Main->Frames.Count; ++frame)
        {
            std::optional<std::uint32_t> found;
            m_Data->visit(m_Main->Frames, frame, [&](std::uint32_t type, bjit::Address address)
            {
                if (type == apt::FrameCommandType::Label && apt::sameName(m_Data->text(GPointer<const apt::FrameLabel>(address)->Name), label))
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

    float MovieClip::frameLength() const noexcept
    {
        return m_Data && m_Data->movie().FrameMilliseconds != 0 ? static_cast<float>(m_Data->movie().FrameMilliseconds) / 1000.f : DefaultFrame;
    }

    std::uint32_t MovieClip::frame() const noexcept
    {
        return m_Main ? m_Main->Frame : 0;
    }

    std::unique_ptr<MovieClip::Clip> MovieClip::make(std::uint32_t character) const
    {
        auto clip = std::make_unique<Clip>();
        clip->Character = character;
        clip->Data = m_Data->character(character);
        if (!clip->Data)
        {
            return clip;
        }
        switch (clip->Data->Type)
        {
        case apt::CharacterType::Sprite:
            clip->Frames = m_Data->timeline(clip->Data);
            run(*clip, 0);
            break;
        case apt::CharacterType::Text: {
            const apt::TextCharacter& field = *GPointer<const apt::TextCharacter>(clip->Data.address());
            clip->Text = shown(field);
            const GPointer<const apt::CharacterHeader> font = m_Data->character(field.Font);
            const GPointer<fixes::layout::Game> game = black::Game::current ? *black::Game::current : nullptr;
            if (font && font->Type == apt::CharacterType::Font && game && black::Game::fontNamed)
            {
                clip->Font = black::Game::fontNamed(game, m_Data->pointer(GPointer<const apt::FontCharacter>(font.address())->Name)).address();
            }
            break;
        }
        default:
            break;
        }
        clip->settle();
        return clip;
    }

    void MovieClip::run(Clip& clip, std::uint32_t frame) const
    {
        m_Data->visit(clip.Frames, frame, [&](std::uint32_t type, bjit::Address address)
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
    }

    void MovieClip::place(Clip& parent, const apt::PlaceObject& command) const
    {
        std::unique_ptr<Clip>& slot = parent.Children[command.Depth];
        const bool character = (command.Flags & apt::PlaceObject::HasCharacter) != 0;
        const bool created = character && (!slot || (command.Flags & apt::PlaceObject::Move) == 0 || slot->Character != command.Character);
        if (created)
        {
            slot = make(command.Character);
        }
        else if (!slot)
        {
            parent.Children.erase(command.Depth);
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

    void MovieClip::advance(Clip& clip, bool main) const
    {
        // The clips already there play their frame first; what this frame places starts at
        // its first.
        for (auto& [depth, child] : clip.Children)
        {
            if (child->Frames.Count > 1)
            {
                advance(*child, false);
            }
        }
        if (clip.Frames.Count <= 1)
        {
            return;
        }
        if (clip.Frame + 1 < clip.Frames.Count)
        {
            run(clip, ++clip.Frame);
        }
        else
        {
            go(clip, 0);
        }
        if (main && m_Loop && clip.Frame == m_Loop->At)
        {
            go(clip, m_Loop->To);
        }
    }

    void MovieClip::go(Clip& clip, std::uint32_t frame) const
    {
        frame = std::min(frame, clip.Frames.Count - 1);
        if (frame > clip.Frame)
        {
            while (clip.Frame < frame)
            {
                run(clip, ++clip.Frame);
            }
            return;
        }

        // Back: the display list as the frames up to it leave it. The clips that stay
        // with the same character keep playing; the others start again.
        struct Planned
        {
            std::uint32_t Character = 0;
            Clip::Pose Pose;
        };

        std::map<std::uint32_t, Planned> plan;
        for (std::uint32_t at = 0; at <= frame; ++at)
        {
            m_Data->visit(clip.Frames, at, [&](std::uint32_t type, bjit::Address address)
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
                    plan[command.Depth] = { .Character = command.Character, .Pose = {} };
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
            const auto found = plan.find(entry.first);
            return found == plan.end() || found->second.Character != entry.second->Character;
        });
        for (const auto& [depth, planned] : plan)
        {
            std::unique_ptr<Clip>& slot = clip.Children[depth];
            if (!slot)
            {
                slot = make(planned.Character);
            }
            slot->After = planned.Pose;
            slot->Before = planned.Pose;
        }
        clip.Frame = frame;
    }

    std::string MovieClip::shown(const apt::TextCharacter& field) const
    {
        const std::string_view variable = m_Data->text(field.Variable);
        const std::string_view source = variable.empty() ? m_Data->text(field.Text) : variable;
        if (Text)
        {
            return Text(source);
        }
        if (source.starts_with('$') && black::StringTable::lookup && black::StringTable::current)
        {
            const GPointer<const char> text = black::StringTable::lookup.withRegisters({ { bjit::Register::ECX, *black::StringTable::current } }, TextBindings::stringID(source.substr(1)));
            if (text)
            {
                return std::string(text.get(), strnlen(text.get(), 1024));
            }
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
        m_Elapsed += time.Delta;
        for (int tick = 0; m_Elapsed >= length; ++tick)
        {
            m_Elapsed -= length;
            if (tick == MostTicks)
            {
                m_Elapsed = 0.f;
                break;
            }
            m_Main->settle();
            advance(*m_Main, true);
        }
    }

    void MovieClip::draw(scene::Painter& painter)
    {
        if (!m_Main || m_Data->movie().Width == 0 || m_Data->movie().Height == 0)
        {
            return;
        }
        const scene::Point size = widget().Size;
        const scene::Affine base = painter.transform();
        const scene::Affine stage = scene::Affine::scaling({ size.X / static_cast<float>(m_Data->movie().Width), size.Y / static_cast<float>(m_Data->movie().Height) });
        draw(painter, *m_Main, base * stage, Unchanged, std::clamp(m_Elapsed / frameLength(), 0.f, 1.f));
        painter.setTransform(base);
    }

    void MovieClip::draw(scene::Painter& painter, const Clip& clip, const scene::Affine& parent, const ColourTransform& outer, float between) const
    {
        const scene::Affine& from = clip.Before.Matrix;
        const scene::Affine& to = clip.After.Matrix;
        const scene::Affine matrix = { mix(from.A, to.A, between), mix(from.B, to.B, between), mix(from.C, to.C, between), mix(from.D, to.D, between), mix(from.X, to.X, between), mix(from.Y, to.Y, between) };
        ColourTransform own;
        for (std::size_t index = 0; index < own.size(); ++index)
        {
            own[index] = mix(clip.Before.Colour[index], clip.After.Colour[index], between);
        }
        const scene::Affine world = parent * matrix;
        const ColourTransform colour = combined(outer, own);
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
            const GPointer<const apt::Geometry> geometry = m_Data->geometry(clip.Character, *GPointer<const apt::ShapeCharacter>(clip.Data.address()));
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
                const scene::Colour tint = applied(colour, channels(mesh.Colour, 128.f));
                const GPointer<const apt::Vertex> vertices = mesh.Corners->Vertices;
                const GPointer<const apt::TexturedTriangles> textured = mesh.textured();
                for (std::uint32_t corner = 0; corner + 2 < mesh.Corners->Count; corner += 3)
                {
                    const std::array<scene::Point, 3> corners = { scene::Point{ vertices[corner].X, vertices[corner].Y }, scene::Point{ vertices[corner + 1].X, vertices[corner + 1].Y }, scene::Point{ vertices[corner + 2].X, vertices[corner + 2].Y } };
                    if (!textured)
                    {
                        painter.triangle(corners[0], corners[1], corners[2], tint);
                        continue;
                    }
                    const apt::MovieData::Texturing texturing = m_Data->texturing(*textured);
                    const scene::Affine mapping = affine(texturing.Mapping);
                    painter.texturedTriangle(texturing.Texture, corners, { mapping.apply(corners[0]), mapping.apply(corners[1]), mapping.apply(corners[2]) }, tint);
                }
            }
            break;
        }
        case apt::CharacterType::Text: {
            const apt::TextCharacter& field = *GPointer<const apt::TextCharacter>(clip.Data.address());
            if (clip.Text.empty())
            {
                break;
            }
            painter.setTransform(world);
            const scene::TextAlign align = field.Align == apt::TextCharacter::AlignRight ? scene::TextAlign::Right : field.Align == apt::TextCharacter::AlignCentre ? scene::TextAlign::Centre
                                                                                                                                                                    : scene::TextAlign::Left;
            const float x = align == scene::TextAlign::Left ? field.Bounds.Left + TextGutter : align == scene::TextAlign::Right ? field.Bounds.Right - TextGutter
                                                                                                                                : (field.Bounds.Left + field.Bounds.Right) * 0.5f;
            painter.text(clip.Text, { x, field.Bounds.Top + TextGutter }, field.Size * TextScale, applied(colour, channels(field.Colour, 255.f)), align, false, clip.Font);
            break;
        }
        default:
            break;
        }
    }
}
