#include <foundry/apt/MovieData.hpp>

#include <foundry/black/FrontEnd.hpp>

#include <algorithm>
#include <bit>
#include <cstring>

namespace foundry::apt
{
    /// Resource naming rules and bounded reads of container strings.
    namespace
    {
        /// Number of digit positions in an encoded resource name.
        ///
        /// @note The game's resource names are coded 12 characters in base 40, each by its digit (0xC0C00): "_"
        ///       39, letters 13 on, digits 3 on, "/" 2, "-" 1.
        constexpr std::uint32_t CodeLength = 12;
        constexpr std::uint64_t CodeBase = 40;  ///< Radix of the game's resource keys.
        constexpr std::uint64_t FirstDigit = 3; ///< Base-40 digit assigned to the character zero.

        /// Reads a bounded name from guest storage.
        ///
        /// @param text Start of the name in the mapped container.
        /// @return A borrowed view of up to 256 bytes, empty for null.
        std::string_view View(const char* text) noexcept
        {
            return text ? std::string_view(text, strnlen(text, 256)) : std::string_view();
        }

        /// Extracts the movie name from an import such as "../FEAudio/FEAudio".
        ///
        /// @param file Path stored in the import record.
        /// @return The suffix after the last slash, borrowing @p file.
        std::string_view MovieOf(std::string_view file) noexcept
        {
            if (const std::size_t slash = file.rfind('/'); slash != std::string_view::npos)
            {
                file.remove_prefix(slash + 1);
            }
            return file;
        }
    }

    std::uint64_t GeometryKey(std::uint32_t index) noexcept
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

    std::optional<MovieData> MovieData::Find(std::string_view name) noexcept
    {
        if (const std::size_t slash = name.find_last_of("/\\"); slash != std::string_view::npos)
        {
            name.remove_prefix(slash + 1);
        }
        // The front end's table of the PS2's movies and the Xbox's in their place (0x2AC274).
        if (SameName(name, "CorePS2"))
        {
            name = "CoreXbox";
        }
        else if (SameName(name, "CommonPS2"))
        {
            name = "CommonXbox";
        }
        const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
        if (!frontEnd)
        {
            return std::nullopt;
        }
        for (const GPointer<const black::Container> container : frontEnd->Containers)
        {
            if (!container || container->Magic != black::Container::Signature || !container->Entries)
            {
                continue;
            }
            for (std::uint32_t index = 0; index < container->Count; ++index)
            {
                const GPointer<const black::ContainerEntry> entry = container->Entries[index];
                if (!entry || !entry->Movie || !SameName(View(entry->Name.Get()), name))
                {
                    continue;
                }
                const black::ContainerEntry::Data& data = *entry->Movie;
                if (!data.AptData || !data.Constants)
                {
                    return std::nullopt;
                }
                const GPointer<const MovieCharacter> movie = (data.AptData + data.Constants->Movie).As<const MovieCharacter>();
                if (movie->Header.Type != CharacterType::Movie)
                {
                    return std::nullopt;
                }
                return MovieData(data, movie);
            }
        }
        return std::nullopt;
    }

    GPointer<const CharacterHeader> MovieData::Character(std::uint32_t index) const noexcept
    {
        const bjit::guest::Address characters = Resolve(movie->Characters.GetAddress());
        if (characters == 0 || index >= movie->CharacterCount)
        {
            return nullptr;
        }
        return GPointer<const CharacterHeader>(Resolve(GPointer<const bjit::guest::Address>(characters)[index]));
    }

    MovieData::Timeline MovieData::GetTimeline(GPointer<const CharacterHeader> character) const noexcept
    {
        if (!character)
        {
            return {};
        }
        if (character->Type == CharacterType::Sprite)
        {
            const SpriteCharacter& sprite = *GPointer<const SpriteCharacter>(character.GetAddress());
            return { sprite.FrameCount, Resolve(sprite.Frames.GetAddress()) };
        }
        if (character->Type == CharacterType::Movie)
        {
            const MovieCharacter& clip = *GPointer<const MovieCharacter>(character.GetAddress());
            return { clip.FrameCount, Resolve(clip.Frames.GetAddress()) };
        }
        return {};
    }

