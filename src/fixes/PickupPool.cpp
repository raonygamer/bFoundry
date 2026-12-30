#include <foundry/fixes/PickupPool.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/fixes/detail/PickupPages.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <utility>

namespace foundry::fixes
{
    /// Native pickup loops with a page boundary before the fallback or the following operation.
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::Pickup;
        /// Native owner shared by the original and extra pages.
        using Manager = black::PickupManager;

        /// The inline page has no free slot. EDI is its base. ESI is still zero for a failed allocation.
        constexpr game::CodeSite Full = { 0x001CE3BA, "53 55 32 DB 8D 8F 53 01 00 00 F6 41 FF 01 75 17 0F BE" };
        /// The native success path marks slot CL occupied and returns its address.
        constexpr game::CodeSite Claim = { 0x001CE451, "0F B6 C1 C6 84 38 04 58 00 00 01 69 C0 60 01 00 00 03" };
        /// All seven placement callers check for null before touching the result.
        constexpr game::CodeSite Refuse = { 0x001CE44B, "5F 8B C6 5E 59 C3 0F B6 C1 C6 84 38 04 58 00 00 01" };
        /// After the test for a persistent scripted item, the removal loop searches ECX for ESI.
        constexpr game::CodeSite Removing = { 0x001BEDA4, "32 C0 EB 08 8D A4 24 00 00 00 00 90 0F BE D0 69" };

        /// BLACK sizes its assembly in EDI. Skip the boot arena alignment write and allocation for new pages.
        constexpr game::CodeSite Body = { 0x001CAD1D, "89 4A 14 E8 ? ? ? ? 53 89 44 24 0C 8D 44 24" };
        /// Pass EAX to the regular assembly constructor.
        constexpr game::CodeSite BuildBody = { 0x001CAD25, "53 89 44 24 0C 8D 44 24 0C 33 C9 6A 01 50 89 4C" };
        /// The second boot allocation at the end of the same routine is for a collision shape.
        constexpr game::CodeSite Shape = { 0x001CAD66, "89 4A 14 E8 ? ? ? ? 89 44 24 08 8D 44 24 08" };
        /// Pass EAX to the regular shape constructor.
        constexpr game::CodeSite BuildShape = { 0x001CAD6E, "89 44 24 08 8D 44 24 08 33 C9 6A 04 50 89 4C 24" };

        /// The script dispatcher starts with EDI at the first item.
        constexpr game::CodeSite Dispatch = { 0x001B8CCF, "8D 87 04 58 00 00 89 44 24 14 C7 44 24 10 00 00 00 00" };
        /// EDI immediately follows the final item.
        constexpr game::CodeSite Dispatched = { 0x001B8D3B, "5F 5B 5E 5D 83 C4 0C C2 0C 00 CC CC CC CC" };
        /// Resolve a target key against four pickups at a time.
        constexpr game::CodeSite Link = { 0x001BFDBF, "8D 88 05 58 00 00 05 68 01 00 00 C7 44 24 08 10 00 00" };
        /// ECX has passed the occupancy bytes and is one beyond the first byte of Catalog.
        constexpr game::CodeSite Linked = { 0x001BFEE1, "8B 44 24 14 8B 3D ? ? ? ? 56 50 55 E8 ? ? ? ?" };
        /// Dormant mission items enter the spatial tree when the player approaches.
        constexpr game::CodeSite Proximity = { 0x001EAF7B, "8D B0 52 01 00 00 C7 44 24 1C 40 00 00 00 8D A4 24 00" };
        /// ESI advanced past the final flags byte. The following nearest-item search runs once.
        constexpr game::CodeSite Searched = { 0x001EB01A, "0F 28 05 ? ? ? ? 0F 58 D0 0F 29 54 24 30 F3 0F 10" };

        /// Storage owned by the installed mission handlers.
        struct Mission
        {
            /// Withdraws the API view before the last page is freed.
            ~Mission();

