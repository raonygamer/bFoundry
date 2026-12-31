#include <foundry/fixes/ActorCapacity.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Physics.hpp>
#include <foundry/fixes/PhysicsCapacity.hpp>
#include <foundry/fixes/detail/ActorFactory.hpp>
#include <foundry/fixes/detail/ActorOrders.hpp>
#include <foundry/fixes/detail/ActorScans.hpp>
#include <foundry/fixes/detail/ActorTargets.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <memory>
#include <vector>

namespace foundry::fixes
{
    namespace
    {
        using bjit::guest::Register;
        using bjit::hook::InstructionContext;
        using black::AIBrain;
        using black::AIManager;
        using black::CharacterPool;
        using game::CodeSite;

        /// All sixteen inline controllers have just been linked in descending order.
        constexpr CodeSite FreeControllers = { 0x00190E9E, "8D 47 78 89 9F E8 2C 02 00 88 5F 74 89 5F 70 E8" };
        /// All thirty-two inline bodies have just been inserted. All four lists were cleared.
        constexpr CodeSite FreeBodies = { 0x001D5F07, "5E B8 01 00 00 00 5D 89 87 24 85 00 00 C7 87 2C 85" };

        /// EAX indexes the array beginning at CharacterPool::Detail. The priority store
        /// shares the index and both loop tails load EAX afresh.
        constexpr CodeSite Living = { 0x001CCAB3, "89 8C C6 A0 78 00 00 F3 0F 10 81 00 03 00 00 0F 2F" };
        /// Insert a fading soldier into the same priority list.
        constexpr CodeSite Fading = { 0x001CCB33, "89 8C C6 A0 78 00 00 F3 0F 10 81 00 03 00 00 0F 2F" };
        /// ESI at the call to qsort. EBX at each of the ascending and descending consumers.
        constexpr CodeSite Sort = { 0x001CCB91, "56 E8 ? ? ? ? 83 C4 10 5F 5E 5B C3 CC CC" };
        /// First visible character when the high-detail allowance is exceeded.
        constexpr CodeSite First = { 0x001CCBEA, "8D 9B 00 00 00 00 8B 0B 8B 01 6A 00 55 FF 50 44 8B" };
        /// Start the reverse pass at the final sorted character.
        constexpr CodeSite Last = { 0x001CCC21, "EB 0D 8B 44 24 0C EB 07 8D A4 24 00 00 00 00 8B 0B" };
        /// Start the forward pass for a list that fits the high-detail allowance.
        constexpr CodeSite Short = { 0x001CCC7E, "8B FF 8B 0B 8B 01 6A 00 55 FF 50 44 8B 86 2C 85 00" };

        /// The spawn preflight has only examined the twenty inline colliders.
        constexpr CodeSite InlineFull = { 0x001E68A4, "32 C0 C3 B0 01 C3 CC CC CC CC CC CC 53 56 8B D9" };
        /// The constructor performs the same preflight a second time.
        constexpr CodeSite BodyFull = { 0x001DF461, "33 C0 5F 83 C4 08 C2 08 00 8B 87 B4 79 00 00 8B 8F" };
        /// A full target mask skips the normal behaviour return. The two resources are independent.
        constexpr CodeSite Untargeted = { 0x001ABCD1, "5F 32 C0 5D C2 04 00 56 8D B5 A8 0F 00 00 56 E8" };

        struct Storage;
        Storage* Current = nullptr; ///< Lifetime of the owning hook group.

        /// Page owners may move. All guest addresses, including tables an enclosing
        /// iteration may still be visiting, remain valid until title shutdown.
        struct Storage
        {
            ActorTables Tables;              ///< Shared directories and rank buffer.
            std::vector<ActorFactory> Pages; ///< One owner per complete constructor pass.
            bool Growing = false;            ///< Avoid recursion from a native constructor.

            /// Clear the non-owning reference when the last hook is removed.
            ~Storage()
            {
                if (Current == this)
                    Current = nullptr;
            }
        };

