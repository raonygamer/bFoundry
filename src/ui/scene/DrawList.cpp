#include <foundry/ui/scene/DrawList.hpp>

#include <foundry/interface/GameCanvas.hpp>

namespace foundry::ui::scene
{
    void DrawList::replay(interface::GameCanvas& canvas) const
    {
        for (const Command& command : m_Commands)
        {
            const std::array<float, 6>& v = command.Values;
            switch (command.Type)
            {
            case Command::Kind::Rectangle:
                canvas.rectangle(v[0], v[1], v[2], v[3], command.Tint);
                break;
            case Command::Kind::Triangle:
                canvas.triangle(v[0], v[1], v[2], v[3], v[4], v[5], command.Tint);
                break;
            case Command::Kind::Line:
                canvas.line(v[0], v[1], v[2], v[3], command.Tint, v[4]);
                break;
            case Command::Kind::Text:
                canvas.text(std::string_view(m_Characters).substr(command.TextStart, command.TextLength), v[0], v[1], v[2], command.Tint, command.Shadow, command.Font);
                break;
            case Command::Kind::TexturedTriangle:
                canvas.texturedTriangle(command.Texture, v, command.UV, command.Tint);
                break;
            case Command::Kind::Clip:
                canvas.pushClip(v[0], v[1], v[2], v[3]);
                break;
            case Command::Kind::ClipEnd:
                canvas.popClip();
                break;
            }
        }
    }
}