            PickupPages Pages;                     ///< Stable pages of the current mission.
            PickupPages::Page* Building = nullptr; ///< Page being initialized by the title.
            std::size_t Ready = 0;                 ///< Number of resource requests satisfied on that page.
        };

        Mission* Current = nullptr; ///< Borrowed by the title thread only.

        Mission::~Mission()
        {
            if (Current == this)
                Current = nullptr;
        }

        /// @param page Newly committed storage, including the vtables the boot allocator normally assigns.
        /// @return Whether every constructor received its two dependent buffers.
        bool Construct(PickupPages::Page& page)
        {
            /// Never leave the constructor redirect active if title execution stops inside the call.
            struct Scope
            {
                /// Withdraw the unpublished page even if the title call unwinds.
                ~Scope()
                {
                    Current->Building = nullptr;
                }
            } scope;

            Current->Building = &page;
            Current->Ready = 0;
            Manager::Initialize(GPointer<Manager>::Of(&page.Slots));
            return Current->Ready == 2 * PickupPages::Width;
        }

        /// @param context The native pickup constructor with ESI pointing into the unpublished page.
        /// @param body Whether the request is for the assembly or the shape.
        void Provide(InstructionContext& context, bool body)
        {
            auto* page = Current->Building;
            if (!page)
                return;
            const GPointer<Pickup> item(context.GetRegister(Register::ESI));
            const auto index = PickupPages::Locate(page->Slots, *item);
            if (!index)
                return;
            auto& buffers = page->Instances[*index];
            const std::span buffer = body ? std::span<std::byte>(buffers.Body) : std::span<std::byte>(buffers.Shape);
            const auto size = context.GetRegister(Register::EDI);
            const bool fits = size && size <= buffer.size();
            context.GetRegister(Register::EAX) = fits ? GPointer<std::byte>::Of(buffer.data()).GetAddress() : 0;
            Current->Ready += fits;
            context.ContinueAt(body ? BuildBody.Address : BuildShape.Address);
        }

        /// @return A free slot after the inline page or no value under memory pressure.
        std::optional<std::size_t> Additional()
        {
            if (!Current || Current->Building)
                return {};
            try
            {
                return Current->Pages.Prepare(*GetRunner().Machine, Construct);
            }
            catch (const std::bad_alloc&)
            {
                return {};
            }
        }

        /// @param context State after the original page scan.
        void Expand(InstructionContext& context)
        {
            const GPointer<Manager> manager(context.GetRegister(Register::EDI));
            if (!manager || !Current->Pages.Owns(*manager))
                return;
            if (const auto index = Additional())
            {
                auto& page = Current->Pages.Get(*index / PickupPages::Width - 1);
                context.GetRegister(Register::EDI) = GPointer<Manager>::Of(&page).GetAddress();
                context.GetRegister(Register::ECX) = *index % PickupPages::Width;
                context.ContinueAt(Claim.Address);
            }
            else
                context.ContinueAt(Refuse.Address);
        }

        /// @param context State inside the title, after the other hooks have seen the original manager.
        void Remove(InstructionContext& context)
        {
            auto& pages = Current->Pages;
            if (!pages.Count())
                return;
            const GPointer<Manager> manager(context.GetRegister(Register::ECX));
            const GPointer<Pickup> item(context.GetRegister(Register::ESI));
            if (manager && item && pages.Owns(*manager))
                if (const auto index = pages.Locate(*item))
                {
                    pages.Revisit(*index);
                    auto& page = pages.Get(*index / PickupPages::Width - 1);
                    context.GetRegister(Register::ECX) = GPointer<Manager>::Of(&page).GetAddress();
                }
        }

        /// @param hooks Runtime registrations.
        /// @param end Site immediately after the native loop.
        /// @param cursor Register advanced by the loop.
        /// @param distance Number of bytes from the page base to the final cursor.
        /// @param start Start of the native loop after its global manager load.
        /// @param input Register the loop expects to point to the page base.
        void Extend(HookGroup& hooks, game::CodeSite end, Register cursor, std::uint32_t distance, game::CodeSite start, Register input)
        {
            hooks.HookInstruction(end.Address, [cursor, distance, start, input](InstructionContext& context)
            {
                if (const auto page = Current->Pages.Next(context.GetRegister(cursor) - distance))
                {
                    context.GetRegister(input) = page.GetAddress();
                    context.ContinueAt(start.Address);
                }
            });
        }

