#pragma once

#include <foundry/ResolvedAddress.hpp>

#include <bjit/guest/Memory.hpp>

#include <compare>
#include <cstddef>
#include <string_view>
#include <type_traits>

namespace foundry
{
    /// Non-owning 32-bit pointer into title memory, usable in game layouts or host code.
    ///
    /// Address zero represents null regardless of the location of the title mapping. The caller must keep the
    /// referenced memory valid. Report host writes to resources bRunner mirrors, such as textures, through
    /// bjit::guest::Store or bjit::guest::WriteMarks::Note.
    ///
    /// @tparam T Type located at the title address, or void for untyped storage.
    template <typename T>
    class GPointer
    {
    public:
        class Resolved;

        /// Creates a null title pointer.
        constexpr GPointer() noexcept = default;

        /// Converts nullptr to title address zero.
        constexpr GPointer(std::nullptr_t) noexcept
        {
        }

        /// Wraps an address without checking the mapping.
        ///
        /// @param target Address in the running title.
        explicit constexpr GPointer(bjit::guest::Address target) noexcept :
            address(target)
        {
        }

        /// Converts compatible pointers such as a mutable pointer to its const counterpart.
        ///
        /// @tparam U Source element type whose pointer converts to a pointer to T.
        /// @param other Pointer whose address is retained.
        template <typename U>
            requires(!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>)
        constexpr GPointer(GPointer<U> other) noexcept :
            address(other.GetAddress())
        {
        }

        /// Reads the stored title address.
        ///
        /// @return 32-bit address or zero for null.
        constexpr bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        /// Maps the address into the host process.
        ///
        /// @return Borrowed pointer into title memory, or null for address zero.
        T* Get() const noexcept
        {
            return address ? bjit::guest::ToPointer<T>(address) : nullptr;
        }

        /// Accesses a member of a live object in title memory.
        ///
        /// @return Borrowed host pointer for member access.
        T* operator->() const noexcept
        {
            return Get();
        }

        /// Dereferences a valid title address.
        ///
        /// @tparam U Non-void element type.
        /// @return Reference into title memory, valid while the object remains there.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator*() const noexcept
        {
            return *Get();
        }

        /// Indexes an array in title memory without bounds checking.
        ///
        /// @tparam U Non-void element type.
        /// @param index Signed element offset from the pointer.
        /// @return Reference to the selected live element.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator[](std::ptrdiff_t index) const noexcept
        {
            return Get()[index];
        }

        /// Tests for a nonzero address.
        ///
        /// @return True for a non-null pointer, regardless of mapping validity.
        explicit constexpr operator bool() const noexcept
        {
            return address != 0;
        }

        /// Steps forward by elements in title address space.
        ///
        /// @tparam U Non-void element type controlling the stride.
        /// @param count Signed number of elements to add.
        /// @return Pointer at the adjusted address.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        constexpr GPointer operator+(std::ptrdiff_t count) const noexcept
        {
            return GPointer(static_cast<bjit::guest::Address>(address + count * static_cast<std::ptrdiff_t>(sizeof(U))));
        }

        /// Steps backward by elements in title address space.
        ///
        /// @tparam U Non-void element type controlling the stride.
        /// @param count Signed number of elements to subtract.
        /// @return Pointer at the adjusted address.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        constexpr GPointer operator-(std::ptrdiff_t count) const noexcept
        {
            return *this + -count;
        }

        /// Reinterprets the address without accessing memory.
        ///
        /// @tparam U New pointed-to type.
        /// @return Pointer with the same 32-bit address.
        template <typename U>
        constexpr GPointer<U> As() const noexcept
        {
            return GPointer<U>(address);
        }

        /// Converts a host view of title memory back to a title address.
        ///
        /// @param object Host pointer into the title mapping, or null.
        /// @return Pointer to the same title object, or a null pointer.
        static GPointer Of(T* object) noexcept
        {
            return GPointer(object ? bjit::guest::ToAddress(object) : 0);
        }

        /// Compares the stored addresses.
        ///
        /// @return True for equal title addresses.
        friend constexpr bool operator==(GPointer, GPointer) noexcept = default;
        /// Orders pointers numerically by title address.
        ///
        /// @return Ordering of the two 32-bit addresses.
        friend constexpr auto operator<=>(GPointer, GPointer) noexcept = default;

    private:
        bjit::guest::Address address = 0; ///< Address relative to the title mapping, zero for null.
    };

    static_assert(sizeof(GPointer<int>) == 4 && std::is_trivially_copyable_v<GPointer<int>>);

    /// Symbol inventoried in namespace black and mapped at startup to the running release.
    ///
    /// Represents a variable or, with GPointer of void, a function whose signature is still unknown.
    ///
    /// @tparam T Pointed-to type or void.
    template <typename T>
    class GPointer<T>::Resolved : public detail::ResolvedAddress
    {
    public:
        /// Describes a variable in the image data using the release map.
        ///
        /// @param symbolName Symbol name retained for the lifetime of this entry.
        /// @param usaAddress Address of the variable in the USA release.
        constexpr Resolved(std::string_view symbolName, bjit::guest::Address usaAddress) noexcept :
            ResolvedAddress(symbolName, { { usaAddress }, {} }, SymbolKind::Data)
        {
        }

        /// Describes a symbol whose site can be verified against its code.
        ///
        /// @param symbolName Symbol name retained for the lifetime of this entry.
        /// @param usaSite USA location and any identifying code bytes.
        /// @param symbolKind Use Function for an entry whose signature is unknown.
        constexpr Resolved(std::string_view symbolName, game::CodeSite usaSite, SymbolKind symbolKind = SymbolKind::Data) noexcept :
            ResolvedAddress(symbolName, usaSite, symbolKind)
        {
        }

        /// Retrieves the mapped title pointer.
        ///
        /// @return Pointer to the symbol, null before resolution or if the site was unavailable.
        GPointer GetPointer() const noexcept
        {
            return GPointer(GetAddress());
        }

        /// Maps the address into the host process.
        ///
        /// @return Borrowed pointer into title memory, or null for address zero.
        T* Get() const noexcept
        {
            return GetPointer().Get();
        }

        /// Accesses a member of a live object in title memory.
        ///
        /// @return Borrowed host pointer for member access.
        T* operator->() const noexcept
        {
            return Get();
        }

        /// Dereferences a valid title address.
        ///
        /// @tparam U Non-void element type.
        /// @return Reference into title memory, valid while the object remains there.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator*() const noexcept
        {
            return *Get();
        }

        /// Indexes an array in title memory without bounds checking.
        ///
        /// @tparam U Non-void element type.
        /// @param index Signed element offset from the pointer.
        /// @return Reference to the selected live element.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator[](std::ptrdiff_t index) const noexcept
        {
            return Get()[index];
        }
    };
}
