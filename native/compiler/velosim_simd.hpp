// velosim_simd.hpp - the vectors of the generated models, with the names and meaning of C++26's std::simd (P1928).
// `vsim_simd` is std::simd itself where the compiler has it: GCC 16 with -std=c++26 on x86-64. Clang, Microsoft's library
// and every compiler for ARM lack it at the end of 2026. There this file supplies the part that models use, on top of the
// vector types of Clang and GCC, and of plain arrays for other compilers. So write only what std::simd has too, and add
// it here in the same form. Do not edit: emitted by velosim_cc.
#pragma once
// Also by name: velosim_build precompiles a copy of this file.
#ifndef VELOSIM_SIMD_HPP
#define VELOSIM_SIMD_HPP
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <type_traits>
#include <version>
// VELOSIM_OWN_SIMD chooses the version below everywhere, for tests and comparisons.
#if __cplusplus > 202302L && __has_include(<simd>) && !defined(VELOSIM_OWN_SIMD)
#include <simd>
#endif

#if defined(__glibcxx_simd) && !defined(VELOSIM_OWN_SIMD) || defined(__cpp_lib_simd) && !defined(VELOSIM_OWN_SIMD)
#define VELOSIM_STD_SIMD 1
namespace vsim_simd = std::simd;
#else
#define VELOSIM_STD_SIMD 0
#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

namespace vsim_simd {

struct flags {};
inline constexpr flags flag_default{}, flag_convert{};

template <class T, int N> class vec;
template <class T, int N> class mask;

#if defined(__clang__) || defined(__GNUC__)
template <class T, int N> struct lanes { typedef T type __attribute__((vector_size(sizeof(T) * N))); };
#else
template <class T, int N> struct lanes { struct type { T at[N]; T& operator[](int i) { return at[i]; } const T& operator[](int i) const { return at[i]; } }; };
#endif
template <size_t Bytes> using integer_of = std::conditional_t<Bytes == 1, int8_t, std::conditional_t<Bytes == 2, int16_t, std::conditional_t<Bytes == 4, int32_t, int64_t>>>;

#if defined(__clang__) || defined(__GNUC__)
#define VELOSIM_LANEWISE(R, RESULT, WHOLE, ONE) return R::from(WHOLE);
#else
#define VELOSIM_LANEWISE(R, RESULT, WHOLE, ONE) { RESULT r; for (int i = 0; i < N; ++i) r[i] = ONE; return R::from(r); }
#endif

// One lane per element, -1 where it is true.
template <class T, int N> class mask {
public:
    using lane = integer_of<sizeof(T)>;
    using type = typename lanes<lane, N>::type;
    static constexpr std::integral_constant<int, N> size{};
    mask() = default;
    explicit mask(bool all) { for (int i = 0; i < N; ++i) of_[i] = static_cast<lane>(-static_cast<lane>(all)); }
    static mask from(const type& of) { mask m; m.of_ = of; return m; }
    const type& raw() const { return of_; }
    bool operator[](int i) const { return of_[i] != 0; }
    friend mask operator&(const mask& a, const mask& b) { VELOSIM_LANEWISE(mask, type, a.of_ & b.of_, static_cast<lane>(a.of_[i] & b.of_[i])) }
    friend mask operator|(const mask& a, const mask& b) { VELOSIM_LANEWISE(mask, type, a.of_ | b.of_, static_cast<lane>(a.of_[i] | b.of_[i])) }
    friend mask operator^(const mask& a, const mask& b) { VELOSIM_LANEWISE(mask, type, a.of_ ^ b.of_, static_cast<lane>(a.of_[i] ^ b.of_[i])) }
    mask operator!() const { VELOSIM_LANEWISE(mask, type, ~of_, static_cast<lane>(~of_[i])) }
    // One bit for each element, the first one lowest.
    unsigned long long to_ullong() const requires(N <= 64) {
#if defined(__aarch64__) && defined(__ARM_NEON)
        // NEON has no instruction that collects one bit per byte. Each byte keeps the bit of its place, and adding neighbors
        // three times brings 64 of them together.
        if constexpr (sizeof(T) == 1 && N == 64) {
            uint8x16_t part[4];
            std::memcpy(part, &of_, sizeof part);
            const uint8x16_t place = vreinterpretq_u8_u64(vdupq_n_u64(0x8040201008040201ULL));
            for (uint8x16_t& p : part) p = vandq_u8(p, place);
            const uint8x16_t bits = vpaddq_u8(vpaddq_u8(part[0], part[1]), vpaddq_u8(part[2], part[3]));
            return vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(bits, bits)), 0);
        }
#endif
#if defined(__clang__)
        if constexpr (N >= 8 && (N & (N - 1)) == 0) {
            typedef bool bits_type __attribute__((ext_vector_type(N)));
            const bits_type bits = __builtin_convertvector(of_, bits_type);
            unsigned long long value = 0;
            std::memcpy(&value, &bits, N / 8);
            return value;
        }
#endif
        unsigned long long value = 0;
        for (int i = 0; i < N; ++i) value |= static_cast<unsigned long long>(of_[i] != 0) << i;
        return value;
    }