        /// @param manager Candidate root.
        /// @param index Additional global slot.
        /// @return Page owning this slot or null if it no longer exists.
        Manager* Extra(const Manager& manager, std::size_t index) noexcept
        {
            const auto number = index / PickupPages::Width;
            if (!Current || !Current->Pages.Owns(manager) || !number || number > Current->Pages.Count())
                return nullptr;
            return &Current->Pages.Get(number - 1);
        }
    }

    void PickupPool::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { Full, Claim, Refuse, Removing, Body, BuildBody, Shape, BuildShape, Dispatch, Dispatched, Link, Linked, Proximity, Searched };
        if (!Manager::Current || !Manager::Initialize || !Manager::Reset || !Manager::Clear || !Manager::Remove ||
            !game::Present(game::CodeSearch(*GetRunner().Machine), "pickup pages", Sites))
            return;

        const auto mission = std::make_shared<Mission>();
        Current = mission.get();
        hooks.HookFunction(Manager::Reset, [mission](auto& original, GPointer<Manager> manager)
        {
            const bool reset = original(manager);
            if (reset)
                mission->Pages.Reset(*manager);
            return reset;
        });
        hooks.HookFunction(Manager::Clear, [mission](auto& original, GPointer<Manager> manager)
        {
            original(manager);
            auto& pages = mission->Pages;
            if (pages.Owns(*manager))
            {
                for (std::size_t i = 0; i < pages.Count(); ++i)
                    original(GPointer<Manager>::Of(&pages.Get(i)));
                pages.Revisit(PickupPages::Width);
            }
        });
        hooks.HookInstruction(Body.Address, [](InstructionContext& context)
        {
            Provide(context, true);
        });
        hooks.HookInstruction(Shape.Address, [](InstructionContext& context)
        {
            Provide(context, false);
        });
        hooks.HookInstruction(Full.Address, &Expand);
        hooks.HookInstruction(Removing.Address, &Remove);
        Extend(hooks, Dispatched, Register::EDI, sizeof(Manager::Items), Dispatch, Register::EDI);
        Extend(hooks, Linked, Register::ECX, offsetof(Manager, Catalog) + 1, Link, Register::EAX);
        Extend(hooks, Searched, Register::ESI, sizeof(Manager::Items) + offsetof(Pickup, Flags), Proximity, Register::EAX);
    }

    std::size_t PickupPool::GetCapacity(const Manager& manager) noexcept
    {
        return PickupPages::Width * (1 + (Current && Current->Pages.Owns(manager) ? Current->Pages.Count() : 0));
    }

    const black::Pickup* PickupPool::Find(const black::PickupManager& manager, std::size_t index) noexcept
    {
        const Manager* page = index < PickupPages::Width ? &manager : Extra(manager, index);
        const auto local = index % PickupPages::Width;
        return page && page->Occupied[local] ? &page->Items[local] : nullptr;
    }

    black::Pickup* PickupPool::Find(black::PickupManager& manager, std::size_t index) noexcept
    {
        return const_cast<Pickup*>(Find(std::as_const(manager), index));
    }

    std::optional<std::size_t> PickupPool::Index(const Manager& manager, const Pickup& pickup) noexcept
    {
        auto index = PickupPages::Locate(manager, pickup);
        if (!index && Current && Current->Pages.Owns(manager))
            index = Current->Pages.Locate(pickup);
        return index && Find(manager, *index) ? index : std::nullopt;
    }

    std::optional<std::size_t> PickupPool::Prepare(Manager& manager)
    {
        if (const auto slot = PickupPages::Free(manager))
            return slot;
        if (Current && Current->Pages.Owns(manager))
            return Additional();
        return {};
    }
}
