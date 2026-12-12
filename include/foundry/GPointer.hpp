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

        explicit constexpr GPointer(bjit::guest::Address address) noexcept :
            m_Address(address)
        {
        }

        // From a pointer that converts as a host pointer does, as T* to const T*.
        template <typename U>
            requires(!std::is_same_v<U, T> && std::is_convertible_v<U*, T*>)
        constexpr GPointer(GPointer<U> other) noexcept :
            m_Address(other.address())
        {
        }

        constexpr bjit::guest::Address address() const noexcept
        {
            return m_Address;
        }

        // Where it points in the process, or null.
        T* get() const noexcept
        {
            return m_Address ? bjit::guest::ToPointer<T>(m_Address) : nullptr;
        }

        T* operator->() const noexcept
        {
            return get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator*() const noexcept
        {
            return *get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator[](std::ptrdiff_t index) const noexcept
        {
            return get()[index];
        }

        explicit constexpr operator bool() const noexcept
        {
            return m_Address != 0;
        }

        // Steps by elements, as a pointer does.
        template <typename U = T>
            requires(!std::is_void_v<U>)
        constexpr GPointer operator+(std::ptrdiff_t count) const noexcept
        {
            return GPointer(static_cast<bjit::guest::Address>(m_Address + count * static_cast<std::ptrdiff_t>(sizeof(U))));
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        constexpr GPointer operator-(std::ptrdiff_t count) const noexcept
        {
            return *this + -count;
        }

        // The same address, as a pointer to another type.
        template <typename U>
        constexpr GPointer<U> as() const noexcept
        {
            return GPointer<U>(m_Address);
        }

        // The pointer to object, which is in title memory.
        static GPointer of(T* object) noexcept
        {
            return GPointer(object ? bjit::guest::ToAddress(object) : 0);
        }

        friend constexpr bool operator==(GPointer, GPointer) noexcept = default;
        friend constexpr auto operator<=>(GPointer, GPointer) noexcept = default;

    private:
        bjit::guest::Address m_Address = 0;
    };

    static_assert(sizeof(GPointer<int>) == 4 && std::is_trivially_copyable_v<GPointer<int>>);

    // Something of the game the runtime has inventoried in namespace black, as a pointer to
    // it: a variable, or a function whose signature is not known yet, which GPointer<void>
    // stands for. Resolved as the runtime starts to its address in the release being run.
    template <typename T>
    class GPointer<T>::Resolved : public detail::ResolvedAddress
    {
    public:
        // What the USA release keeps at address, which the release being run keeps at the
        // place the release's map gives: a variable that lives in the image's data.
        constexpr Resolved(std::string_view name, bjit::guest::Address address) noexcept :
            ResolvedAddress(name, { { address }, {} }, SymbolKind::Data)
        {
        }

        // What is at site, where its code shows it is there: kind is Function for a
        // function whose signature is not known yet.
        constexpr Resolved(std::string_view name, game::CodeSite site, SymbolKind kind = SymbolKind::Data) noexcept :
            ResolvedAddress(name, site, kind)
        {
        }

        // Null where it is not resolved.
        GPointer pointer() const noexcept
        {
            return GPointer(address());
        }

        T* get() const noexcept
        {
            return pointer().get();
        }

        T* operator->() const noexcept
        {
            return get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator*() const noexcept
        {
            return *get();
        }

        template <typename U = T>
            requires(!std::is_void_v<U>)
        U& operator[](std::ptrdiff_t index) const noexcept
        {
            return get()[index];
        }
    };
}
