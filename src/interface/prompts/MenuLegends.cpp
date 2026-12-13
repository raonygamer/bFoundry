#include <foundry/interface/prompts/MenuLegends.hpp>

#include <foundry/apt/AptValue.hpp>
#include <foundry/input/controls/ActiveDevice.hpp>
#include <foundry/interface/prompts/ControllerArtwork.hpp>
#include <foundry/interface/prompts/MenuArtwork.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <utility>

namespace foundry::interface
{
    /// Footer button assignments and bounded inspection of Apt display lists.
    namespace
    {
        constexpr std::int32_t ConfirmButton = 0; ///< Console A index used by confirm and accept footers.
        constexpr std::int32_t BackButton = 1;    ///< Console B index used by back and cancel footers.
        constexpr std::int32_t StartButton = 12;  ///< Console Start index used by start footers.
        /// The pad's up, which a footer shows as up and down.
        constexpr std::int32_t PadButton = 8;
        /// How deep in the movie footers are looked for, and how many clips at most.
        constexpr unsigned FooterDepth = 8;
        constexpr unsigned MostClips = 4096; ///< Traversal budget for a single search level.

        /// Compares footer part names without regard to letter case.
        ///
        /// @param name Name in the clip.
        /// @param other Expected part name.
        /// @return True if the case-folded bytes match.
        bool SameName(std::string_view name, std::string_view other) noexcept
        {
            return std::ranges::equal(name, other, [](char a, char b)
            {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        }

        /// Tests whether a footer part has an eligible instance type.
        ///
        /// @param clip Live clip under inspection.
        /// @return True for a shape through an animation, excluding level containers.
        bool Character(GPointer<const apt::CIH> clip) noexcept
        {
            const auto type = static_cast<std::uint32_t>(clip->Value.GetType());
            return type >= static_cast<std::uint32_t>(apt::ValueType::CharacterShapeInst) && type <= static_cast<std::uint32_t>(apt::ValueType::CharacterAnimationInst);
        }

        /// Searches depth first for a field with a nonempty variable, inspecting up to 256 siblings per list.
        ///
        /// @param clip Parent of the fields to inspect.
        /// @param depth Remaining descents beyond direct children.
        /// @return The first variable name borrowed from Apt, empty if absent.
        std::string_view TextVariable(GPointer<apt::CIH> clip, unsigned depth)
        {
            unsigned remaining = 256;
            for (GPointer<apt::CIH> child = clip->GetFirstChild(); child && remaining-- != 0; child = child->Next)
            {
                if (const GPointer<apt::TextInst> text = child->GetText(); text && !text->VarValue.GetView().empty())
                {
                    return text->VarValue.GetView();
                }
                if (depth != 0)
                {
                    if (const std::string_view variable = TextVariable(child, depth - 1); !variable.empty())
                    {
                        return variable;
                    }
                }
            }
            return {};
        }
    }

    std::int32_t MenuLegends::Legend(std::string_view names) noexcept
    {
        std::string id(names);
        std::ranges::transform(id, id.begin(), [](unsigned char c)
        {
            return static_cast<char>(std::tolower(c));
        });
        const auto has = [&id](std::string_view part)
        {
            return id.find(part) != std::string::npos;
        };
        if (has("back") || has("cancel") || id.starts_with("rc_p1"))
        {
            return BackButton;
        }
        if (has("confirm") || has("accept") || id.starts_with("rc_p0"))
        {
            return ConfirmButton;
        }
        if (has("start"))
        {
            return StartButton;
        }
        if (has("select") || has("navigate"))
        {
            return PadButton;
        }
        return -1;
    }

    std::int32_t MenuLegends::Action(GPointer<apt::CIH> group, GPointer<apt::CIH> text) const
    {
        std::string id(group->GetName());
        id += TextVariable(text, 4);
        return Legend(id);
    }

    std::uint64_t MenuLegends::GetState() const
    {
        if (!controllers || !device)
        {
            return 0;
        }
        return static_cast<std::uint64_t>(controllers->GetFamily()) << 1 | (device->IsKeyboardActive() ? 1 : 0);
    }

    std::uint32_t MenuLegends::Glyph(std::int32_t button, std::string_view key) const
    {
        if (!controllers || !device)
        {
            return 0;
        }
        return artwork.Image(controllers->Legend(button, key, device->IsKeyboardActive()));
    }

    void MenuLegends::Show(GPointer<apt::CIH> text, std::int32_t button, std::string key)
    {
        if (!text)
        {
            return;
        }
        Command shown = { text, text->Parent, text->Data, std::string(text->GetName()), button, std::move(key), false };
        const auto command = std::ranges::find(commands, text, &Command::Text);
        if (command != commands.end())
        {
            *command = std::move(shown);
            return;
        }
        commands.push_back(std::move(shown));
    }

    void MenuLegends::Hide(GPointer<apt::CIH> text)
    {
        std::erase_if(commands, [text](const Command& command)
        {
            return command.Text == text;
        });
    }

    bool MenuLegends::PlaceCommand(GPointer<apt::CIH> clip, bool keyboard)
    {
        const auto command = std::ranges::find(commands, clip, &Command::Text);
        if (command == commands.end())
        {
            return false;
        }
        if (!command->ShowsAt(clip))
        {
            commands.erase(command);
            return false;
        }
        if (!std::exchange(command->Placed, true))
        {
            artwork.Place(clip, controllers->Legend(command->Button, command->Key, keyboard));
        }
        return true;
    }

    void MenuLegends::Decorate(GPointer<apt::CIH> root)
    {
        artwork.Clear();
        for (Command& command : commands)
        {
            command.Placed = false;
        }
        if (root && controllers && device)
        {
            Place(root, device->IsKeyboardActive(), FooterDepth);
        }
    }

    void MenuLegends::Place(GPointer<apt::CIH> root, bool keyboard, unsigned depth)
    {
        unsigned remaining = MostClips;
        for (GPointer<apt::CIH> group = root->GetFirstChild(); group && remaining != 0; group = group->Next)
        {
            --remaining;
            if (PlaceCommand(group, keyboard))
            {
                continue;
            }
            GPointer<apt::CIH> icon;
            GPointer<apt::CIH> text;
            for (GPointer<apt::CIH> part = group->GetFirstChild(); part && remaining != 0; part = part->Next)
            {
                --remaining;
                if (part->GetName().empty() || !Character(part) || PlaceCommand(part, keyboard))
                {
                    continue;
                }
                if (SameName(part->GetName(), "Button"))
                {
                    icon = part;
                }
                else if (SameName(part->GetName(), "Text"))
                {
                    text = part;
                }
            }
            // The pad's footer has no button of its own: its arrows are unnamed parts below
            // its text.
            if (!icon && text && Action(group, text) == PadButton)
            {
                if (artwork.Place(text, controllers->Legend(PadButton, "K:UP+DOWN", keyboard)))
                {
                    unsigned budget = MostClips;
                    for (GPointer<apt::CIH> part = group->GetFirstChild(); part && budget-- != 0; part = part->Next)
                    {
                        if (part->GetDepth() < text->GetDepth() && part->GetName().empty())
                        {
                            part->SetVisible(false);
                        }
                    }
                }
                continue;
            }
            if (!icon || !text)
            {
                if (depth != 0)
                {
                    Place(group, keyboard, depth - 1);
                }
                continue;
            }
            const std::int32_t button = Action(group, text);
            if (button < 0)
            {
                continue;
            }
            std::string_view key = "K:ENTER";
            if (button == PadButton)
            {
                key = "K:UP+DOWN";
            }
            else if (button == BackButton)
            {
                key = "K:ESCAPE";
            }
            if (artwork.Place(text, controllers->Legend(button, key, keyboard)))
            {
                icon->SetVisible(false);
            }
        }
    }
}