private:
    type of_;
};

template <class T, int N> class vec {
public:
    using value_type = T;
    using mask_type = mask<T, N>;
    using type = typename lanes<T, N>::type;
    static constexpr std::integral_constant<int, N> size{};
    vec() = default;
    vec(T all) { for (int i = 0; i < N; ++i) of_[i] = all; }
    // Every element cut or extended to the new type.
    template <class U> requires(!std::is_same_v<U, T>) explicit vec(const vec<U, N>& v) {
#if defined(__clang__) || defined(__GNUC__)
        of_ = __builtin_convertvector(v.raw(), type);
#else
        for (int i = 0; i < N; ++i) of_[i] = static_cast<T>(v[i]);
#endif
    }
    static vec from(const type& of) { vec v; v.of_ = of; return v; }
    const type& raw() const { return of_; }
    T operator[](int i) const { return of_[i]; }
    friend vec operator+(const vec& a, const vec& b) { VELOSIM_LANEWISE(vec, type, a.of_ + b.of_, static_cast<T>(a.of_[i] + b.of_[i])) }
    friend vec operator-(const vec& a, const vec& b) { VELOSIM_LANEWISE(vec, type, a.of_ - b.of_, static_cast<T>(a.of_[i] - b.of_[i])) }
    friend vec operator*(const vec& a, const vec& b) { VELOSIM_LANEWISE(vec, type, a.of_ * b.of_, static_cast<T>(a.of_[i] * b.of_[i])) }
    friend vec operator&(const vec& a, const vec& b) { VELOSIM_LANEWISE(vec, type, a.of_ & b.of_, static_cast<T>(a.of_[i] & b.of_[i])) }
    friend vec operator|(const vec& a, const vec& b) { VELOSIM_LANEWISE(vec, type, a.of_ | b.of_, static_cast<T>(a.of_[i] | b.of_[i])) }
    friend vec operator^(const vec& a, const vec& b) { VELOSIM_LANEWISE(vec, type, a.of_ ^ b.of_, static_cast<T>(a.of_[i] ^ b.of_[i])) }
    friend vec operator<<(const vec& a, int s) { VELOSIM_LANEWISE(vec, type, a.of_ << static_cast<T>(s), static_cast<T>(a.of_[i] << s)) }
    friend vec operator>>(const vec& a, int s) { VELOSIM_LANEWISE(vec, type, a.of_ >> static_cast<T>(s), static_cast<T>(a.of_[i] >> s)) }
    vec operator~() const { VELOSIM_LANEWISE(vec, type, ~of_, static_cast<T>(~of_[i])) }
    vec operator-() const { return vec(T{0}) - *this; }
    vec& operator+=(const vec& b) { return *this = *this + b; }
    vec& operator&=(const vec& b) { return *this = *this & b; }
    vec& operator|=(const vec& b) { return *this = *this | b; }
    vec& operator^=(const vec& b) { return *this = *this ^ b; }
#define VELOSIM_COMPARE(OP) \
    friend mask_type operator OP(const vec& a, const vec& b) { \
        VELOSIM_LANEWISE(mask_type, typename mask_type::type, reinterpret_cast<typename mask_type::type>(a.of_ OP b.of_), static_cast<typename mask_type::lane>(-(a.of_[i] OP b.of_[i]))) \
    }
    VELOSIM_COMPARE(==)
    VELOSIM_COMPARE(!=)
    VELOSIM_COMPARE(<)
    VELOSIM_COMPARE(<=)
    VELOSIM_COMPARE(>)
    VELOSIM_COMPARE(>=)
#undef VELOSIM_COMPARE

private:
    type of_;
};
#undef VELOSIM_LANEWISE

