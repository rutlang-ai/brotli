/* safecpp_brotli.h -- freestanding safecpp C++23 safety primitives for brotli
 *
 * Bridges rutlang-ai/safecpp (range_int, checked_arithmetic, byte_span, trap)
 * into brotli's core C++23 codec. Zero C++ stdlib runtime dependencies,
 * no exceptions, no RTTI.
 */

#ifndef BROTLI_COMMON_SAFECPP_BROTLI_H_
#define BROTLI_COMMON_SAFECPP_BROTLI_H_

#if defined(__cplusplus) && defined(BROTLI_USE_SAFECPP)

#include "safecpp/byte_span.h"
#include "safecpp/checked_arithmetic.h"
#include "safecpp/checked_index_range.h"
#include "safecpp/integer_conversion.h"
#include "safecpp/integer_types.h"
#include "safecpp/modular_int.h"
#include "safecpp/range_int.h"
#include "safecpp/trap.h"

#include <stddef.h>
#include <stdint.h>

namespace brotli_safe {

using safecpp::i32;
using safecpp::i64;
using safecpp::u16;
using safecpp::u32;
using safecpp::u64;
using safecpp::u8;

using safecpp::add_overflow;
using safecpp::mul_overflow;
using safecpp::range_constant;
using safecpp::range_int;
using safecpp::sub_overflow;

// Bounded Brotli RFC 7932 parameters.
using Quality = range_int<0, 12>;     // 0..11
using LgWin = range_int<10, 25>;      // 10..24
using LgBlock = range_int<16, 25>;    // 16..24
using RootBits = range_int<1, 16>;    // 1..15
using HuffBits = range_int<0, 16>;    // 0..15

[[nodiscard, gnu::always_inline]] inline bool checked_mul_size(size_t a,
                                                               size_t b,
                                                               size_t* out) noexcept {
    return !mul_overflow(a, b, out);
}

[[nodiscard, gnu::always_inline]] inline bool checked_add_size(size_t a,
                                                               size_t b,
                                                               size_t* out) noexcept {
    return !add_overflow(a, b, out);
}

[[nodiscard, gnu::always_inline]] inline bool checked_sub_size(size_t a,
                                                               size_t b,
                                                               size_t* out) noexcept {
    return !sub_overflow(a, b, out);
}

// Verify that [offset, offset + count) lies inside [0, capacity) without overflow.
[[nodiscard, gnu::always_inline]] constexpr bool range_within(size_t offset,
                                                              size_t count,
                                                              size_t capacity) noexcept {
    size_t end = 0;
    return !add_overflow(offset, count, &end) && end <= capacity;
}

// Fail-closed bounds-checked element access for fixed-capacity tables.
template <typename T>
[[nodiscard, gnu::always_inline]] constexpr T& checked_at(T* base,
                                                          size_t capacity,
                                                          size_t index) noexcept {
    if (base == nullptr || index >= capacity) {
        SAFECPP_TRAP("brotli checked_at index out of bounds");
    }
    return base[index];
}

// Non-owning bounded slice with fail-closed indexing.
template <typename T>
class SafeSpan {
public:
    constexpr SafeSpan() noexcept = default;
    constexpr SafeSpan(T* data, size_t size) noexcept : data_(data), size_(size) {}

    [[nodiscard, gnu::always_inline]] constexpr T* data() const noexcept { return data_; }
    [[nodiscard, gnu::always_inline]] constexpr size_t size() const noexcept { return size_; }
    [[nodiscard, gnu::always_inline]] constexpr bool empty() const noexcept { return size_ == 0; }

    [[nodiscard, gnu::always_inline]] constexpr T& operator[](size_t index) const noexcept {
        if (index >= size_ || data_ == nullptr) {
            SAFECPP_TRAP("brotli SafeSpan index out of bounds");
        }
        return data_[index];
    }

private:
    T* data_ = nullptr;
    size_t size_ = 0;
};

[[nodiscard, gnu::always_inline]] inline bool ptr_within(const void* base,
                                                         size_t capacity,
                                                         const void* ptr,
                                                         size_t len) noexcept {
    return safecpp::byte_span_within(
        static_cast<const char*>(base), capacity, static_cast<const char*>(ptr), len);
}

}  // namespace brotli_safe

#endif /* __cplusplus && BROTLI_USE_SAFECPP */

#endif /* BROTLI_COMMON_SAFECPP_BROTLI_H_ */
