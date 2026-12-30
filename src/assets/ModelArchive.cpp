#include <foundry/assets/ModelArchive.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/assets/detail/ArchivePlan.hpp>
#include <foundry/black/PickupModel.hpp>

#include <bjit/guest/Memory.hpp>

#include <cstring>
#include <utility>

namespace foundry::assets
{
    /// BLACK normally accepts only the loading arena and the shared level.
    /// Private copies deliberately occupy neither. Route just the synchronous
    /// material calls from this thread through the source dictionary.
    namespace
    {
        using namespace black;

        /// Nested relocations restore the previous dictionary on return.
        struct Binding
        {
            /// @param bundle Guest objects copied by the plan.
            /// @param selected Validated, full names in matching dictionary order.
            Binding(ModelBundle& bundle, std::span<const ArchiveRecord> selected) noexcept :
                Textures(*bundle.Textures),
                Images(selected),
                Previous(std::exchange(Current, this))
            {
            }

            /// Restores ordinary texture selection on every exit.
            ~Binding()
            {
                Current = Previous;
            }

            /// @param name Texture name from the selected model.
            /// @return A resource from this archive only.
            GPointer<const PickupTexture> Find(GPointer<const char> name)
            {
                if (name)
                {
                    const std::string_view wanted(name.Get(), strnlen(name.Get(), sizeof(PickupTexture::Name)));
                    for (std::size_t i = 0; i < Images.size(); ++i)
                    {
                        if (ArchivePlan::Equal(Images[i].Name, wanted))
                            return Textures.Entries[i].Object.As<const PickupTexture>();
                    }
                }
                Complete = false;
                return nullptr;
            }

            const ModelDictionary& Textures;                       ///< Native textures after relocation.
            std::span<const ArchiveRecord> Images;                 ///< Original names in dictionary order.
            Binding* Previous;                                     ///< Outer operation, usually null.
            bool Complete = true;                                  ///< False on any missing binding.
            static inline thread_local Binding* Current = nullptr; ///< Present only for the native material pass.
        };
    }

    bool ModelArchive::Install(HookGroup& hooks)
    {
        if (!Resources::FindTexture || !PickupTexture::Relocate || !ModelDictionary::RelocateModels)
            return false;
        hooks.HookFunction(Resources::FindTexture, [](auto& original, GPointer<Resources> resources, GPointer<const char> name)
        {
            if (auto* current = Binding::Current)
                return current->Find(name);
            return original(resources, name);
        }, bjit::guest::BindingTraits());
        return true;
    }

    bool ModelArchive::Load(std::span<const std::byte> file, std::uint32_t textures, std::uint32_t geometry, std::span<const std::uint64_t> keys)
    {
        ArchivePlan plan;
        return !pages && plan.Prepare(file, textures, geometry, keys) && Load(plan);
    }

    bool ModelArchive::Load(const ArchivePlan& plan)
    {
        if (pages || !plan.GetSize() || !Resources::FindTexture || !PickupTexture::Relocate || !ModelDictionary::RelocateModels)
            return false;
        GAllocation block;
        if (!block.ReservePhysical(*GetRunner().Machine, plan.GetSize()))
            return false;
        auto& bundle = plan.Copy(GPointer<std::byte>(block.GetAddress()));
        for (std::uint32_t i = 0; i < bundle.Textures->Count; ++i)
            PickupTexture::Relocate(bundle.Textures->Entries[i].Object.As<PickupTexture>());
        Binding binding(bundle, plan.GetTextures());
        ModelDictionary::RelocateModels(bundle.Geometry);
        if (!binding.Complete || !plan.Bound(GPointer<const std::byte>(block.GetAddress())))
            return false;
        // Host copies include texels and vertices far beyond the headers touched
        // by native fixups. Invalidate cached resources at recycled addresses.
        bjit::guest::WriteMarks::Note(block.GetAddress(), plan.GetSize());
        pages = std::move(block);
        return true;
    }

    GPointer<ModelDictionary> ModelArchive::GetTextures() const noexcept
    {
        return pages ? GPointer<ModelBundle>(pages.GetAddress())->Textures : nullptr;
    }

    GPointer<ModelDictionary> ModelArchive::GetGeometry() const noexcept
    {
        return pages ? GPointer<ModelBundle>(pages.GetAddress())->Geometry : nullptr;
    }

    GPointer<void> ModelArchive::Find(std::uint64_t key) const noexcept
    {
        if (const auto dictionary = GetGeometry())
            for (std::uint32_t i = 0; i < dictionary->Count; ++i)
                if (dictionary->Entries[i].ID() == key)
                    return dictionary->Entries[i].Object;
        return nullptr;
    }
}
