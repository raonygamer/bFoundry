#include <foundry/GAllocation.hpp>
#include <foundry/assets/detail/ArchivePlan.hpp>
#include <foundry/assets/detail/FileView.hpp>
#include <foundry/black/PickupModel.hpp>

#include <bjit/guest/Machine.hpp>
#include <runner/tests/Suite.hpp>

#include <array>
#include <cstring>

/// Independent model records. No original geometry or image data is needed.
namespace
{
    using namespace black;
    using foundry::assets::ArchivePlan;
    using foundry::assets::FileView;
    using runner::tests::Suite;
    using Bytes = std::array<std::byte, 2048>;

    constexpr std::size_t Textures = 128;      ///< Two images with the same first twelve characters.
    constexpr std::size_t Models = 896;        ///< Two single-material models.
    constexpr std::size_t Body = Models + 128; ///< First model in the archive.
    constexpr std::size_t Material = 0x100;    ///< Relative material offset inside each model.
    constexpr std::size_t Names = 0x120;       ///< Relative offset to the table of texture names.

    /// @tparam T Disc layout.
    /// @param target Synthetic file.
    /// @param at Target offset.
    /// @param record Raw object.
    template <typename T>
    void Put(Bytes& target, std::size_t at, const T& record)
    {
        std::memcpy(target.data() + at, &record, sizeof(record));
    }

    /// @return Two models with texture ordinals deliberately unrelated to their dictionary keys.
    Bytes Fixture()
    {
        Bytes bytes = {};
        const ModelDictionary table = { {}, 2, GPointer<ModelEntry>(16) };
        Put(bytes, Textures, table);
        Put(bytes, Models, table);
        for (std::uint32_t i = 0; i < 2; ++i)
        {
            const auto imageBase = 128 + 256 * i;
            const ModelEntry image = { { 17 + i, 0 }, GPointer<void>(imageBase), 0 };
            const auto modelBase = 128 + 512 * i;
            const ModelEntry model = { { 30 + i, 0 }, GPointer<void>(modelBase), 0 };
            Put(bytes, Textures + 16 + i * sizeof(ModelEntry), image);
            Put(bytes, Models + 16 + i * sizeof(ModelEntry), model);
            PickupTexture texture = {};
            texture.Header = { 0x40001, 128, 0, 0x7710E29, 0 };
            std::memcpy(texture.Name.data(), i ? "same_prefix_gray" : "same_prefix_blue", 17);
            Put(bytes, Textures + image.Object.GetAddress(), texture);
            const auto start = Models + model.Object.GetAddress();
            PickupModel shape = {};
            shape.Count = 1;
            shape.Meshes = GPointer<const PickupMesh>(0x80);
            shape.Runs = GPointer<const ModelRun>(0xC0);
            shape.Materials = GPointer<const PickupMaterial>(Material);
            shape.MaterialBytes = i ? 8 : 28;
            shape.TextureCount = 1;
            shape.TextureNames = GPointer<const GPointer<const char>>(Names);
            Put(bytes, start, shape);
            PickupMesh mesh = {};
            mesh.Count = 1;
            mesh.Draws = GPointer<const PickupStrip>(0xB0);
            mesh.Data = 0x100;
            Put(bytes, start + shape.Meshes.GetAddress(), mesh);
            PickupStrip strip = {};
            strip.Primitive = 6;
            strip.Count = 3;
            strip.Indices = GPointer<const std::uint16_t>(0x90);
            Put(bytes, start + 0x130, strip);
            PickupMaterial run = {};
            run.Type = i ? 2 : 5;
            run.Diffuse = decltype(run.Diffuse)(1);
            Put(bytes, start + Material, run);
            Put(bytes, start + Names, 0x160u);
            std::memcpy(bytes.data() + start + 0x160, i ? "SAME_PREFIX_BLUE" : "SAME_PREFIX_GRAY", 17);
        }
        return bytes;
    }

