// VSIM-M10-QUAL-267. Compile against the header generated from
// tests/native/csharp_slices.sv. The oracle visits existing indices
// individually, without deriving a clipped interval or doing bound arithmetic.
#include "Vt.h"
#include <cstdint>
#include <cstdio>
#include <deque>
#include <limits>
#include <vector>

int main() {
    using Queue = std::deque<int>;
    std::vector<int64_t> limits{std::numeric_limits<int64_t>::min(),
                                std::numeric_limits<int64_t>::max()};
    for (int k = -3; k <= 11; ++k) limits.push_back(k);
    int reads = 0, stores = 0;
    for (int size = 0; size <= 8; ++size) {
        Queue source;
        for (int i = 0; i < size; ++i) source.push_back(100 + i);
        for (auto lo : limits) for (auto hi : limits) {
            Queue expected;
            for (int i = 0; i < size; ++i)
                if (lo <= i && i <= hi) expected.push_back(source[i]);
            if (Vt::vsim_q_slice(source, lo, hi) != expected) {
                std::fprintf(stderr, "read mismatch size=%d lo=%lld hi=%lld\n",
                             size, static_cast<long long>(lo), static_cast<long long>(hi));
                return 1;
            }
            ++reads;
            Queue values;
            for (int length = 0; length <= 9; ++length) {
                Queue actual = source, original = source;
                Vt::vsim_q_store(actual, lo, hi, values);
                int used = 0;
                for (int i = 0; i < size; ++i)
                    if (lo <= i && i <= hi && used < length) original[i] = values[used++];
                if (actual != original) {
                    std::fprintf(stderr, "store mismatch size=%d lo=%lld hi=%lld length=%d\n",
                                 size, static_cast<long long>(lo), static_cast<long long>(hi), length);
                    return 2;
                }
                ++stores;
                values.push_back(-length - 1);
            }
        }
    }
    std::printf("QUEUE_INTERVALS_OK reads=%d stores=%d\n", reads, stores);
}