// The elements of `a` where the mask is true, else those of `b`.
template <class T, int N> inline vec<T, N> select(const mask<T, N>& m, const vec<T, N>& a, const vec<T, N>& b) {
#if defined(__clang__) || defined(__GNUC__)
    using type = typename vec<T, N>::type;
    const type on = reinterpret_cast<type>(m.raw());
    return vec<T, N>::from((a.raw() & on) | (b.raw() & ~on));
#else
    typename vec<T, N>::type r;
    for (int i = 0; i < N; ++i) r[i] = m[i] ? a[i] : b[i];
    return vec<T, N>::from(r);
#endif
}

template <class V, class Op = std::plus<>> inline typename V::value_type reduce(const V& v, Op op = {}) {
    using T = typename V::value_type;
#if defined(__clang__)
    if constexpr (std::is_same_v<Op, std::plus<>>) return __builtin_reduce_add(v.raw());
    if constexpr (std::is_same_v<Op, std::bit_or<>>) return __builtin_reduce_or(v.raw());
    if constexpr (std::is_same_v<Op, std::bit_and<>>) return __builtin_reduce_and(v.raw());
    if constexpr (std::is_same_v<Op, std::bit_xor<>>) return __builtin_reduce_xor(v.raw());
#endif
    T r = v[0];
    for (int i = 1; i < V::size(); ++i) r = static_cast<T>(op(r, v[i]));
    return r;
}
template <class T, int N> inline bool any_of(const mask<T, N>& m) {
    using L = typename mask<T, N>::lane;
    return reduce(vec<L, N>::from(m.raw()), std::bit_or<>{}) != 0;
}
template <class T, int N> inline bool none_of(const mask<T, N>& m) { return !any_of(m); }
template <class T, int N> inline bool all_of(const mask<T, N>& m) { return !any_of(!m); }

// The first elements of a range of at least so many.
template <class V, class U> inline V unchecked_load(const U* from, std::ptrdiff_t, flags = {}) {
    typename vec<U, V::size()>::type of;
    std::memcpy(&of, from, sizeof of);
    if constexpr (std::is_same_v<U, typename V::value_type>) return V::from(of);
    else return V(vec<U, V::size()>::from(of));
}
template <class T, int N, class U> inline void unchecked_store(const vec<T, N>& v, U* to, std::ptrdiff_t, flags = {}) {
    if constexpr (std::is_same_v<U, T>) std::memcpy(to, &v.raw(), sizeof(T) * N);
    else {
        const vec<U, N> cut(v);
        std::memcpy(to, &cut.raw(), sizeof(U) * N);
    }
}

} // namespace vsim_simd
#endif

namespace vsim_rt {
// The products of whole numbers of 16 bits, in lanes of 64. Only some processors multiply lanes of 64 bits by one
// instruction, and only from SSE4.1 on, so elsewhere the products are made in 32 bits, where they fit too.
template <class V, class A, class B> inline V products(const A& a, const B& b) {
    using T = typename A::value_type;
    constexpr int N = int(V::size());
    static_assert(sizeof(T) == 2 && std::is_same_v<T, typename B::value_type> && sizeof(typename V::value_type) == 8);
#if defined(__SSE4_1__)
    using Lanes = vsim_simd::vec<std::conditional_t<std::is_signed_v<T>, int64_t, uint64_t>, N>;
#else
    using Lanes = vsim_simd::vec<std::conditional_t<std::is_signed_v<T>, int32_t, uint32_t>, N>;
#endif
    return V(Lanes(a) * Lanes(b));
}
} // namespace vsim_rt
#endif