    /// Keep the model's full named image, with one copy of each duplicate request.
    void Selected()
    {
        const auto file = Fixture();
        ArchivePlan plan;
        constexpr std::array<std::uint64_t, 2> Keys = { 30, 30 };
        RUNNER_CHECK(ArchivePlan::Contains(file, Models, 30));
        RUNNER_CHECK(!ArchivePlan::Contains(file, Models, 32));
        RUNNER_CHECK(plan.Prepare(file, Textures, Models, Keys));
        if (!plan.GetSize())
            return;
        RUNNER_CHECK(plan.GetModels().size() == 1 && plan.GetTextures().size() == 1);
        RUNNER_CHECK(plan.GetTextures().front().Entry.ID() == 18);
        RUNNER_CHECK(plan.GetTextures().front().Name == "same_prefix_gray");
        RUNNER_CHECK(plan.GetSize() < file.size());
        bjit::guest::Machine machine;
        foundry::GAllocation storage;
        RUNNER_CHECK(storage.ReservePhysical(machine, plan.GetSize()));
        if (!storage)
            return;
        const auto& bundle = plan.Copy(GPointer<std::byte>(storage.GetAddress()));
        RUNNER_CHECK(bundle.Textures->Count == 1 && bundle.Geometry->Count == 1);
        RUNNER_CHECK(bundle.Textures->Entries[0].Object.GetAddress() == storage.GetAddress() + plan.GetTextures().front().Destination);
        RUNNER_CHECK((plan.GetModels().front().Destination & 127u) == 0);
        const GPointer<std::byte> base(storage.GetAddress());
        const auto diffuse = (base + plan.GetModels().front().Destination + Material + 4).As<std::uint32_t>();
        RUNNER_CHECK(!plan.Bound(base));
        *diffuse = bundle.Textures->Entries[0].Object.GetAddress();
        RUNNER_CHECK(plan.Bound(base));
        *diffuse += 128;
        RUNNER_CHECK(!plan.Bound(base));
        RUNNER_CHECK(plan.Prepare(file, Textures, Models, {}));
        RUNNER_CHECK(plan.GetModels().size() == 2 && plan.GetTextures().size() == 2);
    }

    /// Invalid links may never reach the title's relocation routines.
    void Invalid()
    {
        auto file = Fixture();
        ArchivePlan plan;
        constexpr std::array<std::uint64_t, 2> Missing = { 30, 32 };
        RUNNER_CHECK(!plan.Prepare(file, Textures, Models, Missing));
        RUNNER_CHECK(!plan.Prepare(file, Textures, Textures, {}));
        RUNNER_CHECK(!plan.Prepare(file, UINT32_MAX, Models, {}));
        const auto corrupt = [&](std::size_t offset, std::uint32_t value)
        {
            auto changed = file;
            Put(changed, offset, value);
            RUNNER_CHECK(!plan.Prepare(changed, Textures, Models, {}));
            RUNNER_CHECK(!plan.GetSize());
        };
        corrupt(Models + 8, UINT32_MAX);
        corrupt(Models + 24, 0);
        corrupt(Body + Names, UINT32_MAX);
        corrupt(Body + 0x160, 1);
        corrupt(Body + 0xC0, 0xFFFF);
        corrupt(Body + Material, 0x7F);
        corrupt(Body + Material + 4, 2);
        corrupt(Body + 0x130 + offsetof(PickupStrip, Count), UINT32_MAX);
        corrupt(Body + offsetof(PickupModel, LinkCount), UINT32_MAX);
        corrupt(Textures + 384 + 4, 0);
        const FileView view(file);
        RUNNER_CHECK(!view.Has<ModelEntry>(SIZE_MAX, 1));
        RUNNER_CHECK(!view.Has<ModelEntry>(0, SIZE_MAX));
        RUNNER_CHECK(view.Name(file.size(), 4).empty());
    }

    const Suite Selection(BRUNNER_TEST_NAME, "archive-selection", Selected); ///< Required model and texture pairs.
    const Suite Rejection(BRUNNER_TEST_NAME, "archive-validation", Invalid); ///< Invalid links and ranges.
}
