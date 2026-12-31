#include <foundry/ui/scene/DrawList.hpp>

#include <foundry/interface/GameCanvas.hpp>

namespace foundry::ui::scene
{
    void DrawList::Replay(interface::GameCanvas& canvas) const
    {
        for (const Command& command : commands)
        {
            const std::array<float, 6>& v = command.Values;
            switch (command.Type)
            {
            case Command::Kind::Rectangle:
                canvas.Rectangle(v[0], v[1], v[2], v[3], command.Tint);
                break;
            case Command::Kind::Triangle:
                canvas.Triangle(v[0], v[1], v[2], v[3], v[4], v[5], command.Tint);
                break;
            case Command::Kind::Line:
                canvas.Line(v[0], v[1], v[2], v[3], command.Tint, v[4]);
                break;
            case Command::Kind::Text:
                canvas.Text(std::string_view(characters).substr(command.TextStart, command.TextLength), v[0], v[1], v[2], command.Tint, command.Shadow, command.Font);
                break;
            case Command::Kind::TexturedTriangle:
                canvas.TexturedTriangle(command.Texture, v, command.UV, command.Tint);
                break;
            case Command::Kind::NativeImage:
                canvas.NativeImage(command.Texture, v, command.Tint);
                break;
            case Command::Kind::Path:
                canvas.Fill(*paths[command.Texture], { v[0], v[1], v[2], v[3], v[4], v[5] }, command.Tint);
                break;
            case Command::Kind::Clip:
                canvas.PushClip(v[0], v[1], v[2], v[3]);
                break;
            case Command::Kind::ClipEnd:
                canvas.PopClip();
                break;
            }
        }
    }
}
