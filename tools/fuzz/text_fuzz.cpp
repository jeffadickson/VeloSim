// The text side of the models' runtime (velosim_verilated.hpp): numbers in every radix, $display and $sformatf,
// $sscanf, $readmemh and values that a VPI program writes as text. Built as FUZZ_DOMAIN 6.
#include "velosim_verilated.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>

using namespace vsim_rt;
namespace {
void require(bool ok, const char* what, const std::string& got = "", const std::string& want = "") {
    if (ok) return;
    std::fprintf(stderr, "FUZZ_WRONG_VALUE domain=%d operation=%s got='%s' expected='%s'\n", FUZZ_DOMAIN, what, got.c_str(), want.c_str());
    std::abort();
}
struct Input {
    const uint8_t* data; size_t size, pos = 0;
    uint8_t byte() { return pos < size ? data[pos++] : 0; }
    std::string text(size_t most) { std::string s; const size_t n = std::min(most, size_t{byte()}); while (s.size() < n && pos < size) s += static_cast<char>(byte()); return s; }
};

// Decimal digits by doubling, which shares nothing with the long divisions of the runtime.
std::string decimal(const std::string& bits) {
    std::string d = "0"; // least significant first
    for (char b : bits) {
        int carry = b == '1';
        for (char& c : d) { const int v = (c - '0') * 2 + carry; c = static_cast<char>('0' + v % 10); carry = v / 10; }
        if (carry) d += '1';
    }
    std::ranges::reverse(d);
    return d;
}
std::string radix(std::string bits, unsigned group) {
    bits.insert(0, (group - bits.size() % group) % group, '0');
    std::string r;
    for (size_t i = 0; i < bits.size(); i += group) { unsigned v = 0; for (unsigned k = 0; k < group; ++k) v = v * 2 + (bits[i + k] == '1'); r += "0123456789abcdef"[v]; }
    return r;
}
std::string short_form(const std::string& s) { const size_t i = s.find_first_not_of('0'); return i == s.npos ? "0" : s.substr(i); }
std::string negated(std::string bits) {
    bool carry = true;
    for (size_t i = bits.size(); i-- > 0;) { const bool b = (bits[i] == '0') != carry; carry = carry && bits[i] == '0'; bits[i] = b ? '1' : '0'; }
    return bits;
}

struct Number { std::string bits; std::vector<uint64_t> words; unsigned width; };
Number number(Input& in) {
    Number n;
    n.width = 1 + (in.byte() | (in.byte() & 1) << 8) % 300;
    const uint8_t fill = in.byte();
    n.words.assign((n.width + 63) / 64, 0);
    for (unsigned i = 0; i < n.width; ++i) n.bits += '0';
    for (unsigned i = 0; i < n.width; i += 8) {
        const uint8_t b = fill % 4 == 0 ? 255 : fill % 4 == 1 ? 0 : in.byte();
        for (unsigned k = 0; k < 8 && i + k < n.width; ++k) if ((b >> k) & 1) n.bits[n.width - 1 - i - k] = '1';
    }
    if (fill % 8 < 2) { char& c = n.bits[in.byte() % n.width]; c = c == '0' ? '1' : '0'; }
    for (unsigned i = 0; i < n.width; ++i) if (n.bits[n.width - 1 - i] == '1') n.words[i / 64] |= uint64_t{1} << (i % 64);
    return n;
}
FmtArg arg(const Number& n, bool is_signed) { return n.width <= 64 ? FmtArg::u64(n.words[0], n.width, is_signed) : FmtArg::wide_own(n.words.data(), n.width, is_signed); }

void numbers(Input& in) {
    const Number n = number(in);
    const bool negative = n.bits[0] == '1';
    const std::string plain = decimal(n.bits), with_sign = negative ? "-" + decimal(negated(n.bits)) : plain;
    const auto shows = [&](const char* format, bool is_signed, const std::string& want) {
        const std::string display = sv_print_s(false, 'd', {FmtArg::str(format), arg(n, is_signed)});
        require(display == want, format, display, want);
        const std::string sformatf = sv_format_str({FmtArg::str(format), arg(n, is_signed)});
        require(sformatf == want, format, sformatf, want);
    };
    shows("%0d", false, plain); shows("%0d", true, with_sign);
    shows("%h", false, radix(n.bits, 4)); shows("%o", true, radix(n.bits, 3)); shows("%b", false, n.bits);
    shows("%0h", false, short_form(radix(n.bits, 4))); shows("%0b", false, short_form(n.bits));

    // Reading the text back gives the same bits, also into a wider or narrower variable.
    for (const auto& [format, text] : {std::pair{"%d", plain}, {"%d", with_sign}, {"%h", radix(n.bits, 4)}, {"%o", radix(n.bits, 3)}, {"%b", n.bits}}) {
        std::vector<ScanOut> outs(1);
        const std::string line = " " + text + " rest";
        ScanSrc from; from.s = &line;
        require(sv_scan(from, format, {n.width}, outs) == 1 && outs[0].set, "scan count", line);
        require(outs[0].w == n.words, "scan value", text);
    }
    // A VPI program writes and reads the value in each format.
    std::vector<uint64_t> a(n.words.size()), b(n.words.size());
    std::string states = n.bits;
    const bool unknown = in.byte() % 2;
    if (unknown) for (char& c : states) { const uint8_t s = in.byte(); if (s < 40) c = s % 2 ? 'x' : 'z'; }
    // Values of up to 64 bits are stored in the smallest type that holds them.
    View view; view.ptr = a.data(); view.b_ptr = b.data(); view.width = n.width; view.sgn = in.byte() % 2;
    s_vpi_value value; value.format = vpiBinStrVal; value.value.str = states.data();
    require(put_value(view, &value), "put binary");
    get_value(view, &value); require(value.value.str == states, "get binary", value.value.str, states);
    if (states == n.bits) {
        const std::string& number = view.sgn ? with_sign : plain;
        for (const auto& [kind, text] : {std::pair{vpiDecStrVal, number}, {vpiHexStrVal, radix(n.bits, 4)}, {vpiOctStrVal, radix(n.bits, 3)}}) {
            value.format = kind; get_value(view, &value); require(value.value.str == text, "get text", value.value.str, text);
            std::ranges::fill(a, 0); std::string copy = text; value.value.str = copy.data();
            require(put_value(view, &value), "put text", text);
            value.format = vpiBinStrVal; get_value(view, &value); require(value.value.str == states, "put text", value.value.str, states);
        }
    }
}

// Fields with a width limit that follow each other without a space, some of them skipped by %*.
void fields(Input& in) {
    std::string format, line;
    std::vector<uint32_t> widths; std::vector<uint64_t> values;
    for (unsigned i = 0, n = 1 + in.byte() % 6; i < n; ++i) {
        const uint8_t how = in.byte();
        const bool skipped = how & 1, last = how & 2;
        uint64_t value = 0;
        format += skipped ? "%*" : "%";
        if (how & 4) { const char c = static_cast<char>('!' + in.byte() % 90); format += 'c'; line += c; value = static_cast<unsigned char>(c); }
        else {
            const unsigned digits = 1 + in.byte() % 6, base = how & 8 ? 16 : 10;
            for (unsigned k = 0; k < digits; ++k) { const unsigned d = in.byte() % base; line += "0123456789abcdef"[d]; value = value * base + d; }
            format += std::to_string(digits) + (base == 16 ? "h" : "d");
        }
        if (!skipped) { widths.push_back(how & 4 ? 8 : 32); values.push_back(value); }
        if (last) { const char c = "/;~"[in.byte() % 3]; format += c; line += c; }
    }
    std::vector<ScanOut> outs(values.size());
    ScanSrc from; from.s = &line;
    const std::string what = format + " of " + line;
    require(sv_scan(from, format, widths, outs) == static_cast<int>(values.size()), "scan fields", what);
    for (size_t i = 0; i < values.size(); ++i) { const uint64_t got = sv_so_u64(outs[i], widths[i]); require(got == values[i], what.c_str(), std::to_string(got), std::to_string(values[i])); }
}

// Nothing here has a right answer, but the text comes from users and their files, so none of it may end the program.
void scans(Input& in) {
    const std::string format = in.text(40), line = in.text(120);
    std::vector<uint32_t> widths; for (unsigned i = 0; i < 4; ++i) widths.push_back(in.byte() % 140);
    std::vector<ScanOut> outs(4);
    ScanSrc from; from.s = &line;
    const int n = sv_scan(from, format, widths, outs);
    require(n >= -1 && from.pos <= line.size(), "scan");
    for (int i = 0; i < 4; ++i) {
        require(outs[static_cast<size_t>(i)].set == (i < n), "scan sets", format, line);
        (void)sv_so_u64(outs[static_cast<size_t>(i)], 1 + in.byte() % 64); (void)sv_so_str(outs[static_cast<size_t>(i)]); (void)sv_so_real(outs[static_cast<size_t>(i)]);
    }
    for (const auto parse : {static_cast<int64_t (*)(std::string_view)>(sv_str_atoi), static_cast<int64_t (*)(std::string_view)>(sv_str_atohex), static_cast<int64_t (*)(std::string_view)>(sv_str_atooct), static_cast<int64_t (*)(std::string_view)>(sv_str_atobin)}) (void)parse(line);
    const uint64_t real = sv_str_atoreal(line); (void)sv_rtoi(real); (void)sv_real_to_u64(std::bit_cast<double>(real));
    const int64_t i = static_cast<int8_t>(in.byte()), j = static_cast<int8_t>(in.byte());
    require(sv_str_substr_s(line, i, j).size() <= line.size(), "substr");
    (void)sv_str_getc_s(line, i); std::string put = line; sv_str_putc_s(put, j, in.byte()); require(put.size() == line.size(), "putc");
}
void formats(Input& in) {
    std::string format = in.text(60);
    // A width of a billion columns is what the user asked for. It only costs time here.
    unsigned digits = 0;
    for (char& c : format) { digits = std::isdigit(static_cast<unsigned char>(c)) ? digits + 1 : 0; if (digits > 2) c = 'q'; if (!c) c = ' '; }
    const Number n = number(in);
    uint64_t real = 0; for (int i = 0; i < 8; ++i) real = real << 8 | in.byte();
    (void)sv_rtoi(real); (void)sv_real_to_u64(std::bit_cast<double>(real));
    const std::initializer_list<FmtArg> list{FmtArg::str(format.c_str()), arg(n, true), FmtArg::real_bits(real), FmtArg::string_value(in.text(20)), arg(n, false)};
    (void)sv_print_s(true, 'h', list, 12345, 1000);
    // $sformatf reports %t of a text as an error and ends the simulation.
    if (format.find_first_of("tT") == format.npos) (void)sv_format_str(list, 12345, 1000);
}
void memories(Input& in) {
    static const int file = memfd_create("readmem", 0);
    static const std::string path = "/proc/self/fd/" + std::to_string(file);
    static const int quiet = open("/dev/null", O_WRONLY), shown = dup(2);
    const uint8_t how = in.byte();
    const unsigned width = 1 + in.byte() % 140;
    const int64_t depth = 1 + in.byte() % 40, lo = static_cast<int8_t>(in.byte()), start = lo + in.byte() % 44 - 2, finish = lo + in.byte() % 44 - 2;
    const auto rest = static_cast<ssize_t>(in.size - in.pos);
    if (ftruncate(file, 0) || pwrite(file, in.data + in.pos, static_cast<size_t>(rest), 0) != rest) return;
    bool ok = true;
    dup2(quiet, 2);
    sv_readmem(path, how & 1, width, lo, depth, how & 2, start, how & 4, finish, [&](int64_t at, const std::vector<uint64_t>& w) {
        ok = ok && at >= 0 && at < depth && w.size() == (width + 63) / 64 && (width % 64 == 0 || w.back() >> (width % 64) == 0);
    });
    dup2(shown, 2);
    require(ok, "readmem");
}
}
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    Input in{data, size};
    switch (in.byte() % 5) {
        case 0: numbers(in); break;
        case 1: scans(in); break;
        case 2: formats(in); break;
        case 3: fields(in); break;
        default: memories(in); break;
    }
    return 0;
}