        /// @param manager The native free chain is always acyclic and never longer than the pool.
        /// @return Empty link at the end of the current chain, or null on a broken chain.
        GPointer<AIBrain>* Tail(AIManager& manager) noexcept
        {
            auto* link = &manager.Free;
            for (auto left = manager.Count; *link && left; --left)
                link = &(*link)->NextFree;
            return *link ? nullptr : link;
        }

        /// @param tail Pointer to the final empty link. Original actors are consumed first.
        /// @param page New or freshly reset page.
        /// @return New tail for the next page.
        GPointer<AIBrain>* Link(GPointer<AIBrain>* tail, ActorPage& page) noexcept
        {
            for (auto& brain : page.Brains)
            {
                *tail = GPointer<AIBrain>::Of(&brain);
                tail = &brain.NextFree;
            }
            *tail = nullptr;
            return tail;
        }

        /// @param pool Owner of the shared free list.
        /// @param page Fresh bodies or bodies after the native list reset.
        void Insert(CharacterPool& pool, ActorPage& page)
        {
            const auto list = GPointer<black::CharacterList>::Of(&pool.Available);
            for (auto& body : page.Bodies)
            {
                body.List = nullptr;
                black::CharacterList::Insert(GPointer<black::Soldier>::Of(&body).As<black::Character>(), list);
            }
        }

        /// @param hooks Registration owner. Only extend the title's own controller table.
        void InstallCreation(HookGroup& hooks)
        {
            hooks.HookFunction(CharacterPool::MakeRoom, [](auto& original, GPointer<CharacterPool> pool)
            {
                auto* manager = AIManager::Get();
                if (pool && manager && (!manager->Free || pool->Count == pool->Capacity) &&
                    manager->Count == ActorCapacity::GetCapacity(*manager) && pool.Get() == CharacterPool::Get())
                {
                    const auto* physics = black::PhysicsSystem::Get();
                    if (physics && PhysicsCapacity::CanRegisterCharacter(*physics))
                        ActorCapacity::Request(manager->Count + 1);
                }
                return original(pool);
            });
            const auto allow = [&hooks](CodeSite site, std::uint32_t offset)
            {
                hooks.HookInstruction(site.Address, [next = site.Address + offset](InstructionContext& cpu)
                {
                    if (!Current || Current->Pages.empty())
                        return;
                    const auto* physics = black::PhysicsSystem::Get();
                    if (physics && PhysicsCapacity::CanRegisterCharacter(*physics))
                        cpu.ContinueAt(next);
                });
            };
            allow(InlineFull, 3);
            allow(BodyFull, 9);
            hooks.HookInstruction(Untargeted.Address, [](InstructionContext& cpu)
            {
                const GPointer<black::Character> body(cpu.GetRegister(Register::EBX));
                const GPointer<AIManager> manager(cpu.GetRegister(Register::EBP));
                if (!body || body->Type != 1 || !manager || manager.Get() != AIManager::Get())
                    return;
                const auto slot = body.As<black::AgentBinding>()->Slot;
                if (!slot || slot->Owner != body)
                    return;
                const auto group = manager.As<std::byte>() + (offsetof(AIManager, Behaviours) - offsetof(black::BehaviourGroup, Behaviours));
                black::BehaviourGroup::Release(group.As<black::BehaviourGroup>(), body);
            });
        }

        /// @param hooks Supplies the larger rank table only after a successful growth.
        void InstallRanks(HookGroup& hooks)
        {
            for (const auto& entry : { Living, Fading })
                hooks.HookInstruction(entry.Address, [](InstructionContext& cpu)
                {
                    if (const auto ranks = Current->Tables.GetRanks())
                    {
                        const auto base = cpu.GetRegister(Register::ESI) + static_cast<std::uint32_t>(offsetof(CharacterPool, Detail));
                        cpu.GetRegister(Register::EAX) += (ranks.GetAddress() - base) / sizeof(black::ActorDetail);
                    }
                });

            hooks.HookInstruction(Sort.Address, [](InstructionContext& cpu)
            {
                if (const auto ranks = Current->Tables.GetRanks())
                    cpu.GetRegister(Register::ESI) = ranks.GetAddress();
            });
            for (const auto& entry : { First, Short })
                hooks.HookInstruction(entry.Address, [](InstructionContext& cpu)
                {
                    if (const auto ranks = Current->Tables.GetRanks())
                        cpu.GetRegister(Register::EBX) = ranks.GetAddress();
                });
            hooks.HookInstruction(Last.Address, [](InstructionContext& cpu)
            {
                if (const auto ranks = Current->Tables.GetRanks())
                    cpu.GetRegister(Register::EBX) = (ranks + (cpu.GetRegister(Register::EDI) - 1)).GetAddress();
            });
        }
    }

