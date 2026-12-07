#include <foundry/apt/MovieData.hpp>

#include <foundry/fixes/FrontEndLayout.hpp>

#include <algorithm>
#include <bit>
#include <cstring>

namespace foundry::apt
{
    namespace
    {
        // The game's resource names are coded 12 characters in base 40, each by its digit
        // (0xC0C00): "_" 39, letters 13 on, digits 3 on, "/" 2, "-" 1.
        constexpr std::uint32_t CodeLength = 12;
        constexpr std::uint64_t CodeBase = 40;
        constexpr std::uint64_t FirstDigit = 3;

        std::string_view view(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 256)) : std::string_view();
        }

        // "../FEAudio/FEAudio": the movie is the last part.
        std::string_view movieOf(std::string_view file) noexcept
        {
            if (const std::size_t slash = file.rfind('/'); slash != std::string_view::npos)
            {
                file.remove_prefix(slash + 1);
            }
            return file;
        }
    }

    std::uint64_t geometryKey(std::uint32_t index) noexcept
    {
        char digits[10];
        std::uint32_t count = 0;
        do
        {
            digits[count++] = static_cast<char>(index % 10);
            index /= 10;
        }
        while (index != 0 && count < std::size(digits));
        std::uint64_t key = 0;
        for (std::uint32_t position = 0; position < CodeLength; ++position)
        {
            key *= CodeBase;
            if (position < count)
            {
                key += FirstDigit + static_cast<std::uint64_t>(digits[count - 1 - position]);
            }
        }
        return key;
    }

    std::optional<MovieData> MovieData::find(std::string_view name) noexcept
    {
        if (const std::size_t slash = name.find_last_of("/\\"); slash != std::string_view::npos)
        {
            name.remove_prefix(slash + 1);
        }
        // The front end's table of the PS2's movies and the Xbox's in their place (0x2AC274).
        if (sameName(name, "CorePS2"))
        {
            name = "CoreXbox";
        }
        else if (sameName(name, "CommonPS2"))
        {
            name = "CommonXbox";
        }
        const fixes::layout::FrontEnd* const frontEnd = fixes::layout::FrontEnd::current();
        if (!frontEnd)
        {
            return std::nullopt;
        }
        for (const GPointer<const fixes::layout::Container> container : frontEnd->Containers)
        {
            if (!container || container->Magic != fixes::layout::Container::Signature || !container->Entries)
            {
                continue;
            }
            for (std::uint32_t index = 0; index < container->Count; ++index)
            {
                const GPointer<const fixes::layout::ContainerEntry> entry = container->Entries[index];
                if (!entry || !entry->Movie || !sameName(view(entry->Name.get()), name))
                {
                    continue;
                }
                const fixes::layout::ContainerEntry::Data& data = *entry->Movie;
                if (data.AptData == 0 || data.Constants == 0)
                {
                    return std::nullopt;
                }
                // The constant file names the movie by its offset in Apt's data.
                const GPointer<const MovieCharacter> movie(data.AptData + *GPointer<const std::uint32_t>(data.Constants + 0x14));
                if (movie->Header.Type != CharacterType::Movie)
                {
                    return std::nullopt;
                }
                return MovieData(data, movie);
            }
        }
        return std::nullopt;
    }

    GPointer<const CharacterHeader> MovieData::character(std::uint32_t index) const noexcept
    {
        const bjit::Address characters = resolve(m_Movie->Characters.address());
        if (characters == 0 || index >= m_Movie->CharacterCount)
        {
            return nullptr;
        }
        return GPointer<const CharacterHeader>(resolve(GPointer<const bjit::Address>(characters)[index]));
    }

    MovieData::Timeline MovieData::timeline(GPointer<const CharacterHeader> character) const noexcept
    {
        if (!character)
        {
            return {};
        }
        if (character->Type == CharacterType::Sprite)
        {
            const SpriteCharacter& sprite = *GPointer<const SpriteCharacter>(character.address());
            return { sprite.FrameCount, resolve(sprite.Frames.address()) };
        }
        if (character->Type == CharacterType::Movie)
        {
            const MovieCharacter& movie = *GPointer<const MovieCharacter>(character.address());
            return { movie.FrameCount, resolve(movie.Frames.address()) };
        }
        return {};
    }

    GPointer<const Geometry> MovieData::geometry(std::uint32_t index, const ShapeCharacter& shape) const noexcept
    {
        if (shape.Shape >= m_Entry->AptData)
        {
            return GPointer<const Geometry>(shape.Shape);
        }
        return m_Entry->Geometries ? GPointer<const Geometry>(m_Entry->Geometries->find(geometryKey(index))) : nullptr;
    }

    MovieData::Texturing MovieData::texturing(const TexturedTriangles& mesh) const noexcept
    {
        if (mesh.Texture != 0)
        {
            return { mesh.Texture, mesh.Mapping };
        }
        // Not loaded by Apt: from the image's space to its rectangle of its page.
        const GPointer<const Image> image = m_Entry->Images ? GPointer<const Image>(m_Entry->Images->find(mesh.Image)) : nullptr;
        if (!image || image->Page >= m_Entry->PageCount || !m_Entry->Pages)
        {
            return {};
        }
        const Matrix& own = mesh.Mapping;
        return { m_Entry->Pages[image->Page], { image->Width * own.A, image->Height * own.B, image->Width * own.C, image->Height * own.D, image->U + image->Width * own.X, image->V + image->Height * own.Y } };
    }

    std::optional<MovieData::Imported> MovieData::imported(std::uint32_t character) const noexcept
    {
        const bjit::Address imports = resolve(m_Movie->Imports.address());
        for (std::uint32_t index = 0; imports != 0 && index < m_Movie->ImportCount; ++index)
        {
            const GPointer<const Import> entries(imports);
            const Import& entry = entries[index];
            if (entry.Character != character)
            {
                continue;
            }
            return Imported{ .Movie = movieOf(text(entry.File)), .Name = text(entry.Name) };
        }
        return std::nullopt;
    }

    std::vector<std::string_view> MovieData::importedMovies() const
    {
        std::vector<std::string_view> movies;
        const bjit::Address imports = resolve(m_Movie->Imports.address());
        for (std::uint32_t index = 0; imports != 0 && index < m_Movie->ImportCount; ++index)
        {
            const std::string_view movie = movieOf(text(GPointer<const Import>(imports)[index].File));
            if (!movie.empty() && std::ranges::find(movies, movie) == movies.end())
            {
                movies.push_back(movie);
            }
        }
        return movies;
    }

    std::optional<std::uint32_t> MovieData::exported(std::string_view name) const noexcept
    {
        const bjit::Address exports = resolve(m_Movie->Exports.address());
        for (std::uint32_t index = 0; exports != 0 && index < m_Movie->ExportCount; ++index)
        {
            const GPointer<const Export> entries(exports);
            const Export& entry = entries[index];
            if (sameName(text(entry.Name), name))
            {
                return entry.Character;
            }
        }
        return std::nullopt;
    }

    std::vector<Export> MovieData::exports() const
    {
        std::vector<Export> made;
        const bjit::Address exports = resolve(m_Movie->Exports.address());
        for (std::uint32_t index = 0; exports != 0 && index < m_Movie->ExportCount; ++index)
        {
            const GPointer<const Export> entries(exports);
            const Export& entry = entries[index];
            made.push_back({ .Name = pointer(entry.Name), .Character = entry.Character });
        }
        return made;
    }

    std::optional<std::vector<MovieData::ClipCall>> MovieData::clipScript(const FrameAction& action) const
    {
        // ActionScript's operations, Apt's encoding (EA's own from 0x56): those from 0x80 have
        // their operands at the next 4-byte boundary, but for EA's that take a byte.
        enum : std::uint8_t
        {
            End = 0x00,
            Play = 0x06,
            Stop = 0x07,
            Pop = 0x17,
            GetVariable = 0x1C,
            GetMember = 0x4E,
            CallMethod = 0x52,
            PushTrue = 0x59,
            PushFalse = 0x5A,
            PushNull = 0x5B,
            PushUndefined = 0x5C,
            CallMethodPop = 0x5E,
            PushZero = 0x70,
            PushOne = 0x71,
            GotoFrame = 0x81,
            ConstantPool = 0x88,
            GotoLabel = 0x8C,
            PushData = 0x96,
            PushString = 0xA1,
            PushConstantByte = 0xA2,
            PushConstantWord = 0xA3,
            PushValueOfVariable = 0xAE,
            GetNamedMember = 0xAF,
            CallNamedMethodPop = 0xB2,
            PushFloat = 0xB4,
            PushByte = 0xB5,
            PushShort = 0xB6,
            PushLong = 0xB7,
        };

        // The constant file's values, by their type.
        enum : std::uint32_t
        {
            UndefinedConstant = 0,
            NullConstant = 3,
            StringConstant = 1,
            BooleanConstant = 5,
            FloatConstant = 6,
            IntegerConstant = 7,
            PooledConstant = 8,
        };

        // The constant file's count of values and the values, {type, value} each.
        constexpr bjit::Address ConstantCount = 0x18;
        constexpr bjit::Address ConstantItems = 0x1C;
        // Longer is not a timeline's script.
        constexpr std::uint32_t MostOperations = 64;
        constexpr std::uint32_t MostArguments = 4;

        // A clip's path, a name or a number, as the script pushes them.
        struct Value
        {
            enum class Kind : std::uint8_t
            {
                None,
                Number,
                Text,
                Clip,
            };

            Kind Type = Kind::None;
            double Number = 0.0;
            std::string Text;

            static Value number(double number)
            {
                Value made;
                made.Type = Kind::Number;
                made.Number = number;
                return made;
            }

            static Value text(Kind type, std::string text)
            {
                Value made;
                made.Type = type;
                made.Text = std::move(text);
                return made;
            }
        };

        const auto own = [](ClipCall::Method kind)
        {
            ClipCall made;
            made.Kind = kind;
            return made;
        };

        const bjit::Address constants = m_Entry->Constants;
        // A word of the constant file that points into it, as resolve does for Apt's data.
        const auto inConstants = [constants](bjit::Address word)
        {
            return word != 0 && word < constants ? constants + word : word;
        };
        std::vector<std::uint32_t> pool;
        const auto constant = [&](std::uint32_t index, const auto& self) -> std::optional<Value>
        {
            if (index >= *GPointer<const std::uint32_t>(constants + ConstantCount))
            {
                return std::nullopt;
            }
            const GPointer<const std::uint32_t> item(inConstants(*GPointer<const bjit::Address>(constants + ConstantItems)) + index * 8);
            const std::uint32_t type = item[0];
            const std::uint32_t value = item[1];
            switch (type)
            {
            case StringConstant:
                return Value::text(Value::Kind::Text, std::string(view(GPointer<const char>(inConstants(value)).get())));
            case IntegerConstant:
                return Value::number(static_cast<double>(static_cast<std::int32_t>(value)));
            case FloatConstant:
                return Value::number(static_cast<double>(std::bit_cast<float>(value)));
            case BooleanConstant:
                return Value::number(value != 0 ? 1.0 : 0.0);
            case UndefinedConstant:
            case NullConstant:
                return Value{};
            case PooledConstant:
                return value < pool.size() && pool[value] != index ? self(pool[value], self) : std::nullopt;
            default:
                return std::nullopt;
            }
        };

        bjit::Address at = resolve(action.Actions);
        if (at == 0)
        {
            return std::nullopt;
        }
        std::vector<Value> stack;
        std::vector<ClipCall> calls;
        const auto pop = [&stack]
        {
            Value top;
            if (!stack.empty())
            {
                top = std::move(stack.back());
                stack.pop_back();
            }
            return top;
        };
        const auto pushPooled = [&](std::uint32_t index)
        {
            std::optional<Value> value = index < pool.size() ? constant(pool[index], constant) : std::nullopt;
            if (value)
            {
                stack.push_back(std::move(*value));
            }
            return value.has_value();
        };
        const auto member = [](Value owner, std::string_view name) -> std::optional<Value>
        {
            if (owner.Type != Value::Kind::Clip)
            {
                return std::nullopt;
            }
            owner.Text = owner.Text.empty() ? std::string(name) : owner.Text + "." + std::string(name);
            return owner;
        };
        // A method of a clip: what the script does to it, where it is one of the timeline's.
        const auto call = [&](const Value& target, std::string_view method)
        {
            const Value count = pop();
            if (target.Type != Value::Kind::Clip || count.Type != Value::Kind::Number || count.Number < 0.0 || count.Number > MostArguments)
            {
                return false;
            }
            std::vector<Value> arguments;
            for (int index = 0; index < static_cast<int>(count.Number); ++index)
            {
                arguments.push_back(pop());
            }
            ClipCall made;
            made.Target = target.Text;
            if (sameName(method, "play") || sameName(method, "stop"))
            {
                made.Kind = sameName(method, "play") ? ClipCall::Method::Play : ClipCall::Method::Stop;
            }
            else if ((sameName(method, "gotoAndPlay") || sameName(method, "gotoAndStop")) && arguments.size() == 1)
            {
                made.Kind = ClipCall::Method::GoTo;
                made.Plays = sameName(method, "gotoAndPlay");
                if (arguments[0].Type == Value::Kind::Number && arguments[0].Number >= 1.0)
                {
                    made.Frame = static_cast<std::uint32_t>(arguments[0].Number) - 1;
                }
                else if (arguments[0].Type == Value::Kind::Text)
                {
                    made.Label = arguments[0].Text;
                }
                else
                {
                    return false;
                }
            }
            else
            {
                return false;
            }
            calls.push_back(std::move(made));
            return true;
        };

        for (std::uint32_t count = 0; count < MostOperations; ++count)
        {
            const std::uint8_t operation = *GPointer<const std::uint8_t>(at++);
            const bool byteOperand = operation == PushConstantByte || operation == PushValueOfVariable || operation == GetNamedMember || operation == CallNamedMethodPop || operation == PushByte;
            const bjit::Address operand = operation >= 0x80 && !byteOperand ? (at + 3) & ~bjit::Address(3) : at;
            switch (operation)
            {
            case End:
                return calls;
            case Play:
            case Stop:
                calls.push_back(own(operation == Play ? ClipCall::Method::Play : ClipCall::Method::Stop));
                break;
            case Pop:
                pop();
                break;
            case GetVariable: {
                Value name = pop();
                if (name.Type != Value::Kind::Text)
                {
                    return std::nullopt;
                }
                stack.push_back(Value::text(Value::Kind::Clip, std::move(name.Text)));
                break;
            }
            case GetMember: {
                const Value name = pop();
                std::optional<Value> found = name.Type == Value::Kind::Text ? member(pop(), name.Text) : std::nullopt;
                if (!found)
                {
                    return std::nullopt;
                }
                stack.push_back(std::move(*found));
                break;
            }
            case CallMethod:
            case CallMethodPop: {
                const Value method = pop();
                const Value target = pop();
                if (method.Type != Value::Kind::Text || !call(target, method.Text))
                {
                    return std::nullopt;
                }
                if (operation == CallMethod)
                {
                    stack.emplace_back();
                }
                break;
            }
            case PushTrue:
            case PushOne:
                stack.push_back(Value::number(1.0));
                break;
            case PushFalse:
            case PushZero:
                stack.push_back(Value::number(0.0));
                break;
            case PushNull:
            case PushUndefined:
                stack.emplace_back();
                break;
            case GotoFrame:
                calls.push_back(own(ClipCall::Method::GoTo));
                calls.back().Frame = *GPointer<const std::uint32_t>(operand);
                at = operand + 4;
                break;
            case GotoLabel:
                calls.push_back(own(ClipCall::Method::GoTo));
                calls.back().Label = text(*GPointer<const GPointer<const char>>(operand));
                at = operand + 4;
                break;
            case ConstantPool: {
                const std::uint32_t size = *GPointer<const std::uint32_t>(operand);
                const GPointer<const std::uint32_t> items(resolve(*GPointer<const bjit::Address>(operand + 4)));
                pool.assign(items.get(), items.get() + (items ? size : 0));
                at = operand + 8;
                break;
            }
            case PushData: {
                const std::uint32_t size = *GPointer<const std::uint32_t>(operand);
                const GPointer<const std::uint32_t> items(resolve(*GPointer<const bjit::Address>(operand + 4)));
                for (std::uint32_t index = 0; items && index < size; ++index)
                {
                    std::optional<Value> value = constant(items[index], constant);
                    if (!value)
                    {
                        return std::nullopt;
                    }
                    stack.push_back(std::move(*value));
                }
                at = operand + 8;
                break;
            }
            case PushString:
                stack.push_back(Value::text(Value::Kind::Text, std::string(text(*GPointer<const GPointer<const char>>(operand)))));
                at = operand + 4;
                break;
            case PushConstantByte:
            case PushConstantWord:
                if (!pushPooled(operation == PushConstantByte ? *GPointer<const std::uint8_t>(operand) : *GPointer<const std::uint16_t>(operand)))
                {
                    return std::nullopt;
                }
                at = operand + (operation == PushConstantByte ? 1 : 4);
                break;
            case PushValueOfVariable:
            case GetNamedMember:
            case CallNamedMethodPop: {
                const std::uint8_t index = *GPointer<const std::uint8_t>(operand);
                at = operand + 1;
                if (!pushPooled(index) || stack.back().Type != Value::Kind::Text)
                {
                    return std::nullopt;
                }
                const Value name = pop();
                if (operation == PushValueOfVariable)
                {
                    stack.push_back(Value::text(Value::Kind::Clip, name.Text));
                }
                else if (operation == GetNamedMember)
                {
                    std::optional<Value> found = member(pop(), name.Text);
                    if (!found)
                    {
                        return std::nullopt;
                    }
                    stack.push_back(std::move(*found));
                }
                else if (!call(pop(), name.Text))
                {
                    return std::nullopt;
                }
                break;
            }
            case PushFloat:
                stack.push_back(Value::number(*GPointer<const float>(operand)));
                at = operand + 4;
                break;
            case PushByte:
                stack.push_back(Value::number(static_cast<double>(*GPointer<const std::int8_t>(operand))));
                at = operand + 1;
                break;
            case PushShort:
                stack.push_back(Value::number(static_cast<double>(*GPointer<const std::int16_t>(operand))));
                at = operand + 4;
                break;
            case PushLong:
                stack.push_back(Value::number(static_cast<double>(*GPointer<const std::int32_t>(operand))));
                at = operand + 4;
                break;
            default:
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::string_view MovieData::text(GPointer<const char> text) const noexcept
    {
        const bjit::Address address = resolve(text.address());
        return address != 0 ? view(GPointer<const char>(address).get()) : std::string_view();
    }
}
