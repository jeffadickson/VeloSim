// A test program for velosim-gpu-model without a model: arithmetic of all widths, memory of all kinds, loops with several ends,
// calls through pointers, functions that call themselves, maps, sorting and memory that is given back.
#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <type_traits>
#include <vector>

struct VerilatedContext {
    bool gotFinish() const { return false; }
    bool gotError() const { return false; }
    void time(uint64_t t) { now = t; }
    uint64_t now = 0;
};

struct Shape {
    virtual ~Shape() = default;
    virtual uint64_t area(uint32_t x) const = 0;
};
struct Square : Shape {
    explicit Square(uint32_t s) : side(s) {}
    uint64_t area(uint32_t x) const override { return uint64_t{side} * side + x; }
    uint32_t side;
};
struct Line : Shape {
    uint64_t area(uint32_t x) const override { return ~uint64_t{x}; }
};

inline constexpr uint16_t kTable[] = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5, 8, 9, 7, 9, 65535};

struct Ops {
    explicit Ops(VerilatedContext*) {
        shapes.push_back(std::make_unique<Square>(7));
        shapes.push_back(std::make_unique<Line>());
        for (uint32_t i = 0; i < 40; ++i) small[i % 7] = i;
    }
    bool _aborted = false;
    bool eventsPending() const { return false; }
    uint64_t nextTimeSlot() const { return 0; }

    uint8_t a = 0, clk = 0;
    uint16_t b = 0;
    uint32_t c = 0;
    uint64_t d = 0, e = 0, sum = 0;
    unsigned __int128 wide = 1;
    uint8_t bytes[37] = {};
    std::map<uint32_t, uint32_t> small;
    std::vector<std::unique_ptr<Shape>> shapes;
    std::deque<uint32_t> queue;

    void mix(uint64_t v) { sum = (sum ^ v) * 0x100000001b3ull + (sum >> 47); }
    template <class T> [[gnu::noinline]] void all(T x, T y) {
        using S = std::make_signed_t<T>;
        const S sx = static_cast<S>(x), sy = static_cast<S>(y);
        const unsigned bits = sizeof(T) * 8, by = static_cast<unsigned>(y) % bits;
        mix(static_cast<T>(x + y)); mix(static_cast<T>(x - y)); mix(static_cast<T>(x * y));
        if (y) { mix(static_cast<T>(x / y)); mix(static_cast<T>(x % y)); }
        if (y && !(sy == -1)) { mix(static_cast<T>(sx / sy)); mix(static_cast<T>(sx % sy)); }
        mix(static_cast<T>(x << by)); mix(static_cast<T>(x >> by)); mix(static_cast<T>(sx >> by));
        mix(static_cast<uint64_t>(sx)); mix(x < y); mix(sx < sy); mix(x == y);
        mix(static_cast<T>(std::min(sx, sy))); mix(static_cast<T>(std::max(x, y)));
        mix(static_cast<uint64_t>(std::popcount(x))); mix(static_cast<uint64_t>(std::countl_zero(x))); mix(static_cast<uint64_t>(std::countr_zero(x)));
        mix(std::rotl(x, static_cast<int>(by))); mix(std::rotr(x, 5)); mix(static_cast<T>(x >> 3)); mix(static_cast<T>(x << 7));
    }
    [[gnu::noinline]] static uint32_t deep(uint32_t n) { return n < 2 ? n : deep(n / 2) * 3 + deep(n - n / 2 - 1); }

    void eval() {
        if (!clk) return;
        all<uint8_t>(a, static_cast<uint8_t>(b)); all<uint16_t>(b, static_cast<uint16_t>(c)); all<uint32_t>(c, static_cast<uint32_t>(d)); all<uint64_t>(d, e);
        all<uint64_t>(d, c & 15); all<uint64_t>(e, uint64_t{1} << (a & 63));
        const auto s = static_cast<__int128>(wide);
        wide = wide * ((static_cast<unsigned __int128>(d) << 64 | e) | 1) + a;
        wide ^= static_cast<unsigned __int128>(s >> (b % 128)) ^ wide << (c % 128) ^ wide >> 33;
        mix(static_cast<uint64_t>(wide)); mix(static_cast<uint64_t>(wide >> 64));
        if (e) mix(static_cast<uint64_t>(wide % e));
        mix(s < static_cast<__int128>(wide));

        // Memory that isn't aligned, and tables
        std::memcpy(bytes + a % 29, &d, 8);
        std::memmove(bytes + 3, bytes + b % 9, 20);
        uint32_t part;
        std::memcpy(&part, bytes + b % 33, 4);
        mix(part); mix(kTable[a & 15]);

        // Loops that end in several ways
        uint32_t steps = 0;
        for (uint32_t i = c % 50; i < 60; ++i) {
            if (i % 11 == a % 11) continue;
            for (uint32_t k = 0; k < 6; ++k) { if ((i * k + b) % 13 == 5) goto out; steps += k ^ i; }
            if (steps > 400) break;
        }
        steps ^= 0x55;
    out:
        mix(steps);
        switch (a % 6) { case 0: mix(d); [[fallthrough]]; case 1: mix(e + 1); break; case 2: mix(~d); break; case 4: mix(7); break; default: mix(a); }

        mix(shapes[a & 1]->area(b));
        shapes[b & 1] = c & 1 ? std::unique_ptr<Shape>(new Square(b)) : std::unique_ptr<Shape>(new Line);
        mix(deep(a % 4));

        small[b % 60] = c;
        small.erase(a % 60);
        if (const auto at = small.lower_bound(c % 60); at != small.end()) mix(at->first * uint64_t{31} + at->second);
        uint32_t order = 0;
        for (const auto& [k, v] : small) mix(k ^ v ^ ++order);
        if (!small.empty()) mix(std::prev(small.end())->first);

        queue.push_back(c);
        if (queue.size() > 12) queue.pop_front();
        std::vector<uint32_t> sorted(queue.begin(), queue.end());
        std::ranges::sort(sorted);
        for (const uint32_t v : sorted) mix(v);
        mix(std::ranges::count_if(sorted, [&](uint32_t v) { return v > c; }));
    }
};

struct Ports {
    using Model = Ops;
    static constexpr unsigned clocks = 1;
    static void clock(Model& m, unsigned, bool v) { m.clk = v; }
    static void reset(Model&, bool) {}
    template <class Seed> static void seed(Model&, Seed) {}
    template <class Random> static void drive(Model& m, Random& r) {
        r.template bits<8>(m.a); r.template bits<16>(m.b); r.template bits<32>(m.c); r.template bits<64>(m.d); r.template bits<64>(m.e);
    }
    template <class Hash> static void sample(const Model& m, Hash& h) { h.add(m.sum); }
    template <class Any> static bool failed(const Model& m, Any) { return (m.sum & 1023) == 5; }
    static uint32_t count(const Model& m) { return m.a; }
    static uint32_t keep(const Model&, unsigned n) { return n; }
};
#include "velosim_gpu_test.hpp"
