#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace droidsx2::core::common {

template <typename T>
T loadLittleEndian(const std::uint8_t* source) noexcept {
    static_assert(std::is_integral<T>::value && std::is_unsigned<T>::value,
                  "Little-endian loads require an unsigned integer type");
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    // memcpy permits unaligned emulated addresses without violating aliasing.
    // The Android ARM64 compiler lowers fixed-width calls to native loads.
    T value{};
    std::memcpy(&value, source, sizeof(value));
    return value;
#else
    T value = 0;
    for (std::size_t index = 0U; index < sizeof(T); ++index) {
        value = static_cast<T>(
            value | static_cast<T>(static_cast<T>(source[index]) << (index * 8U)));
    }
    return value;
#endif
}

template <typename T>
void storeLittleEndian(std::uint8_t* destination, T value) noexcept {
    static_assert(std::is_integral<T>::value && std::is_unsigned<T>::value,
                  "Little-endian stores require an unsigned integer type");
#if defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
    // Matching native store; memcpy keeps alignment and aliasing well-defined.
    std::memcpy(destination, &value, sizeof(value));
#else
    for (std::size_t index = 0U; index < sizeof(T); ++index) {
        destination[index] = static_cast<std::uint8_t>(
            (value >> (index * 8U)) & static_cast<T>(0xFFU));
    }
#endif
}

} // namespace droidsx2::core::common
