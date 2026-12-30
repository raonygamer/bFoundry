#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/assets/Source.hpp>

#include <memory>
#include <span>

namespace black
{
    struct Character;
    struct GunVoice;
    struct PickupManager;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::debug
{
    class Equipment;
    class WeaponSupply;
}

namespace foundry::script
{
    struct Preparing;
}

namespace foundry::assets
{
    class Props;

    /// Runtime-owned imports from the mounted game. Prepare during level loading,
    /// before a spawn or pickup first asks the title for the imported resource.
    class FOUNDRY_API Loader
    {
    public:
        /// @param equipment Existing first-person streams and pickup manager.
        /// @param weapons Existing gunshot banks and world model requests.
        /// @param objects Shared scene object service.
        Loader(debug::Equipment& equipment, debug::WeaponSupply& weapons, Props& objects);
        /// Releases the retained GPU and animation resources after title shutdown.
        ~Loader();

        /// The service is unique to one runtime.
        Loader(const Loader&) = delete;
        /// The service is unique to one runtime.
        Loader& operator=(const Loader&) = delete;

        /// @param hooks Runtime registrations removed before this service shuts down.
        void Install(HookGroup& hooks);

        /// @param event Destination stage being prepared. Earlier contributions take precedence.
        /// @param source Shared cast or individual stage unit to draw from.
        /// @param types Character type indices used by the AI manager.
        /// @return Whether all missing bodies, attachments, rigs and animation clips are ready.
        /// @note Updates the stage only after validating the whole request. Shared level
        ///       types keep the precedence BLACK gives them at 0x1C4CA0.
        [[nodiscard]] bool RequireCharacters(script::Preparing& event, Source source, std::span<const std::uint32_t> types);

        /// @return Destructible props and their retained source models.
        Props& GetProps() noexcept;

        /// @param key Weapon database key.
        /// @return Whether the level or supplementary packages supply its held and dropped
        ///         models and positional gunshots. Call before creating the first wielder.
        [[nodiscard]] bool RequireWeapon(std::uint64_t key);
        /// @param voice Current native voice.
        /// @return The weapon key associated with its sound, zero if unknown.
        std::uint64_t GetWeapon(GPointer<const black::GunVoice> voice) const;
        /// @param player Title-controlled player in a live mission.
        /// @param key Weapon database key.
        /// @param rounds Initial magazine contents for a new weapon.
        /// @return Whether the weapon was already present or equipped successfully.
        bool Equip(black::Character& player, std::uint64_t key, std::uint16_t rounds);
        /// @param pickups Active pickup manager.
        /// @param variant Index in the pickup catalog.
        /// @return Whether the model and inventory definition are ready to use.
        bool Supply(black::PickupManager& pickups, unsigned variant);
        /// @param key Held or dropped model key.
        /// @return Borrowed object retained to title shutdown, or null if absent.
        GPointer<void> LoadWeaponModel(std::uint64_t key);

    private:
        struct State;
        std::unique_ptr<State> state; ///< Libraries owned by this runtime.
    };
}