    void ActorCapacity::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { FreeControllers, FreeBodies, Living, Fading, Sort, First, Last, Short, InlineFull, BodyFull, Untargeted };
        if (!AIManager::Current || !CharacterPool::Current || !CharacterPool::MakeRoom || !black::BehaviourGroup::Release || !ActorFactory::Available() || !ActorOrders::Available() || !ActorScans::Available() || !ActorTargets::Available() ||
            !game::Present(game::CodeSearch(*GetRunner().Machine), "actor lists", Sites))
            return;
        const auto storage = std::make_shared<Storage>();
        Current = storage.get();
        ActorFactory::Install(hooks);
        ActorScans::Install(hooks);
        ActorOrders::Install(hooks, storage->Pages);
        ActorTargets::Install(hooks, storage->Pages);
        InstallRanks(hooks);
        InstallCreation(hooks);
        hooks.HookInstruction(FreeControllers.Address, [storage](InstructionContext& cpu)
        {
            const auto manager = GPointer<AIManager>(cpu.GetRegister(Register::EDI));
            if (auto* tail = Tail(*manager))
                for (const auto& page : storage->Pages)
                    tail = Link(tail, *page.GetPage());
        });
        hooks.HookInstruction(FreeBodies.Address, [storage](InstructionContext& cpu)
        {
            const auto pool = GPointer<CharacterPool>(cpu.GetRegister(Register::EDI));
            for (const auto& page : storage->Pages)
                Insert(*pool, *page.GetPage());
        });
    }

    bool ActorCapacity::Request(std::uint32_t capacity)
    {
        if (!Current || Current->Growing)
            return false;
        auto* manager = AIManager::Get();
        auto* pool = CharacterPool::Get();
        auto* animations = black::AnimationStorage::Current->Get();
        if (!manager || !pool || !animations || GetCapacity(*manager) != manager->Count || capacity > UINT16_MAX + 1u || capacity > UINT32_MAX / sizeof(ActorPage) * ActorPage::Size)
            return false;
        while (manager->Count < capacity)
        {
            auto* tail = Tail(*manager);
            if (!tail)
                return false;
            ActorFactory page;
            if (!page.Reserve(*GetRunner().Machine, *pool, *manager, *animations, Current->Tables))
                return false;
            ActorTargets::Reset(*manager, *page.GetPage());
            try
            {
                const auto count = manager->Count + ActorPage::Size;
                for (auto& existing : Current->Pages)
                    existing.Awareness.resize(count);
                page.Awareness.resize(count);
                Current->Pages.push_back(std::move(page));
            }
            catch (const std::bad_alloc&)
            {
                return false;
            }
            auto& factory = Current->Pages.back();
            Current->Growing = true;
            factory.Construct(*pool, *manager, *animations, Current->Tables);
            Insert(*pool, *factory.GetPage());
            Link(tail, *factory.GetPage());
            Current->Growing = false;
            Logger::Info("actors: {} living slots, {} bodies, {} animation blocks", pool->Capacity, pool->Available.Capacity, animations->Capacity);
        }
        return true;
    }

    std::uint32_t ActorCapacity::GetCapacity(const AIManager& manager) noexcept
    {
        return static_cast<std::uint32_t>(manager.Brains.size() + (Current && &manager == AIManager::Get() ? Current->Pages.size() * ActorPage::Size : 0));
    }

    AIBrain* ActorCapacity::Find(AIManager& manager, std::uint32_t index) noexcept
    {
        if (index < manager.Brains.size())
            return &manager.Brains[index];
        if (index >= GetCapacity(manager))
            return nullptr;
        auto& page = Current->Pages[index / ActorPage::Size - 1];
        return &page.GetPage()->Brains[index % ActorPage::Size];
    }
}
