#include "../../native/rtl/runtime.h"
#include "../../native/rtl/thread_pool.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace vsrtl;

static void check(bool b, const char* msg) {
    if (!b) {
        std::cerr << "cpp26_simd_tests failure: " << msg << "\n";
        std::abort();
    }
}

// Compile-time constexpr verification of C++26 features and Bits/w4 primitives.
static_assert(add_sat<uint64_t>(UINT64_MAX - 2, 10) == UINT64_MAX);
static_assert(sub_sat<uint64_t>(3, 10) == 0);
static_assert(add_sat<int32_t>(INT32_MAX - 1, 5) == INT32_MAX);
static_assert(sub_sat<int32_t>(INT32_MIN + 1, 5) == INT32_MIN);
static_assert(to_underlying(NetKind::Tri1) == 4);
static_assert((Bits(0xF0ULL, 0x0FULL, 0xAAULL, 0x55ULL) & Bits(0xFFULL, 0x01ULL, 0xF0ULL, 0x0FULL)) ==
              Bits(0xF0ULL, 0x01ULL, 0xA0ULL, 0x05ULL));
static_assert(bool(Bits(0ULL, 0ULL, 1ULL, 0ULL)));
static_assert(!bool(Bits(0ULL, 0ULL, 0ULL, 0ULL)));
static_assert(w4::countones(w4::lit(0xA5ULL, 0x01ULL), 0xFFULL).a == 3ULL);
static_assert(w4::onehot(w4::lit(0x08ULL, 0ULL), 0xFFULL).a == 1ULL);
static_assert(w4::onehot(w4::lit(0x09ULL, 0ULL), 0xFFULL).a == 0ULL);
static_assert(w4::onehot0(w4::lit(0x00ULL, 0ULL), 0xFFULL).a == 1ULL);
static_assert(w4::clog2(w4::lit(9ULL, 0ULL), 0xFFULL).a == 4ULL);
static_assert(w4::clog2(w4::lit(8ULL, 0ULL), 0xFFULL).a == 3ULL);
static_assert(w2::onehot(0x08ULL, 8) == 1ULL);
static_assert(w2::onehot(0x09ULL, 8) == 0ULL);
static_assert(w2::clog2(9ULL, 8) == 4ULL);
static_assert(w2::clog2(8ULL, 8) == 3ULL);
static_assert(!simd::backend_name().empty());
static_assert(simd::native_u64_lanes() >= 1);

