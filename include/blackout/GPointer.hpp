#pragma once

#include <bjit/Memory.hpp>

#include <compare>
#include <cstddef>
#include <type_traits>

namespace blackout
{
    // A pointer into the title's memory, 32 bits wide as the title's are: a field of a game
    // layout, or a value host code keeps. Null is address 0, however title memory is
    // placed. Writes through it are the host's: those to memory bRunner keeps copies of,
    // such as textures, are reported through bjit::store or bjit::TitleWrites::note.
    template <typename T>
    class GPointer
    {
    public:
        constexpr GPointer() noexcept = default;

        constexpr GPointer(std::nullptr_t) noexcept
        {
        }

        explicit constexpr GPointer(bjit::Address address) noexcept :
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

        constexpr bjit::Address address() const noexcept
        {
            return m_Address;
        }

        // Where it points in the process, or null.
        T* get() const noexcept
        {
            return m_Address ? bjit::toPointer<T>(m_Address) : nullptr;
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
            return GPointer(static_cast<bjit::Address>(m_Address + count * static_cast<std::ptrdiff_t>(sizeof(U))));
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
            return GPointer(object ? bjit::toAddress(object) : 0);
        }

        friend constexpr bool operator==(GPointer, GPointer) noexcept = default;
        friend constexpr auto operator<=>(GPointer, GPointer) noexcept = default;

    private:
        bjit::Address m_Address = 0;
    };

    static_assert(sizeof(GPointer<int>) == 4 && std::is_trivially_copyable_v<GPointer<int>>);
}
