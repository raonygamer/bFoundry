#include <foundry/black/UnitFile.hpp>
#include <foundry/debug/FlatUnit.hpp>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace
{
    using std::filesystem::path;

    /// @param file Extracted unit or stage.
    /// @return Bytes of one title file, bounded by the console's addressable physical memory.
    std::vector<std::byte> Load(const path& file)
    {
        const auto length = std::filesystem::file_size(file);
        if (length < sizeof(black::StageFile) || length > 64 * 1024 * 1024)
            throw std::runtime_error("invalid unit size");
        std::vector<std::byte> data(static_cast<std::size_t>(length));
        std::ifstream input(file, std::ios::binary);
        if (!input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size())))
            throw std::runtime_error("cannot read unit");
        return data;
    }

    /// @tparam T Serialized header.
    /// @param data Input buffer.
    /// @param offset Header location.
    /// @return A copy, independent of buffer alignment.
    template <typename T>
    T Read(std::span<const std::byte> data, std::size_t offset = 0)
    {
        if (offset > data.size() || sizeof(T) > data.size() - offset)
            throw std::runtime_error("truncated record");
        T record = {};
        std::memcpy(&record, data.data() + offset, sizeof(T));
        return record;
    }

    /// @param bytes Serialized input.
    void Inspect(std::span<const std::byte> bytes)
    {
        const auto version = Read<std::uint32_t>(bytes);
        if (version == 24)
        {
            const auto unit = Read<black::UnitFile>(bytes);
            const auto tree = Read<black::UnitCollision>(bytes, unit.Collision);
            if (unit.Props + unit.PropCount * sizeof(black::PropPlacement) > bytes.size())
                throw std::runtime_error("truncated prop table");
            std::cout << "unit v" << version << " sectors " << unit.SectorCount << " props " << unit.PropCount << " emitters " << static_cast<unsigned>(unit.EmitterCount) << " collision leaves " << tree.LeafCount << '\n';
        }
        else if (version == 3)
        {
            const auto stage = Read<black::StageFile>(bytes);
            const auto script = Read<black::StageScript>(bytes, stage.Script);
            const auto records = static_cast<std::size_t>(stage.Script) + script.Records;
            if (records + script.Count * sizeof(black::ScriptRecord) > bytes.size())
                throw std::runtime_error("truncated script table");
            std::cout << "stage v" << version << " records " << script.Count << " character templates " << script.Spawns << " spawn";
            for (const auto value : script.Placement)
                std::cout << ' ' << value;
            std::cout << '\n';
        }
        else
            throw std::runtime_error("unsupported unit version");
    }

    /// @param file Destination in the newly created directory.
    /// @param data Rebuilt unit.
    void Write(const path& file, std::span<const std::byte> data)
    {
        std::ofstream stream;
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream.open(file, std::ios::binary | std::ios::noreplace);
        stream.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        stream.close();
    }

    /// @param source Extracted level directory.
    /// @param destination New directory for the generated pair.
    void Build(const path& source, const path& destination)
    {
        using foundry::debug::FlatUnit;
        constexpr auto Unit = "Unit_01.bin";
        constexpr auto Stage = "stg_0001/StUnit01.bin";
        auto geometry = Load(source / Unit);
        auto script = Load(source / Stage);
        if (!FlatUnit::Geometry(geometry) || !FlatUnit::Script(script))
            throw std::runtime_error("expected unmodified level 00, unit 01 and stage 0001");
        if (!std::filesystem::create_directory(destination) || !std::filesystem::create_directory(destination / "stg_0001"))
            throw std::runtime_error("choose a new output directory");
        Write(destination / Unit, geometry);
        Write(destination / Stage, script);
        Inspect(geometry);
        Inspect(script);
    }
}

/// @param argc Argument count.
/// @param argv Operation and file or directory names.
/// @return Zero on success.
int main(int argc, char** argv)
{
    try
    {
        if (argc == 3 && std::string_view(argv[1]) == "inspect")
            Inspect(Load(argv[2]));
        else if (argc == 4 && std::string_view(argv[1]) == "flat")
            Build(argv[2], argv[3]);
        else
        {
            std::cerr << "usage: bUnit inspect FILE | bUnit flat LEVEL_00 NEW_DIRECTORY\n";
            return 2;
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "unit: " << error.what() << '\n';
        return 1;
    }
}
