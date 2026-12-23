// Exercise the runtime primitive used by wide casts in C#-generated models.
// Check each bit independently, including padding, the partial top byte
// and unchanged storage beyond the destination. Counted strings can contain NUL.
#include "velosim_verilated.hpp"

int main() {
    std::mt19937 rng(552001);
    constexpr uint64_t sentinel = 0xababababababababULL;
    for (unsigned width = 0; width <= 257; ++width) {
        for (size_t length = 0; length <= 40; ++length) {
            std::string value(length, '\0');
            for (auto& c : value) c = static_cast<char>(rng() & 255);
            std::array<uint64_t, 6> words;
            words.fill(sentinel);
            vsim_rt::sv_str_to_words(value, words.data(), width);
            const auto count = (width + 63) / 64;
            if (words[count] != sentinel) {
                std::fprintf(stderr, "write beyond width=%u length=%zu\n", width, length);
                return 1;
            }
            for (unsigned bit = 0; bit < count * 64; ++bit) {
                const bool expected = bit < width && bit / 8 < length &&
                    (static_cast<unsigned char>(value[length - 1 - bit / 8]) & (1u << (bit % 8)));
                const bool actual = (words[bit / 64] >> (bit % 64)) & 1u;
                if (actual != expected) {
                    std::fprintf(stderr, "seed=552001 width=%u length=%zu bit=%u\n", width, length, bit);
                    return 1;
                }
            }
        }
    }
    std::puts("STRING_WORDS_OK");
}
