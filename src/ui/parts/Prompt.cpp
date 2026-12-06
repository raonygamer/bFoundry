#include <foundry/ui/parts/Prompt.hpp>

#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/widgets/Animation.hpp>
#include <foundry/ui/widgets/Widget.hpp>
#include <foundry/ui/widgets/WidgetScene.hpp>

namespace foundry::ui::parts
{
    namespace
    {
        constexpr float Frame = 1.f / 30.f;
        // The movies' prompts' button over its frames 0 to 9: grown by a third at frame 4,
        // back by frame 9.
        constexpr float FlashGrowth = 1.3f;
    }

    void PromptCaption::draw(scene::Painter& painter)
    {
        const scene::GameFont font = Font != 0 ? Font : menuFont().address();
        if (font != 0)
        {
            painter.text(Caption, TextAt, Size, Colour, scene::TextAlign::Left, false, font);
        }
    }

    void PromptGlyph::draw(scene::Painter& painter)
    {
        painter.image(Image, { -0.5f * Size, -0.5f * Size, Size, Size }, Colour);
    }

    std::shared_ptr<widgets::Widget> Prompt::construct(widgets::WidgetScene& scene) const
    {
        std::shared_ptr<widgets::Widget> root = scene.create("prompt");
        root->addComponent<PromptCaption>().Caption = Caption;
        widgets::Widget& glyph = root->addChild(std::string(GlyphName));
        glyph.addComponent<PromptGlyph>().Image = Image;
        widgets::Animation& flash = root->addComponent<widgets::Animation>(std::string(Flash));
        for (const widgets::Property scale : { widgets::Property::ScaleX, widgets::Property::ScaleY })
        {
            flash.track(std::string(GlyphName), scale, { { 0.f, 1.f }, { 4 * Frame, FlashGrowth }, { 9 * Frame, 1.f } });
        }
        return root;
    }
}
