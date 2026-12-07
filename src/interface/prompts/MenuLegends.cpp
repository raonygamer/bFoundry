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
    namespace
    {
        constexpr std::int32_t ConfirmButton = 0;
        constexpr std::int32_t BackButton = 1;
        constexpr std::int32_t StartButton = 12;
        // The pad's up, which a footer shows as up and down.
        constexpr std::int32_t PadButton = 8;
        // How deep in the movie footers are looked for, and how many clips at most.
        constexpr unsigned FooterDepth = 8;
        constexpr unsigned MostClips = 4096;

        bool sameName(std::string_view name, std::string_view other) noexcept
        {
            return std::ranges::equal(name, other, [](char a, char b)
            {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        }

        // Whether a clip is a character's instance, as a footer's parts are.
        bool character(GPointer<const apt::CIH> clip) noexcept
        {
            const auto type = static_cast<std::uint32_t>(clip->Value.type());
            return type >= static_cast<std::uint32_t>(apt::ValueType::CharacterShapeInst) && type <= static_cast<std::uint32_t>(apt::ValueType::CharacterAnimationInst);
        }

        // The variable the first text field within clip shows.
        std::string_view textVariable(GPointer<apt::CIH> clip, unsigned depth)
        {
            unsigned remaining = 256;
            for (GPointer<apt::CIH> child = clip->firstChild(); child && remaining-- != 0; child = child->Next)
            {
                if (const GPointer<apt::TextInst> text = child->text(); text && !text->VarValue.view().empty())
                {
                    return text->VarValue.view();
                }
                if (depth != 0)
                {
                    if (const std::string_view variable = textVariable(child, depth - 1); !variable.empty())
                    {
                        return variable;
                    }
                }
            }
            return {};
        }
    }

    std::int32_t MenuLegends::legend(std::string_view names) noexcept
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

    std::int32_t MenuLegends::action(GPointer<apt::CIH> group, GPointer<apt::CIH> text) const
    {
        std::string id(group->name());
        id += textVariable(text, 4);
        return legend(id);
    }

    std::uint64_t MenuLegends::state() const
    {
        if (!m_Controllers || !m_Device)
        {
            return 0;
        }
        return static_cast<std::uint64_t>(m_Controllers->family()) << 1 | (m_Device->keyboardActive() ? 1 : 0);
    }

    std::uint32_t MenuLegends::glyph(std::int32_t button, std::string_view key) const
    {
        if (!m_Controllers || !m_Device)
        {
            return 0;
        }
        return m_Artwork.image(m_Controllers->legend(button, key, m_Device->keyboardActive()));
    }

    void MenuLegends::show(GPointer<apt::CIH> text, std::int32_t button, std::string key)
    {
        if (!text)
        {
            return;
        }
        Command shown = { text, text->Parent, text->Data, std::string(text->name()), button, std::move(key), false };
        const auto command = std::ranges::find(m_Commands, text, &Command::Text);
        if (command != m_Commands.end())
        {
            *command = std::move(shown);
            return;
        }
        m_Commands.push_back(std::move(shown));
    }

    void MenuLegends::hide(GPointer<apt::CIH> text)
    {
        std::erase_if(m_Commands, [text](const Command& command)
        {
            return command.Text == text;
        });
    }

    bool MenuLegends::placeCommand(GPointer<apt::CIH> clip, bool keyboard)
    {
        const auto command = std::ranges::find(m_Commands, clip, &Command::Text);
        if (command == m_Commands.end())
        {
            return false;
        }
        if (!command->showsAt(clip))
        {
            m_Commands.erase(command);
            return false;
        }
        if (!std::exchange(command->Placed, true))
        {
            m_Artwork.place(clip, m_Controllers->legend(command->Button, command->Key, keyboard));
        }
        return true;
    }

    void MenuLegends::decorate(GPointer<apt::CIH> root)
    {
        m_Artwork.clear();
        for (Command& command : m_Commands)
        {
            command.Placed = false;
        }
        if (root && m_Controllers && m_Device)
        {
            place(root, m_Device->keyboardActive(), FooterDepth);
        }
    }

    void MenuLegends::place(GPointer<apt::CIH> root, bool keyboard, unsigned depth)
    {
        unsigned remaining = MostClips;
        for (GPointer<apt::CIH> group = root->firstChild(); group && remaining != 0; group = group->Next)
        {
            --remaining;
            if (placeCommand(group, keyboard))
            {
                continue;
            }
            GPointer<apt::CIH> icon;
            GPointer<apt::CIH> text;
            for (GPointer<apt::CIH> part = group->firstChild(); part && remaining != 0; part = part->Next)
            {
                --remaining;
                if (part->name().empty() || !character(part) || placeCommand(part, keyboard))
                {
                    continue;
                }
                if (sameName(part->name(), "Button"))
                {
                    icon = part;
                }
                else if (sameName(part->name(), "Text"))
                {
                    text = part;
                }
            }
            // The pad's footer has no button of its own: its arrows are unnamed parts below
            // its text.
            if (!icon && text && action(group, text) == PadButton)
            {
                if (m_Artwork.place(text, m_Controllers->legend(PadButton, "K:UP+DOWN", keyboard)))
                {
                    unsigned budget = MostClips;
                    for (GPointer<apt::CIH> part = group->firstChild(); part && budget-- != 0; part = part->Next)
                    {
                        if (part->depth() < text->depth() && part->name().empty())
                        {
                            part->setVisible(false);
                        }
                    }
                }
                continue;
            }
            if (!icon || !text)
            {
                if (depth != 0)
                {
                    place(group, keyboard, depth - 1);
                }
                continue;
            }
            const std::int32_t button = action(group, text);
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
            if (m_Artwork.place(text, m_Controllers->legend(button, key, keyboard)))
            {
                icon->setVisible(false);
            }
        }
    }
}