    GPointer<const Geometry> MovieData::GetGeometry(std::uint32_t index, const ShapeCharacter& shape) const noexcept
    {
        if (shape.Shape >= entry->AptData.GetAddress())
        {
            return GPointer<const Geometry>(shape.Shape);
        }
        return entry->Geometries ? entry->Geometries->Find(GeometryKey(index)).As<const Geometry>() : nullptr;
    }

    MovieData::Texturing MovieData::GetTexturing(const TexturedTriangles& mesh) const noexcept
    {
        if (mesh.Texture != 0)
        {
            return { mesh.Texture, mesh.Mapping };
        }
        // Not loaded by Apt: from the image's space to its rectangle of its page.
        const GPointer<const Image> image = entry->Images ? entry->Images->Find(mesh.Image).As<const Image>() : nullptr;
        if (!image || image->Page >= entry->PageCount || !entry->Pages)
        {
            return {};
        }
        const Matrix& own = mesh.Mapping;
        return { entry->Pages[image->Page].GetAddress(), { image->Width * own.A, image->Height * own.B, image->Width * own.C, image->Height * own.D, image->U + image->Width * own.X, image->V + image->Height * own.Y } };
    }

    std::optional<MovieData::Imported> MovieData::GetImported(std::uint32_t character) const noexcept
    {
        const bjit::guest::Address imports = Resolve(movie->Imports.GetAddress());
        for (std::uint32_t index = 0; imports != 0 && index < movie->ImportCount; ++index)
        {
            const GPointer<const Import> entries(imports);
            const Import& imported = entries[index];
            if (imported.Character != character)
            {
                continue;
            }
            return Imported{ .Movie = MovieOf(Text(imported.File)), .Name = Text(imported.Name) };
        }
        return std::nullopt;
    }

    std::vector<std::string_view> MovieData::GetImportedMovies() const
    {
        std::vector<std::string_view> movies;
        const bjit::guest::Address imports = Resolve(movie->Imports.GetAddress());
        for (std::uint32_t index = 0; imports != 0 && index < movie->ImportCount; ++index)
        {
            const std::string_view movieName = MovieOf(Text(GPointer<const Import>(imports)[index].File));
            if (!movieName.empty() && std::ranges::find(movies, movieName) == movies.end())
            {
                movies.push_back(movieName);
            }
        }
        return movies;
    }

    std::optional<std::uint32_t> MovieData::Exported(std::string_view name) const noexcept
    {
        const bjit::guest::Address exports = Resolve(movie->Exports.GetAddress());
        for (std::uint32_t index = 0; exports != 0 && index < movie->ExportCount; ++index)
        {
            const GPointer<const Export> entries(exports);
            const Export& record = entries[index];
            if (SameName(Text(record.Name), name))
            {
                return record.Character;
            }
        }
        return std::nullopt;
    }

    std::vector<Export> MovieData::GetExports() const
    {
        std::vector<Export> made;
        const bjit::guest::Address exports = Resolve(movie->Exports.GetAddress());
        for (std::uint32_t index = 0; exports != 0 && index < movie->ExportCount; ++index)
        {
            const GPointer<const Export> entries(exports);
            const Export& record = entries[index];
            made.push_back({ .Name = Pointer(record.Name), .Character = record.Character });
        }
        return made;
    }

    std::optional<std::vector<MovieData::ClipCall>> MovieData::ClipScript(const FrameAction& action) const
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

        // The operand of an action that lists words, as the constant pool's and pushed data's:
        // their count, then the word of the list.
        struct WordList
        {
            std::uint32_t Count;
            bjit::guest::Address Items;
        };

        static_assert(sizeof(WordList) == 8);

