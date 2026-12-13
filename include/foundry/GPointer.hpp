#pragma once

#include <foundry/ResolvedAddress.hpp>

#include <bjit/guest/Memory.hpp>

#include <compare>
#include <cstddef>
#include <string_view>
#include <type_traits>

namespace foundry
{
    // A pointer into the title's memory, 32 bits wide as the title's are: a field of a game
    // layout, or a value host code keeps. Null is address 0, however title memory is
    // placed. Writes through it are the host's: those to memory bRunner keeps copies of,
    // such as textures, are reported through bjit::guest::Store or bjit::guest::WriteMarks::Note.
    template <typename T>
    class GPointer
    {
    public:
        class Resolved;

        constexpr GPointer() noexcept = default;

        constexpr GPointer(std::nullptr_t) noexcept
        {
        }

        explicit constexpr GPointer(bjit::guest::Address target) noexcept :
            address(target)
        {
        }

        // From a pointer that converts as a host pointer does, as T* to const T*.
        template <typename U>
            requires(!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>)
        constexpr GPointer(GPointer<U> other) noexcept :
            address(other.GetAddress())
        {
        }

        constexpr bjit::guest::Address GetAddress() const noexcept
        {
            return address;
        }

        // Where it points in the process, or null.
        T* Get() const noexcept
        {
            return address ? bjit::guest::ToPointer<T>(address) : nullptr;
        }

        T* operator->() const noexcept
        {
            return Get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator*() const noexcept
        {
            return *Get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator[](std::ptrdiff_t index) const noexcept
        {
            return Get()[index];
        }

        explicit constexpr operator bool() const noexcept
        {
            return address != 0;
        }

        // Steps by elements, as a pointer does.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        constexpr GPointer operator+(std::ptrdiff_t count) const noexcept
        {
            return GPointer(static_cast<bjit::guest::Address>(address + count * static_cast<std::ptrdiff_t>(sizeof(U))));
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        constexpr GPointer operator-(std::ptrdiff_t count) const noexcept
        {
            return *this + -count;
        }

        // The same address, as a pointer to another type.
        template <typename U>
        constexpr GPointer<U> As() const noexcept
        {
            return GPointer<U>(address);
        }

        // The pointer to object, which is in title memory.
        static GPointer Of(T* object) noexcept
        {
            return GPointer(object ? bjit::guest::ToAddress(object) : 0);
        }

        friend constexpr bool operator==(GPointer, GPointer) noexcept = default;
        friend constexpr auto operator<=>(GPointer, GPointer) noexcept = default;

    private:
        bjit::guest::Address address = 0;
    };

    static_assert(sizeof(GPointer<int>) == 4 && std::is_trivially_copyable_v<GPointer<int>>);

    // Something of the game the runtime has inventoried in namespace black, as a pointer to
    // it: a variable, or a function whose signature is not known yet, which GPointer<void>
    // stands for. Resolved as the runtime starts to its address in the release being run.
    template <typename T>
    class GPointer<T>::Resolved : public detail::ResolvedAddress
    {
    public:
        // What the USA release keeps at usaAddress, which the release being run keeps at the
        // place the release's map gives: a variable that lives in the image's data.
        constexpr Resolved(std::string_view symbolName, bjit::guest::Address usaAddress) noexcept :
            ResolvedAddress(symbolName, { { usaAddress }, {} }, SymbolKind::Data)
        {
        }

        // What is at usaSite, where its code shows it is there: symbolKind is Function for a
        // function whose signature is not known yet.
        constexpr Resolved(std::string_view symbolName, game::CodeSite usaSite, SymbolKind symbolKind = SymbolKind::Data) noexcept :
            ResolvedAddress(symbolName, usaSite, symbolKind)
        {
        }

        // Null where it is not resolved.
        GPointer GetPointer() const noexcept
        {
            return GPointer(GetAddress());
        }

        T* Get() const noexcept
        {
            return GetPointer().Get();
        }

        T* operator->() const noexcept
        {
            return Get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator*() const noexcept
        {
            return *Get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator[](std::ptrdiff_t index) const noexcept
        {
            return Get()[index];
        }
    };
}