int main() {
    // 1. Runtime SIMD-accelerated vsrtl::Bits bitwise & bool checks across all limbs.
    {
        Bits a(0x123456789abcdef0ULL, 0xfedcba9876543210ULL, 0xaaaaaaaaaaaaaaaaULL, 0x5555555555555555ULL);
        Bits b(0x0f0f0f0f0f0f0f0fULL, 0xf0f0f0f0f0f0f0f0ULL, 0x00ff00ff00ff00ffULL, 0xff00ff00ff00ff00ULL);
        Bits an = ~a, aa = a & b, ao = a | b, ax = a ^ b;
        for (int i = 0; i < Bits::kLimbs; ++i) {
            check(an.limb[i] == ~a.limb[i], "Bits ~ limb mismatch");
            check(aa.limb[i] == (a.limb[i] & b.limb[i]), "Bits & limb mismatch");
            check(ao.limb[i] == (a.limb[i] | b.limb[i]), "Bits | limb mismatch");
            check(ax.limb[i] == (a.limb[i] ^ b.limb[i]), "Bits ^ limb mismatch");
        }
        check(bool(a), "Bits bool true");
        check(!bool(Bits(0ULL)), "Bits bool false");
        check(bool(Bits(0ULL, 0ULL, 0ULL, 1ULL)), "Bits high-limb bool true");
    }

    // 2. SmallBuffer (std::inplace_vector in C++26) & MemLog::clear() boundary checks.
    {
        detail::SmallBuffer<int, 4> sb;
        check(sb.empty() && sb.size() == 0, "SmallBuffer initial");
        for (int i = 0; i < 4; ++i) check(sb.try_push_back(i * 10), "SmallBuffer push");
        check(!sb.try_push_back(99), "SmallBuffer full reject");
        check(sb.size() == 4 && sb[3] == 30, "SmallBuffer values");
        sb.clear();
        check(sb.empty(), "SmallBuffer clear");

        MemLog<2> ml;
        ml.push(0, 8, lit(0ULL, 8), lit(1ULL, 8), 8);
        ml.push(0, 8, lit(1ULL, 8), lit(2ULL, 8), 8);
        ml.push(0, 8, lit(2ULL, 8), lit(3ULL, 8), 8);
        ml.clear();
        check(ml.inline_buf.empty() && ml.overflow.empty(), "MemLog clear");

        w64::MemLog64<2> ml64;
        ml64.push(0, 8, w64::lit(0ULL, 8), w64::lit(1ULL, 8), 8);
        ml64.push(0, 8, w64::lit(1ULL, 8), w64::lit(2ULL, 8), 8);
        ml64.push(0, 8, w64::lit(2ULL, 8), w64::lit(3ULL, 8), 8);
        ml64.clear();
        check(ml64.inline_buf.empty() && ml64.overflow.empty(), "MemLog64 clear");

        w2::MemLog2<2> ml2;
        ml2.push(0, 8, 0ULL, 1ULL, 8);
        ml2.push(0, 8, 1ULL, 2ULL, 8);
        ml2.push(0, 8, 2ULL, 3ULL, 8);
        ml2.clear();
        check(ml2.inline_buf.empty() && ml2.overflow.empty(), "MemLog2 clear");

        w4::MemLog4<2> ml4;
        ml4.push(0, 8, w4::lit(0ULL), w4::lit(1ULL), 0xFFULL);
        ml4.push(0, 8, w4::lit(1ULL), w4::lit(2ULL), 0xFFULL);
        ml4.push(0, 8, w4::lit(2ULL), w4::lit(3ULL), 0xFFULL);
        ml4.clear();
        check(ml4.buf.empty() && ml4.overflow.empty(), "MemLog4 clear");
    }

    // 3. Exhaustive 16-entry IEEE 4-state truth table check for vsrtl::simd::w4_bit_binary_batch & w4_add_sub_batch.
    {
        // Four-state encoding: 0=(0,0), 1=(1,0), Z=(0,1), X=(1,1)
        constexpr uint64_t states_a[4] = {0ULL, 1ULL, 0ULL, 1ULL};
        constexpr uint64_t states_b[4] = {0ULL, 0ULL, 1ULL, 1ULL};
        constexpr size_t N = 19; // Odd size to exercise SIMD vector chunks + scalar tail.
        uint64_t aa[N]{}, ab[N]{}, ba[N]{}, bb[N]{}, ra[N]{}, rb[N]{};
        for (int w : {1, 7, 17, 63, 64}) {
            const uint64_t m = mask64_unchecked(w);
            for (size_t i = 0; i < N; ++i) {
                const uint64_t pa = states_a[i % 4] ? m : 0ULL;
                const uint64_t pb = states_b[i % 4] ? m : 0ULL;
                const uint64_t qa = states_a[(i / 4) % 4] ? m : 0ULL;
                const uint64_t qb = states_b[(i / 4) % 4] ? m : 0ULL;
                aa[i] = (pa ^ (0x5a5a5a5a5a5a5a5aULL * (i + 1))) & m;
                ab[i] = pb & ((i % 3 == 0) ? m : (0x0f0f0f0f0f0f0f0fULL & m));
                ba[i] = (qa ^ (0x3c3c3c3c3c3c3c3cULL * (i + 3))) & m;
                bb[i] = qb & ((i % 5 == 0) ? m : (0xf0f0f0f0f0f0f0f0ULL & m));
            }
            for (int op = 0; op < 3; ++op) {
                simd::w4_bit_binary_batch(aa, ab, ba, bb, ra, rb, N, op, m);
                for (size_t i = 0; i < N; ++i) {
                    const w4::W4 exp = w4::bbin(w4::W4{aa[i], ab[i]}, w4::W4{ba[i], bb[i]}, m, op);
                    check(ra[i] == exp.a && rb[i] == exp.b, "w4_bit_binary_batch mismatch");
                }
            }
            for (bool sub : {false, true}) {
                simd::w4_add_sub_batch(aa, ab, ba, bb, ra, rb, N, sub, m);
                for (size_t i = 0; i < N; ++i) {
                    const w4::W4 exp = w4::arith(w4::W4{aa[i] & m, ab[i] & m}, w4::W4{ba[i] & m, bb[i] & m}, m, sub);
                    check(ra[i] == exp.a && rb[i] == exp.b, "w4_add_sub_batch mismatch");
                }
            }
        }
    }

    // 4. ThreadPool with std::jthread + kCacheLineSize.
    {
        ThreadPool pool(4);
        std::array<uint64_t, 64> out{};
        pool.parallel_for(out.size(), [&](size_t idx) { out[idx] = idx * idx + 7; });
        for (size_t i = 0; i < out.size(); ++i) check(out[i] == i * i + 7, "ThreadPool parallel_for");
    }

    std::cout << "CPP26_SIMD_OK std=" << kCppStandard << " backend=" << simd::backend_name()
              << " lanes=" << simd::native_u64_lanes() << "\n";
    return 0;
}
