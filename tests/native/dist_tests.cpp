// Exact domain checks and seeded frequency tests for the native dist sampler.
#include "velosim_verilated.hpp"

int main() {
    using namespace vsim_rt;
    std::mt19937_64 rng(2238);
    int64_t result = -77;
    auto rejected = [&](std::initializer_list<DistItem> terms, DistStatus status) {
        auto before = rng;
        return draw_dist(rng, terms, result) == status && before == rng && result == -77;
    };
    if (!rejected({}, DistStatus::invalid) ||
        !rejected({{0, 0, 0, true}}, DistStatus::no_mass) ||
        !rejected({{3, 2, 1, false}}, DistStatus::invalid) ||
        !rejected({{0, 2, -1, true}}, DistStatus::invalid) ||
        !rejected({{0, 1, 1LL << 32, false}}, DistStatus::invalid) ||
        !rejected({{INT64_MIN, 1, 1, false}}, DistStatus::invalid) ||
        !rejected({{0, INT64_MAX, 1, false}}, DistStatus::invalid) ||
        !rejected({{INT32_MIN, UINT32_MAX, 1, false}}, DistStatus::invalid) ||
        !rejected({{1, 4, 0, false}, {0, 1, 1, true}}, DistStatus::overlap) ||
        !rejected({{0, UINT32_MAX, UINT32_MAX, false}, {-2, -1, UINT32_MAX, false}},
                  DistStatus::overflow)) return 1;

    // Equal item weights over one and three values yield probabilities
    // 1/4 and 1/2 for the singleton under := and :/ respectively.
    for (bool shared : {false, true}) {
        int bins[4]{};
        auto replay = rng;
        for (int i = 0; i < 60000; ++i) {
            const std::initializer_list<DistItem> terms = {
                {-9, -4, 0, false}, {-3, -3, 1, false}, {-2, 0, 1, shared}, {1, 1, 0, true}};
            int64_t again = 0;
            if (draw_dist(rng, terms, result) != DistStatus::selected ||
                draw_dist(replay, terms, again) != DistStatus::selected ||
                result != again || result < -3 || result > 0) return 2;
            ++bins[result + 3];
        }
        for (int i = 0; i < 4; ++i) {
            const int expected = shared ? (i ? 10000 : 30000) : 15000;
            if (std::abs(bins[i] - expected) > 800) return 3;
        }
    }
    // The caller can change weights between draws without rebuilding a table.
    for (int i = 0; i < 4096; ++i) {
        int64_t w = i & 1;
        if (draw_dist(rng, {{0, 0, w, false}, {UINT32_MAX, UINT32_MAX, 1-w, true}}, result)
            != DistStatus::selected || result != (w ? 0 : UINT32_MAX)) return 4;
    }
    return 0;
}