        // Longer is not a timeline's script.
        constexpr std::uint32_t MostOperations = 64;
        constexpr std::uint32_t MostArguments = 4;

        // A clip's path, a name or a number, as the script pushes them.
        struct ScriptValue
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

            static ScriptValue MakeNumber(double number)
            {
                ScriptValue made;
                made.Type = Kind::Number;
                made.Number = number;
                return made;
            }

            static ScriptValue MakeText(Kind type, std::string text)
            {
                ScriptValue made;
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

        const GPointer<const ConstantFile> constants = entry->Constants;
        // A word of the constant file that points into it, as resolve does for Apt's data.
        const auto inConstants = [base = constants.GetAddress()](bjit::guest::Address word)
        {
            return word != 0 && word < base ? base + word : word;
        };
        std::vector<std::uint32_t> pool;
        const auto constant = [&](std::uint32_t index, const auto& self) -> std::optional<ScriptValue>
        {
            if (index >= constants->Count)
            {
                return std::nullopt;
            }
            const ConstantFile::Item item = GPointer<const ConstantFile::Item>(inConstants(constants->Items))[index];
            const std::uint32_t value = item.Value;
            switch (item.Type)
            {
            case StringConstant:
                return ScriptValue::MakeText(ScriptValue::Kind::Text, std::string(View(GPointer<const char>(inConstants(value)).Get())));
            case IntegerConstant:
                return ScriptValue::MakeNumber(static_cast<double>(static_cast<std::int32_t>(value)));
            case FloatConstant:
                return ScriptValue::MakeNumber(static_cast<double>(std::bit_cast<float>(value)));
            case BooleanConstant:
                return ScriptValue::MakeNumber(value != 0 ? 1.0 : 0.0);
            case UndefinedConstant:
            case NullConstant:
                return ScriptValue{};
            case PooledConstant:
                return value < pool.size() && pool[value] != index ? self(pool[value], self) : std::nullopt;
            default:
                return std::nullopt;
            }
        };

        bjit::guest::Address at = Resolve(action.Actions);
        if (at == 0)
        {
            return std::nullopt;
        }
        std::vector<ScriptValue> stack;
        std::vector<ClipCall> calls;
        const auto pop = [&stack]
        {
            ScriptValue top;
            if (!stack.empty())
            {
                top = std::move(stack.back());
                stack.pop_back();
            }
            return top;
        };
        const auto pushPooled = [&](std::uint32_t index)
        {
            std::optional<ScriptValue> value = index < pool.size() ? constant(pool[index], constant) : std::nullopt;
            if (value)
            {
                stack.push_back(std::move(*value));
            }
            return value.has_value();
        };
        const auto member = [](ScriptValue owner, std::string_view name) -> std::optional<ScriptValue>
        {
            if (owner.Type != ScriptValue::Kind::Clip)
            {
                return std::nullopt;
            }
            owner.Text = owner.Text.empty() ? std::string(name) : owner.Text + "." + std::string(name);
            return owner;
        };
        // A method of a clip: what the script does to it, where it is one of the timeline's.
        const auto call = [&](const ScriptValue& target, std::string_view method)
        {
            const ScriptValue count = pop();
            if (target.Type != ScriptValue::Kind::Clip || count.Type != ScriptValue::Kind::Number || count.Number < 0.0 || count.Number > MostArguments)
            {
                return false;
            }
            std::vector<ScriptValue> arguments;
            for (int index = 0; index < static_cast<int>(count.Number); ++index)
            {
                arguments.push_back(pop());
            }
            ClipCall made;
            made.Target = target.Text;
            if (SameName(method, "play") || SameName(method, "stop"))
            {
                made.Kind = SameName(method, "play") ? ClipCall::Method::Play : ClipCall::Method::Stop;
            }
            else if ((SameName(method, "gotoAndPlay") || SameName(method, "gotoAndStop")) && arguments.size() == 1)
            {
                made.Kind = ClipCall::Method::GoTo;
                made.Plays = SameName(method, "gotoAndPlay");
                if (arguments[0].Type == ScriptValue::Kind::Number && arguments[0].Number >= 1.0)
                {
                    made.Frame = static_cast<std::uint32_t>(arguments[0].Number) - 1;
                }
                else if (arguments[0].Type == ScriptValue::Kind::Text)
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
            const bjit::guest::Address operand = operation >= 0x80 && !byteOperand ? (at + 3) & ~bjit::guest::Address(3) : at;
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
                ScriptValue name = pop();
                if (name.Type != ScriptValue::Kind::Text)
                {
                    return std::nullopt;
                }
                stack.push_back(ScriptValue::MakeText(ScriptValue::Kind::Clip, std::move(name.Text)));
                break;
            }
            case GetMember: {
                const ScriptValue name = pop();
                std::optional<ScriptValue> found = name.Type == ScriptValue::Kind::Text ? member(pop(), name.Text) : std::nullopt;
                if (!found)
                {
                    return std::nullopt;
                }
                stack.push_back(std::move(*found));
                break;
            }
            case CallMethod:
            case CallMethodPop: {
                const ScriptValue method = pop();
                const ScriptValue target = pop();
                if (method.Type != ScriptValue::Kind::Text || !call(target, method.Text))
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
                stack.push_back(ScriptValue::MakeNumber(1.0));
                break;
            case PushFalse:
            case PushZero:
                stack.push_back(ScriptValue::MakeNumber(0.0));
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
                calls.back().Label = Text(*GPointer<const GPointer<const char>>(operand));
                at = operand + 4;
                break;
            case ConstantPool: {
                const WordList& list = *GPointer<const WordList>(operand);
                const GPointer<const std::uint32_t> items(Resolve(list.Items));
                pool.assign(items.Get(), items.Get() + (items ? list.Count : 0));
                at = operand + sizeof(WordList);
                break;
            }
            case PushData: {
                const WordList& list = *GPointer<const WordList>(operand);
                const GPointer<const std::uint32_t> items(Resolve(list.Items));
                for (std::uint32_t index = 0; items && index < list.Count; ++index)
                {
                    std::optional<ScriptValue> value = constant(items[index], constant);
                    if (!value)
                    {
                        return std::nullopt;
                    }
                    stack.push_back(std::move(*value));
                }
                at = operand + sizeof(WordList);
                break;
            }
            case PushString:
                stack.push_back(ScriptValue::MakeText(ScriptValue::Kind::Text, std::string(Text(*GPointer<const GPointer<const char>>(operand)))));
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
                if (!pushPooled(index) || stack.back().Type != ScriptValue::Kind::Text)
                {
                    return std::nullopt;
                }
                const ScriptValue name = pop();
                if (operation == PushValueOfVariable)
                {
                    stack.push_back(ScriptValue::MakeText(ScriptValue::Kind::Clip, name.Text));
                }
                else if (operation == GetNamedMember)
                {
                    std::optional<ScriptValue> found = member(pop(), name.Text);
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
                stack.push_back(ScriptValue::MakeNumber(*GPointer<const float>(operand)));
                at = operand + 4;
                break;
            case PushByte:
                stack.push_back(ScriptValue::MakeNumber(static_cast<double>(*GPointer<const std::int8_t>(operand))));
                at = operand + 1;
                break;
            case PushShort:
                stack.push_back(ScriptValue::MakeNumber(static_cast<double>(*GPointer<const std::int16_t>(operand))));
                at = operand + 4;
                break;
            case PushLong:
                stack.push_back(ScriptValue::MakeNumber(static_cast<double>(*GPointer<const std::int32_t>(operand))));
                at = operand + 4;
                break;
            default:
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::string_view MovieData::Text(GPointer<const char> text) const noexcept
    {
        const bjit::guest::Address address = Resolve(text.GetAddress());
        return address != 0 ? View(GPointer<const char>(address).Get()) : std::string_view();
    }
}
