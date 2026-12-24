#include "Vt.h"
#include <array>
#include <cstdint>
#include <cstdio>

// Independent base-2^32 repeated multiplication. The multiplier is a
// byte, so each partial product and carry fits in an unsigned 64-bit word.
int main() {
    Vt model;
    for (unsigned b = 0; b < 256; ++b) {
        std::array<uint32_t, 4> words{1};
        unsigned signedResult = 1;
        for (unsigned e = 0; e < 256; ++e) {
            model.base = b;
            model.exponent = e;
            model.upper = 1;
            model.eval();
            const auto low = (uint64_t(words[1]) << 32) | words[0];
            const auto high = (uint64_t(words[3]) << 32) | words[2];
            // Every odd unit modulo 2^64 raised to 2^64 equals one.
            // Even bases are zero modulo 2^64 at that exponent. Only
            // the parity output sees the extra high bit.
            const auto reciprocal = e < 128 ? signedResult :
                b == 1 ? 1u : b == 255 ? ((e & 1) ? 255u : 1u) : 0u;
            // Nonzero high count bits must not wrap the shift amount.
            if (model.shifted != 0 || model.arith != (b >= 128 ? 255 : 0) ||
                model.selected != ((0x1234u >> (b & 7)) & 255) ||
                model.signed_power_bits != reciprocal) return 2;
            if (model.lo != low || model.hi != high || model.narrow != (low & 255) ||
                model.reciprocal != reciprocal || model.parity != ((b & 1) ? low : 0)) {
                std::fprintf(stderr, "power mismatch base=%u exponent=%u\n", b, e);
                return 1;
            }
            model.upper = 0;
            model.eval();
            const auto distance = e < 8 ? e : 8;
            const int extended = b >= 128 ? int(b) - 256 : int(b);
            if (model.shifted != ((b << distance) & 255) ||
                model.arith != ((extended >> distance) & 255)) return 3;
            uint64_t carry = 0;
            for (auto& word : words) {
                const uint64_t product = uint64_t(word) * b + carry;
                word = static_cast<uint32_t>(product);
                carry = product >> 32;
            }
            signedResult = (signedResult * b) & 255;
        }
    }
    return 0;
}
