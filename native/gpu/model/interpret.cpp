#include "interpret.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace velosim::gpu::ir {

namespace {

using Limbs = std::vector<uint32_t>;
using Scalars = std::vector<Limbs>;

struct Halt {
    Stop stop;
    std::string why;
};

void trim(Limbs& v, unsigned bits) { if (bits % 32) v.back() &= (1u << (bits % 32)) - 1; }
Limbs number(uint64_t x, unsigned bits) {
    Limbs v((bits + 31) / 32, 0u);
    v[0] = static_cast<uint32_t>(x);
    if (v.size() > 1) v[1] = static_cast<uint32_t>(x >> 32);
    trim(v, bits);
    return v;
}
uint64_t low(const Limbs& v) { return v[0] | (v.size() > 1 ? static_cast<uint64_t>(v[1]) << 32 : 0); }
bool top_bit(const Limbs& v, unsigned bits) { return v[(bits - 1) / 32] >> ((bits - 1) % 32) & 1; }
bool zero(const Limbs& v) { return std::ranges::all_of(v, [](uint32_t x) { return x == 0; }); }
int compare(const Limbs& a, const Limbs& b) {
    for (size_t i = a.size(); i-- > 0;) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
Limbs plus(const Limbs& a, const Limbs& b, bool invert, unsigned bits, bool* carry_out = nullptr) {
    Limbs r(a.size());
    uint64_t c = invert;
    for (size_t i = 0; i < a.size(); ++i) { c += static_cast<uint64_t>(a[i]) + (invert ? ~b[i] : b[i]); r[i] = static_cast<uint32_t>(c); c >>= 32; }
    if (carry_out) *carry_out = bits % 32 ? (r.back() >> (bits % 32) & 1) != 0 : c != 0;
    trim(r, bits);
    return r;
}
Limbs times(const Limbs& a, const Limbs& b, unsigned bits) {
    Limbs r(a.size(), 0u);
    for (size_t i = 0; i < a.size(); ++i) {
        uint64_t c = 0;
        for (size_t j = 0; i + j < a.size(); ++j) { c += static_cast<uint64_t>(a[i]) * b[j] + r[i + j]; r[i + j] = static_cast<uint32_t>(c); c >>= 32; }
    }
    trim(r, bits);
    return r;
}
Limbs shifted(const Limbs& a, uint64_t by, unsigned bits, bool left, bool fill) {
    Limbs r(a.size(), 0u);
    for (unsigned i = 0; i < bits; ++i) {
        const int64_t from = left ? static_cast<int64_t>(i) - static_cast<int64_t>(by) : static_cast<int64_t>(i + by);
        const bool bit = from < 0 ? false : from >= bits ? fill : (a[static_cast<size_t>(from) / 32] >> (from % 32) & 1) != 0;
        if (bit) r[i / 32] |= 1u << (i % 32);
    }
    return r;
}
std::pair<Limbs, Limbs> divided(const Limbs& a, const Limbs& b, unsigned bits) {
    if (zero(b)) throw Halt{Stop::Unreachable, "division by zero"};
    Limbs q(a.size(), 0u), r(a.size() + 1, 0u);
    Limbs wide = b;
    wide.push_back(0);
    for (unsigned i = bits; i-- > 0;) {
        for (size_t k = r.size(); k-- > 1;) r[k] = r[k] << 1 | r[k - 1] >> 31;
        r[0] = r[0] << 1 | (a[i / 32] >> (i % 32) & 1);
        if (compare(r, wide) >= 0) { r = plus(r, wide, true, static_cast<unsigned>(r.size() * 32)); q[i / 32] |= 1u << (i % 32); }
    }
    r.pop_back();
    return {q, r};
}
Limbs negated(const Limbs& a, unsigned bits) { return plus(Limbs(a.size(), 0u), a, true, bits); }
double real(const Limbs& v, const Type& t) {
    if (t.kind == Type::Kind::Float) return std::bit_cast<float>(v[0]);
    return std::bit_cast<double>(low(v));
}
Limbs real(double d, const Type& t) {
    if (t.kind == Type::Kind::Float) return {std::bit_cast<uint32_t>(static_cast<float>(d))};
    return number(std::bit_cast<uint64_t>(d), 64);
}

class Machine {
public:
    Machine(const Module& m, Memory& memory, Profile* profile) : m_(m), mem_(memory), stack_(memory.stack), profile_(profile) {}

    Scalars call(const std::string& name, const std::vector<Scalars>& args) {
        const Function* f = m_.find(name);
        if (!f) return outside(name, args);
        if (++depth_ > 2000) throw Halt{Stop::NoMemory, "too many calls in " + name};
        const uint32_t frame = stack_;
        stack_ += (f->frame + 15) / 16 * 16;
        if (stack_ > mem_.bytes.size()) throw Halt{Stop::NoMemory, "the stack is full in " + name};
        std::vector<Scalars> local(f->locals.size());
        for (size_t i = 0; i < f->params.size() && i < args.size(); ++i) local[static_cast<size_t>(f->params[i])] = args[i];
        const auto get = [&](const Value& v) -> Scalars {
            if (v.local >= 0) return local[static_cast<size_t>(v.local)];
            Scalars s = v.scalars;
            std::vector<const Type*> flat;
            for (const Limbs& l : s) if (l.empty()) { flatten(*v.type, flat); break; }
            for (size_t i = 0; i < flat.size(); ++i) if (s[i].empty()) s[i].assign(flat[i]->limbs(), 0u);
            return s;
        };
        int at = 0, from = -1;
        for (;;) {
            const Block& b = f->blocks[static_cast<size_t>(at)];
            // All phis read their values before any of them changes.
            std::vector<std::pair<int, Scalars>> phis;
            size_t i = 0;
            for (; i < b.insts.size() && b.insts[i].op == "phi"; ++i)
                for (size_t k = 0; k < b.insts[i].blocks.size(); ++k)
                    if (b.insts[i].blocks[k] == from) { phis.emplace_back(b.insts[i].result, get(b.insts[i].args[k])); break; }
            for (auto& [id, v] : phis) local[static_cast<size_t>(id)] = std::move(v);
            int to = -1;
            for (; i < b.insts.size(); ++i) {
                const Inst& in = b.insts[i];
                if (++steps_ > 400'000'000) throw Halt{Stop::Unsupported, "too many steps"};
                if (in.op == "ret") {
                    stack_ = frame;
                    --depth_;
                    return in.args.empty() ? Scalars{} : get(in.args[0]);
                }
                if (in.op == "br") to = in.args.empty() || get(in.args[0])[0][0] ? in.blocks[0] : in.blocks[1];
                else if (in.op == "switch") {
                    const Scalars v = get(in.args[0]);
                    to = in.blocks[0];
                    for (size_t k = 1; k < in.args.size(); ++k) if (in.args[k].scalars[0] == v[0]) { to = in.blocks[k]; break; }
                } else {
                    Scalars r = run(in, get, frame, *f);
                    if (in.result >= 0) local[static_cast<size_t>(in.result)] = std::move(r);
                    if (in.op == "invoke") to = in.blocks[0];
                }
            }
            if (to < 0) throw Halt{Stop::Unreachable, "the end of a block in " + name};
            from = at;
            at = to;
        }
    }

private:
    const Module& m_;
    Memory& mem_;
    uint32_t stack_;
    int depth_ = 0;
    uint64_t steps_ = 0;
    Profile* profile_;
    bool named_ = false;

    uint8_t* place(uint32_t address, uint64_t bytes, bool write) {
        if (address >= kConstantBase) {
            const uint64_t at = address - kConstantBase;
            if (write || at + bytes > m_.constants.size()) throw Halt{Stop::BadAddress, "a constant"};
            return const_cast<uint8_t*>(m_.constants.data()) + at;
        }
        if (address < kFirstGlobal || address + bytes > mem_.bytes.size()) throw Halt{Stop::BadAddress, "address " + std::to_string(address)};
        if (profile_) {
            auto& counts = named_ ? profile_->named : profile_->reached;
            if (counts.size() < mem_.bytes.size() / 4 + 1) counts.resize(mem_.bytes.size() / 4 + 1);
            for (uint64_t w = address / 4; w < (address + bytes + 3) / 4; ++w) ++counts[w];
        }
        return mem_.bytes.data() + address;
    }
    Scalars load(uint32_t address, const Type& t) {
        std::vector<std::pair<const Type*, uint64_t>> parts;
        places(t, 0, parts);
        Scalars r;
        for (const auto& [type, offset] : parts) {
            Limbs v(type->limbs(), 0u);
            const size_t bytes = (type->width() + 7) / 8;
            std::memcpy(v.data(), place(static_cast<uint32_t>(address + offset), bytes, false), bytes);
            trim(v, type->width());
            r.push_back(std::move(v));
        }
        return r;
    }
    void store(uint32_t address, const Type& t, const Scalars& v) {
        std::vector<std::pair<const Type*, uint64_t>> parts;
        places(t, 0, parts);
        for (size_t i = 0; i < parts.size(); ++i) {
            const size_t bytes = parts[i].first->kind == Type::Kind::Ptr ? 8 : (parts[i].first->width() + 7) / 8;
            uint8_t* const to = place(static_cast<uint32_t>(address + parts[i].second), bytes, true);
            std::memset(to, 0, bytes);
            std::memcpy(to, v[i].data(), std::min(bytes, v[i].size() * 4));
        }
    }
    static void places(const Type& t, uint64_t at, std::vector<std::pair<const Type*, uint64_t>>& out) {
        if (t.scalar()) { out.emplace_back(&t, at); return; }
        const bool structure = t.kind == Type::Kind::Struct;
        for (size_t i = 0; i < (structure ? t.parts.size() : t.count); ++i) {
            const Type& p = *t.parts[structure ? i : 0];
            places(p, at + (structure ? offset_of(t, i) : i * size_of(p)), out);
        }
    }

    template <class Get> Scalars run(const Inst& in, const Get& get, uint32_t frame, const Function& f) {
        const std::string& op = in.op;
        if (op == "load") { named_ = in.args[0].local < 0; Scalars r = load(get(in.args[0])[0][0], *in.type); named_ = false; return r; }
        if (op == "store") { named_ = in.args[1].local < 0; store(get(in.args[1])[0][0], *in.type, get(in.args[0])); named_ = false; return {}; }
        if (op == "alloca") return {{frame + in.frame}};
        if (op == "getelementptr") {
            uint64_t at = get(in.args[0])[0][0];
            const Type* inside = in.element;
            for (size_t i = 1; i < in.args.size(); ++i) {
                const Limbs index = get(in.args[i])[0];
                const unsigned bits = in.args[i].type->width();
                uint64_t x = low(index);
                if (bits < 64 && top_bit(index, bits)) x |= ~0ull << bits;
                if (i == 1) at += x * size_of(*inside);
                else if (inside->kind == Type::Kind::Struct) { at += offset_of(*inside, x); inside = inside->parts[x]; }
                else { inside = inside->parts[0]; at += x * size_of(*inside); }
            }
            return {{static_cast<uint32_t>(at)}};
        }
        if (op == "freeze") return get(in.args[0]);
        if (op == "select") {
            const Scalars c = get(in.args[0]), a = get(in.args[1]), b = get(in.args[2]);
            Scalars r;
            for (size_t i = 0; i < a.size(); ++i) r.push_back(c[c.size() == a.size() ? i : 0][0] ? a[i] : b[i]);
            return r;
        }
        if (op == "call" || op == "invoke") {
            std::vector<Scalars> args;
            for (const Value& v : in.args) args.push_back(get(v));
            std::string name = in.name;
            if (name.empty()) {
                const uint32_t to = args[0][0][0];
                if (to < kFunctionBase || (to - kFunctionBase) / 16 >= m_.function_names.size()) throw Halt{Stop::BadAddress, "a call through a pointer in " + f.name};
                name = m_.function_names[(to - kFunctionBase) / 16];
                args.erase(args.begin());
            }
            if (name.starts_with("@llvm.")) return intrinsic(name, in, args);
            Scalars r = call(name, args);
            if (r.size() == 1 && in.type->scalar()) r[0].resize(in.type->limbs(), 0u);
            return r;
        }
        if (op == "extractvalue" || op == "insertvalue") {
            Scalars all = get(in.args[0]);
            size_t at = 0;
            const Type* t = in.args[0].type;
            std::vector<const Type*> flat;
            for (const uint64_t i : in.indexes) {
                for (uint64_t k = 0; k < i; ++k) { flat.clear(); flatten(*t->parts[t->kind == Type::Kind::Struct ? k : 0], flat); at += flat.size(); }
                t = t->parts[t->kind == Type::Kind::Struct ? i : 0];
            }
            flat.clear();
            flatten(*t, flat);
            if (op == "extractvalue") return Scalars(all.begin() + static_cast<long>(at), all.begin() + static_cast<long>(at + flat.size()));
            const Scalars v = get(in.args[1]);
            std::copy(v.begin(), v.end(), all.begin() + static_cast<long>(at));
            return all;
        }
        if (op == "extractelement") return {get(in.args[0]).at(low(get(in.args[1])[0]))};
        if (op == "insertelement") { Scalars v = get(in.args[0]); v.at(low(get(in.args[2])[0])) = get(in.args[1])[0]; return v; }
        if (op == "shufflevector") {
            Scalars v = get(in.args[0]);
            const Scalars more = get(in.args[1]);
            v.insert(v.end(), more.begin(), more.end());
            Scalars r;
            for (const uint64_t i : in.indexes) r.push_back(v[i == ~0ull ? 0 : i]);
            return r;
        }
        if (op == "atomicrmw") {
            const uint32_t at = get(in.args[0])[0][0];
            const Scalars old = load(at, *in.type), v = get(in.args[1]);
            const unsigned bits = in.type->width();
            Limbs r = v[0];
            if (in.name == "add" || in.name == "sub") r = plus(old[0], v[0], in.name == "sub", bits);
            else if (in.name == "or") r = number(low(old[0]) | low(v[0]), bits);
            else if (in.name == "and") r = number(low(old[0]) & low(v[0]), bits);
            else if (in.name != "xchg") throw Halt{Stop::Unsupported, "atomicrmw " + in.name};
            store(at, *in.type, {r});
            return old;
        }
        if (op == "unreachable") throw Halt{Stop::Unreachable, "unreachable in " + f.name};
        if (op == "fence") return {};
        if (op == "unsupported" || op == "landingpad" || op == "resume") throw Halt{Stop::Unsupported, (op == "unsupported" ? in.name : op) + " in " + f.name};
        // What is left works on each scalar.
        const Scalars a = get(in.args[0]), b = in.args.size() > 1 ? get(in.args[1]) : Scalars{};
        std::vector<const Type*> from, to;
        flatten(*in.args[0].type, from);
        flatten(*in.type, to);
        Scalars r;
        for (size_t i = 0; i < a.size(); ++i) r.push_back(scalar(in, a[i], b.empty() ? Limbs{} : b[i], *from[i], *to[i]));
        return r;
    }

    static Limbs scalar(const Inst& in, const Limbs& a, const Limbs& b, const Type& from, const Type& to) {
        const std::string& op = in.op;
        const unsigned bits = from.width(), wide = to.width();
        if (op == "add") return plus(a, b, false, bits);
        if (op == "sub") return plus(a, b, true, bits);
        if (op == "mul") return times(a, b, bits);
        if (op == "and" || op == "or" || op == "xor") {
            Limbs r = a;
            for (size_t i = 0; i < r.size(); ++i) r[i] = op == "and" ? a[i] & b[i] : op == "or" ? a[i] | b[i] : a[i] ^ b[i];
            return r;
        }
        if (op == "shl" || op == "lshr" || op == "ashr") return shifted(a, std::min<uint64_t>(low(b), bits), bits, op == "shl", op == "ashr" && top_bit(a, bits));
        if (op == "udiv") return divided(a, b, bits).first;
        if (op == "urem") return divided(a, b, bits).second;
        if (op == "sdiv" || op == "srem") {
            const bool na = top_bit(a, bits), nb = top_bit(b, bits);
            auto [q, r] = divided(na ? negated(a, bits) : a, nb ? negated(b, bits) : b, bits);
            if (op == "sdiv") return na != nb ? negated(q, bits) : q;
            return na ? negated(r, bits) : r;
        }
        if (op == "icmp") {
            const std::string& p = in.name;
            if (p == "eq") return {a == b};
            if (p == "ne") return {a != b};
            int c = compare(a, b);
            if (p[0] == 's' && top_bit(a, bits) != top_bit(b, bits)) c = -c;
            return {p.ends_with("gt") ? c > 0 : p.ends_with("ge") ? c >= 0 : p.ends_with("lt") ? c < 0 : c <= 0};
        }
        if (op == "trunc" || op == "zext" || op == "ptrtoint" || op == "inttoptr" || op == "bitcast" || op == "addrspacecast") {
            Limbs r = a;
            r.resize(to.limbs(), 0u);
            trim(r, wide);
            return r;
        }
        if (op == "sext") {
            Limbs r = a;
            r.resize(to.limbs(), 0u);
            if (top_bit(a, bits)) for (unsigned i = bits; i < wide; ++i) r[i / 32] |= 1u << (i % 32);
            return r;
        }
        if (op == "fadd") return real(real(a, from) + real(b, from), to);
        if (op == "fsub") return real(real(a, from) - real(b, from), to);
        if (op == "fmul") return real(real(a, from) * real(b, from), to);
        if (op == "fdiv") return real(real(a, from) / real(b, from), to);
        if (op == "fneg") return real(-real(a, from), to);
        if (op == "fpext" || op == "fptrunc") return real(real(a, from), to);
        if ((op == "uitofp" || op == "sitofp") && bits <= 64) {
            uint64_t x = low(a);
            if (op == "sitofp") { if (bits < 64 && top_bit(a, bits)) x |= ~0ull << bits; return real(static_cast<double>(static_cast<int64_t>(x)), to); }
            return real(static_cast<double>(x), to);
        }
        if ((op == "fptoui" || op == "fptosi") && wide <= 64) {
            const double d = real(a, from);
            return number(op == "fptoui" && d >= 9.2e18 ? static_cast<uint64_t>(d) : static_cast<uint64_t>(static_cast<int64_t>(d)), wide);
        }
        if (op == "fcmp") {
            const double x = real(a, from), y = real(b, from);
            const std::string& p = in.name;
            const bool unordered = std::isnan(x) || std::isnan(y);
            if (p == "ord") return {!unordered};
            if (p == "uno") return {unordered};
            if (p == "true" || p == "false") return {p == "true"};
            if (unordered) return {p[0] == 'u'};
            const std::string c = p.substr(1);
            return {c == "eq" ? x == y : c == "ne" ? x != y : c == "gt" ? x > y : c == "ge" ? x >= y : c == "lt" ? x < y : x <= y};
        }
        throw Halt{Stop::Unsupported, op};
    }

    Scalars intrinsic(const std::string& name, const Inst& in, const std::vector<Scalars>& args) {
        const auto is = [&](std::string_view s) { return name.starts_with("@llvm." + std::string(s)); };
        if (is("lifetime.") || is("assume") || is("dbg.") || is("experimental.noalias") || is("prefetch") || is("invariant.")) return in.result >= 0 ? Scalars{{0u}} : Scalars{};
        if (is("expect") || is("threadlocal.address") || is("launder.") || is("strip.")) return args[0];
        named_ = (is("memset") || is("memcpy") || is("memmove")) && names_words(in, is("memset"));
        if (is("memset")) { fill(args[0][0][0], args[1][0][0], low(args[2][0])); named_ = false; return {}; }
        if (is("memcpy") || is("memmove")) { move(args[0][0][0], args[1][0][0], low(args[2][0])); named_ = false; return {}; }
        std::vector<const Type*> from;
        if (in.args.empty()) throw Halt{Stop::Unsupported, name};
        flatten(*in.args[0].type, from);
        Scalars r;
        for (size_t i = 0; i < args[0].size(); ++i) {
            const Limbs& a = args[0][i];
            const unsigned bits = from[i]->width();
            const Limbs none, &b = args.size() > 1 && i < args[1].size() ? args[1][i] : none;
            if (is("umin") || is("umax")) r.push_back((compare(a, b) < 0) == is("umin") ? a : b);
            else if (is("smin") || is("smax")) {
                const bool less = top_bit(a, bits) != top_bit(b, bits) ? top_bit(a, bits) : compare(a, b) < 0;
                r.push_back(less == is("smin") ? a : b);
            } else if (is("abs")) r.push_back(top_bit(a, bits) ? negated(a, bits) : a);
            else if (is("ctpop")) { unsigned n = 0; for (const uint32_t x : a) n += static_cast<unsigned>(std::popcount(x)); r.push_back(number(n, bits)); }
            else if (is("ctlz")) { unsigned n = 0; while (n < bits && !(a[(bits - 1 - n) / 32] >> ((bits - 1 - n) % 32) & 1)) ++n; r.push_back(number(n, bits)); }
            else if (is("cttz")) { unsigned n = 0; while (n < bits && !(a[n / 32] >> (n % 32) & 1)) ++n; r.push_back(number(n, bits)); }
            else if (is("bswap") || is("bitreverse")) {
                const unsigned unit = is("bswap") ? 8 : 1;
                Limbs v(a.size(), 0u);
                for (unsigned k = 0; k < bits; ++k) {
                    const unsigned to = bits - unit - k / unit * unit + k % unit;
                    if (a[k / 32] >> (k % 32) & 1) v[to / 32] |= 1u << (to % 32);
                }
                r.push_back(v);
            } else if (is("fshl") || is("fshr")) {
                const uint64_t by = divided(args[2][i], number(bits, bits), bits).second[0];
                const uint64_t left = is("fshl") ? by : bits - by;
                Limbs v = shifted(a, left, bits, true, false);
                const Limbs more = shifted(b, bits - left, bits, false, false);
                for (size_t k = 0; k < v.size(); ++k) v[k] |= more[k];
                r.push_back(v);
            } else if (is("usub.sat")) r.push_back(compare(a, b) < 0 ? Limbs(a.size(), 0u) : plus(a, b, true, bits));
            else if (is("uadd.sat")) { bool c = false; Limbs v = plus(a, b, false, bits, &c); if (c) { v.assign(v.size(), ~0u); trim(v, bits); } r.push_back(v); }
            else if (is("uadd.with.overflow")) { bool c = false; r.push_back(plus(a, b, false, bits, &c)); r.push_back({c}); }
            else if (is("usub.with.overflow")) { r.push_back(plus(a, b, true, bits)); r.push_back({compare(a, b) < 0}); }
            else if (is("umul.with.overflow")) {
                Limbs x = a, y = b;
                x.resize(a.size() * 2, 0u); y.resize(b.size() * 2, 0u);
                const Limbs all = times(x, y, bits * 2 > x.size() * 32 ? static_cast<unsigned>(x.size() * 32) : bits * 2);
                Limbs v(all.begin(), all.begin() + static_cast<long>(a.size()));
                trim(v, bits);
                r.push_back(v);
                r.push_back({!zero(shifted(all, bits, bits * 2, false, false))});
            } else if (is("vector.reduce.or") || is("vector.reduce.and") || is("vector.reduce.xor") || is("vector.reduce.add")) {
                if (r.empty()) { r.push_back(a); continue; }
                if (is("vector.reduce.add")) r[0] = plus(r[0], a, false, bits);
                else for (size_t k = 0; k < a.size(); ++k) r[0][k] = is("vector.reduce.or") ? r[0][k] | a[k] : is("vector.reduce.and") ? r[0][k] & a[k] : r[0][k] ^ a[k];
            } else if (is("floor") || is("ceil") || is("trunc") || is("fabs") || is("sqrt") || is("rint")) {
                const double d = real(a, *from[i]);
                r.push_back(real(is("floor") ? std::floor(d) : is("ceil") ? std::ceil(d) : is("trunc") ? std::trunc(d) : is("fabs") ? std::fabs(d) : is("rint") ? std::rint(d) : std::sqrt(d), *from[i]));
            } else throw Halt{Stop::Unsupported, name};
        }
        return r;
    }

    void fill(uint32_t to, uint32_t byte, uint64_t n) { if (n) std::memset(place(to, n, true), static_cast<int>(byte & 255), n); }
    void move(uint32_t to, uint32_t from, uint64_t n) { if (n) std::memmove(place(to, n, true), place(from, n, false), n); }

    Scalars outside(const std::string& name, const std::vector<Scalars>& args) {
        switch (known_function(name)) {
            case Known::New: {
                uint32_t* const words = reinterpret_cast<uint32_t*>(mem_.bytes.data());
                const uint64_t units = std::max<uint64_t>(1, (low(args[0][0]) + 15) / 16);
                const uint32_t above = units <= 16 ? 0 : static_cast<uint32_t>(std::bit_width(units - 1));
                const uint32_t c = above ? above + 11 : static_cast<uint32_t>(units - 1);
                if (c >= kSizeClasses) throw Halt{Stop::NoMemory, "too much memory at once"};
                if (const uint32_t at = words[kFreeWords + c]) {
                    words[kFreeWords + c] = words[at / 4];
                    return {{at}};
                }
                const uint32_t at = words[kHeapWord], bytes = above ? 16u << above : static_cast<uint32_t>(units) * 16;
                if (at + bytes + 16 > words[kHeapEndWord]) throw Halt{Stop::NoMemory, "the heap is full"};
                words[at / 4] = c;
                words[kHeapWord] = at + bytes + 16;
                return {{at + 16}};
            }
            case Known::Delete: {
                uint32_t* const words = reinterpret_cast<uint32_t*>(mem_.bytes.data());
                const uint32_t at = args[0][0][0];
                if (!at) return {};
                const uint32_t c = words[(at - 16) / 4];
                words[at / 4] = words[kFreeWords + c];
                words[kFreeWords + c] = at;
                return {};
            }
            case Known::Nothing: return {};
            case Known::Zero: return {{0u, 0u}};
            case Known::One: return {{1u, 0u}};
            case Known::Copy: case Known::Move: move(args[0][0][0], args[1][0][0], low(args[2][0])); return args[0];
            case Known::Fill: fill(args[0][0][0], args[1][0][0], low(args[2][0])); return args[0];
            case Known::Compare: {
                const uint64_t n = low(args[2][0]);
                return {{n == 0 ? 0u : static_cast<uint32_t>(std::memcmp(place(args[0][0][0], n, false), place(args[1][0][0], n, false), n))}};
            }
            case Known::Length: {
                uint32_t n = 0;
                while (*place(args[0][0][0] + n, 1, false)) ++n;
                return {{n, 0u}};
            }
            case Known::Text: return {{0u}};
            case Known::Throw: throw Halt{Stop::Thrown, name};
            case Known::No: break;
        }
        throw Halt{Stop::Unsupported, name};
    }
};

} // namespace

Known known_function(const std::string& name) {
    static const std::unordered_map<std::string, Known> known = {
        {"@_Znwm", Known::New}, {"@_Znam", Known::New}, {"@_ZnwmSt11align_val_t", Known::New}, {"@malloc", Known::New},
        {"@_ZdlPv", Known::Delete}, {"@_ZdlPvm", Known::Delete}, {"@_ZdaPv", Known::Delete}, {"@_ZdaPvm", Known::Delete}, {"@free", Known::Delete},
        {"@_ZdlPvmSt11align_val_t", Known::Delete}, {"@_ZdlPvSt11align_val_t", Known::Delete},
        {"@memcpy", Known::Copy}, {"@memmove", Known::Move}, {"@memset", Known::Fill}, {"@memcmp", Known::Compare}, {"@bcmp", Known::Compare}, {"@strlen", Known::Length},
        {"@getenv", Known::Zero}, {"@__cxa_guard_acquire", Known::One}, {"@__cxa_guard_release", Known::Nothing}, {"@__cxa_atexit", Known::Zero}, {"@__cxa_thread_atexit", Known::Zero},
        {"@__cxa_throw", Known::Throw}, {"@__cxa_rethrow", Known::Throw}, {"@_ZSt9terminatev", Known::Throw}, {"@__cxa_allocate_exception", Known::Throw},
        {"@abort", Known::Throw}, {"@exit", Known::Throw}, {"@_ZSt20__throw_length_errorPKc", Known::Throw}, {"@_ZSt17__throw_bad_allocv", Known::Throw},
        {"@_ZSt28__throw_bad_array_new_lengthv", Known::Throw}, {"@_ZSt24__throw_out_of_range_fmtPKcz", Known::Throw}, {"@_ZSt19__throw_logic_errorPKc", Known::Throw},
        // What a design prints is lost on the GPU.
        {"@fflush", Known::Zero}, {"@fwrite", Known::Zero}, {"@printf", Known::Zero}, {"@fprintf", Known::Zero}, {"@puts", Known::Zero}, {"@putchar", Known::Zero}, {"@fputs", Known::Zero},
        {"@fputc", Known::Zero}, {"asm", Known::Nothing},
    };
    if (Module::only_prints(name)) return Known::Nothing;
    const auto it = known.find(name);
    return it == known.end() ? Known::No : it->second;
}

Memory make_memory(const Module& m, uint32_t heap_bytes, uint32_t stack_bytes) {
    Memory memory;
    memory.bytes = m.memory;
    const auto start = static_cast<uint32_t>(memory.bytes.size());
    const uint32_t heap = (heap_bytes + 15) / 16 * 16;
    memory.stack = start + heap;
    memory.bytes.resize(memory.stack + (stack_bytes + 15) / 16 * 16, 0);
    uint32_t* const words = reinterpret_cast<uint32_t*>(memory.bytes.data());
    words[kHeapWord] = start;
    words[kHeapEndWord] = start + heap;
    return memory;
}

void resize(Memory& memory, uint32_t stack_bytes, bool keep_heap) {
    uint32_t end;
    std::memcpy(&end, memory.bytes.data() + (keep_heap ? kHeapEndWord : kHeapWord) * 4, 4);
    std::memcpy(memory.bytes.data() + kHeapEndWord * 4, &end, 4);
    memory.stack = end;
    memory.bytes.resize(end);
    memory.bytes.resize(end + (stack_bytes + 15) / 16 * 16, 0);
}

bool names_words(const Inst& in, bool set) {
    const auto known = [&](size_t i) { return in.args[i].local < 0 && !in.args[i].scalars[0].empty(); };
    return known(0) && (set ? in.args[1].local < 0 : known(1)) && known(2) && in.args[2].scalars[0][0] <= 256 && in.args[0].scalars[0][0] % 4 == 0 && (set || in.args[1].scalars[0][0] % 4 == 0);
}

Stop interpret(const Module& m, Memory& memory, const std::string& function, std::span<const uint32_t> arguments, std::string* why, Profile* profile) {
    uint32_t* const words = reinterpret_cast<uint32_t*>(memory.bytes.data());
    try {
        std::vector<Scalars> args;
        for (const uint32_t a : arguments) args.push_back({{a}});
        Machine(m, memory, profile).call(function, args);
        return Stop::Running;
    } catch (const Halt& h) {
        words[kStopWord] = static_cast<uint32_t>(h.stop);
        if (why) *why = h.why;
        return h.stop;
    }
}

} // namespace velosim::gpu::ir
