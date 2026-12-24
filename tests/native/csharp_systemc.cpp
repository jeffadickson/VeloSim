// Program around csharp_systemc.sv. Vplain has the default pins and Vpins the SystemC integer pins.
#include "Vplain.h"
#include "Vpins.h"
#include <cstring>
#include <string>
#include <sys/wait.h>
#include <systemc.h>
#include <type_traits>
#include <unistd.h>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

template <class Pin, class T> constexpr bool carries = std::is_same_v<typename Pin::data_type, T>;
static_assert(carries<decltype(Vplain::clk), bool> && carries<decltype(Vplain::narrow), uint32_t>);
static_assert(carries<decltype(Vplain::quad), uint64_t> && carries<decltype(Vplain::wide), sc_bv<100>>);
static_assert(carries<decltype(Vplain::number), double> && carries<decltype(Vplain::single), double>);
static_assert(carries<decltype(Vpins::clk), sc_uint<1>> && carries<decltype(Vpins::narrow), sc_uint<5>>);
static_assert(carries<decltype(Vpins::quad), sc_uint<40>> && carries<decltype(Vpins::wide), sc_biguint<100>>);

// One signal for each pin of the module.
template <class Module> struct Bench {
    template <class Pin> using signal = sc_signal<typename Pin::data_type>;
    Module dut;
#define PIN(name) signal<decltype(Module::name)> name{#name}
    PIN(clk); PIN(narrow); PIN(half); PIN(quad); PIN(wide); PIN(number); PIN(single); PIN(bad);
    PIN(narrow_o); PIN(half_o); PIN(quad_o); PIN(wide_o); PIN(number_o); PIN(single_o); PIN(lowest); PIN(phase); PIN(count); PIN(first);
#undef PIN
    signal<std::remove_reference_t<decltype(Module::rows[0][0])>> rows[3][2], rows_o[3][2];
    signal<std::remove_reference_t<decltype(Module::nibbles[0])>> nibbles[4];
    explicit Bench(const char* name) : dut(name) {
#define BIND(name) dut.name(name)
        BIND(clk); BIND(narrow); BIND(half); BIND(quad); BIND(wide); BIND(number); BIND(single); BIND(bad);
        BIND(narrow_o); BIND(half_o); BIND(quad_o); BIND(wide_o); BIND(number_o); BIND(single_o); BIND(lowest); BIND(phase); BIND(count); BIND(first);
#undef BIND
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j) { dut.rows[i][j](rows[i][j]); dut.rows_o[i][j](rows_o[i][j]); }
        for (int i = 0; i < 4; ++i) dut.nibbles[i](nibbles[i]);
    }
    int run(const char* waves) {
        VerilatedVcdSc file;
        CHECK(!dut.modelp()); // Nothing runs before the simulation does.
        narrow = 21;
        sc_start(SC_ZERO_TIME);
        CHECK(first.read() == 21 && narrow_o.read() == 22);
        const uint64_t start = sc_time_stamp().value();
        dut.trace(&file, 99);
        file.open(waves);
        narrow = 31; half = 0x1234; quad = (uint64_t{1} << 40) - 1; number = 1.25; single = 0.5;
        sc_bv<100> bits = 0;
        bits[0] = 1; bits[64] = 1; bits[99] = 1;
        typename decltype(wide)::value_type w;
        w = bits;
        wide = w;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j) rows[i][j] = static_cast<unsigned>(10 * i + j + 1);
        nibbles[0] = 9; nibbles[3] = 4;
        sc_start(1, SC_NS);
        CHECK(narrow_o.read() == 0 && half_o.read() == (0x1234 ^ 0x8001) && quad_o.read() == (uint64_t{1} << 40) - 2);
        const sc_bv<100> moved(wide_o.read());
        CHECK(moved[99] == '1' && moved[98] == '1' && moved[63] == '1' && moved[0] == '0' && moved[64] == '0');
        CHECK(number_o.read() == 2.5 && single_o.read() == 0.5);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j) CHECK(rows_o[i][j].read() == static_cast<unsigned>(10 * (2 - i) + (1 - j) + 1));
        CHECK(lowest.read() == 9);
        // An array element alone has to wake the model, also while a delay is pending.
        rows[0][0] = 77;
        sc_start(1, SC_NS);
        CHECK(rows_o[2][1].read() == 77 && phase.read() == 0);
        for (int edge = 0; edge < 4; ++edge) {
            clk = edge % 2 == 0;
            sc_start(1, SC_NS);
        }
        CHECK(count.read() == 2 && phase.read() == 0); // 6 ns
        sc_start(sc_time(999, SC_PS));
        CHECK(phase.read() == 0);
        sc_start(sc_time(2, SC_PS));
        CHECK(phase.read() == 1);
        sc_start(4, SC_NS);
        CHECK(phase.read() == 1);
        sc_start(1, SC_NS);
        CHECK(phase.read() == 2 && !dut.eventsPending());
        file.close();
        std::FILE* in = std::fopen(waves, "r");
        CHECK(in);
        std::vector<uint64_t> times;
        char line[256];
        while (std::fgets(line, sizeof line, in))
            if (line[0] == '#') times.push_back(std::strtoull(line + 1, nullptr, 10) - start);
        std::fclose(in);
        CHECK((times == std::vector<uint64_t>{0, 1000, 2000, 3000, 4000, 5000, 7000, 12000}));
        bool pin = false;
        for (sc_object* child : dut.get_child_objects()) pin |= !std::strcmp(child->basename(), "clk");
        CHECK(pin);
        return 0;
    }
};

int sc_main(int argc, char** argv) {
    sc_set_time_resolution(1, argc > 1 && !std::strcmp(argv[1], "resolution") ? SC_NS : SC_PS);
    VerilatedContext context;
    if (argc > 1 && !std::strcmp(argv[1], "pins")) {
        Bench<Vpins> bench("pins");
        if (bench.run("pins.vcd")) return 1;
        bench.dut.final();
        return 7;
    }
    Bench<Vplain> bench("plain");
    if (argc > 1) {
        sc_start(SC_ZERO_TIME);
        if (!std::strcmp(argv[1], "stop")) bench.bad = true;
        sc_start(1, SC_NS);
        return 0; // A failed design must not get here.
    }
    if (bench.run("plain.vcd")) return 1;
    bench.dut.final();
    // One program can hold only one simulation, so the others run in processes of their own.
    const std::pair<const char*, int> cases[] = {{"pins", 7}, {"stop", 1}, {"resolution", 1}};
    for (const auto& [name, expected] : cases) {
        int status = 0;
        std::fflush(nullptr);
        const pid_t child = fork();
        if (child == 0) {
            if (expected == 1 && !std::freopen("/dev/null", "w", stdout)) _exit(99);
            execl(argv[0], argv[0], name, nullptr);
            _exit(98);
        }
        CHECK(child > 0 && waitpid(child, &status, 0) == child);
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == expected);
    }
    std::printf("SYSTEMC_OK\n");
    return 0;
}
