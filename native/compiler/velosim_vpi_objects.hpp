// VeloSim VPI object model for generated models built with --vpi.
//
// The generated class describes its hierarchy, types and storage to vsim_vpi::Design. Every vpiHandle is a tracked
// object, so a stale, foreign or doubly released handle is reported and never dereferenced. Values are read and written
// in place: a location is a byte address plus a bit offset, and all storage is little-endian.
//
// Included by velosim_verilated.hpp when VELOSIM_VPI_OBJECTS is defined; it replaces the flat VPI implementation there.
// Every translation unit of one program must agree on that macro.
#pragma once

#include <charconv>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#define VS_PRINTF_LIKE(f, a) __attribute__((format(printf, f, a)))
#else
#define VS_PRINTF_LIKE(f, a)
#endif

namespace vsim_vpi {

enum class Kind : uint8_t { Vector, Real, ShortReal, String, Struct, Union };

struct Range {
    int32_t left = 0, right = 0;
    int32_t low() const { return std::min(left, right); }
    int32_t high() const { return std::max(left, right); }
    int64_t size() const { return static_cast<int64_t>(high()) - low() + 1; }
    bool holds(int32_t i) const { return i >= low() && i <= high(); }
};
// One unpacked dimension. The element with index i starts `origin + (i - low) * step` bits into the container.
struct Dim {
    Range range;
    int64_t origin = 0, step = 0;
};
struct Type;
struct Member {
    std::string name;
    const Type* type = nullptr;
    std::vector<Dim> dims;
    int64_t offset = 0; // bits from the start of the parent
};
struct Type {
    Kind kind = Kind::Vector;
    uint32_t width = 1; // bits held by one element
    bool sgn = false;
    bool bit = false; // declared with the `bit` keyword
    std::vector<Range> packed;
    std::vector<Member> members;
    bool aggregate() const { return kind == Kind::Struct || kind == Kind::Union; }
};

enum VarFlags : unsigned {
    VAR_WRITABLE = 1,
    VAR_PARAM = 2,
    VAR_NET = 4,
    VAR_FORCEABLE = 8,
    VAR_CONTINUOUS = 16, // driven by a continuous assignment
    VAR_TOP_PORT = 32,
};

struct Scope;
struct Var {
    Scope* scope = nullptr;
    std::string name;
    const Type* type = nullptr;
    std::vector<Dim> dims;
    char* base = nullptr;
    unsigned flags = 0;
    int dir = 0;
    char* force_on = nullptr;    // one enable bit per value bit
    char* force_value = nullptr; // same layout as force_on
    // Stops a force statement of the design from following its right-hand side once VPI forces or releases the signal.
    std::function<void()> force_unlink;
};
struct Scope {
    enum class Is : uint8_t { Module, Generate, Package };
    std::string name;
    int32_t index = 0; // of a generate block or an instance array element
    bool indexed = false;
    std::string def;
    Is is = Is::Module;
    Scope* parent = nullptr;
    int32_t unit = -12, precision = -12;
    std::vector<Scope*> children;
    std::vector<Var*> vars;
};

inline bool simple_identifier(std::string_view s) {
    if (s.empty() || std::isdigit(static_cast<unsigned char>(s[0])) || s[0] == '$') return false;
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '$'; });
}
// Names are kept bare. An identifier that needs escaping is shown the way it is written in source.
inline std::string shown(std::string_view s) {
    if (simple_identifier(s) || s == "$unit") return std::string(s);
    return "\\" + std::string(s) + " ";
}

// A handle. The live set in Design owns every one of these.
struct Obj {
    enum class Is : uint8_t { Scope, Var, Const, Range, Iterator, Callback, Stale };
    Is is = Is::Stale;
    const Scope* scope = nullptr;
    // Var: a selection inside one variable or struct member.
    const Var* var = nullptr;
    const Type* type = nullptr;
    const std::vector<Dim>* dims = nullptr;
    std::vector<int32_t> index;
    int64_t bit = 0;          // from var->base
    size_t packed_used = 0;   // packed dimensions already indexed
    int64_t select_width = -1; // of a part-select
    std::string name, full;   // without the indices
    // What vpi_get_str last returned. Kept per handle, so that the names of two handles can be compared.
    mutable std::string name_text, full_text;
    // Const and Range
    int32_t number = 0;
    Range range;
    // Iterator
    std::vector<std::unique_ptr<Obj>> items;
    size_t next = 0;
    // Callback
    uint64_t callback = 0;

    size_t open_dims() const { return dims && dims->size() > index.size() ? dims->size() - index.size() : 0; }
    bool array() const { return open_dims() != 0; }
    bool aggregate() const { return type && type->aggregate() && !array(); }
    const Range* current_range() const {
        if (array()) return &(*dims)[index.size()].range;
        if (type->aggregate()) return nullptr;
        return packed_used < type->packed.size() ? &type->packed[packed_used] : nullptr;
    }
    // Bits in the packed value that this handle selects (one element for an array).
    int64_t bits() const {
        if (select_width >= 0) return select_width;
        if (packed_used == 0) return type->width;
        int64_t n = 1;
        for (size_t i = packed_used; i < type->packed.size(); ++i) n *= type->packed[i].size();
        return n;
    }
    int64_t size() const {
        if (array()) {
            int64_t n = 1;
            for (size_t i = index.size(); i < dims->size(); ++i) n *= (*dims)[i].range.size();
            return n;
        }
        return type->aggregate() ? 0 : bits();
    }
    std::string full_name() const {
        std::string s = full;
        for (int32_t i : index) s += "[" + std::to_string(i) + "]";
        return s;
    }
};

inline int64_t distance(const void* from, const void* to) { // in bits
    return 8 * (static_cast<const char*>(to) - static_cast<const char*>(from));
}

// ---- bit access ----
inline uint64_t get_bits(const char* base, int64_t bit, unsigned n) {
    uint64_t out = 0;
    unsigned done = 0;
    while (done < n) {
        const unsigned shift = static_cast<unsigned>((bit + done) & 7);
        const unsigned take = std::min(8u - shift, n - done);
        const auto byte = static_cast<uint8_t>(base[(bit + done) >> 3]);
        out |= static_cast<uint64_t>((byte >> shift) & ((1u << take) - 1u)) << done;
        done += take;
    }
    return out;
}
inline void put_bits(char* base, int64_t bit, unsigned n, uint64_t value) {
    unsigned done = 0;
    while (done < n) {
        const unsigned shift = static_cast<unsigned>((bit + done) & 7);
        const unsigned take = std::min(8u - shift, n - done);
        const unsigned mask = ((1u << take) - 1u) << shift;
        auto& byte = reinterpret_cast<uint8_t&>(base[(bit + done) >> 3]);
        byte = static_cast<uint8_t>((byte & ~mask) | ((static_cast<unsigned>(value >> done) << shift) & mask));
        done += take;
    }
}
using Words = std::vector<uint64_t>;
inline Words read_words(const char* base, int64_t bit, int64_t width) {
    Words w(static_cast<size_t>(std::max<int64_t>(1, (width + 63) / 64)), 0);
    for (int64_t at = 0; at < width; at += 64)
        w[static_cast<size_t>(at / 64)] = get_bits(base, bit + at, static_cast<unsigned>(std::min<int64_t>(64, width - at)));
    return w;
}
inline void write_words(char* base, int64_t bit, int64_t width, const Words& w) {
    for (int64_t at = 0; at < width; at += 64) {
        const size_t i = static_cast<size_t>(at / 64);
        put_bits(base, bit + at, static_cast<unsigned>(std::min<int64_t>(64, width - at)), i < w.size() ? w[i] : 0);
    }
}
inline uint64_t field(const Words& w, int64_t at, unsigned n) {
    uint64_t v = 0;
    for (unsigned i = 0; i < n; ++i) {
        const auto p = static_cast<size_t>(at + i);
        if (p / 64 < w.size()) v |= ((w[p / 64] >> (p % 64)) & 1u) << i;
    }
    return v;
}
inline void set_field(Words& w, int64_t at, unsigned n, uint64_t v) {
    for (unsigned i = 0; i < n; ++i) {
        const auto p = static_cast<size_t>(at + i);
        if (p / 64 < w.size() && ((v >> i) & 1u)) w[p / 64] |= uint64_t{1} << (p % 64);
    }
}

// ---- names of the numbers that appear in messages and in vpi_get_str ----
struct Named { int32_t value; const char* name; };
inline const char* name_of(std::initializer_list<Named> table, int32_t value) {
    for (const auto& n : table) if (n.value == value) return n.name;
    return "*undefined*";
}
#define VS_N(x) {x, #x}
inline const char* object_name(int32_t t) {
    return name_of({VS_N(vpiModule), VS_N(vpiGenScope), VS_N(vpiPackage), VS_N(vpiReg), VS_N(vpiRegArray), VS_N(vpiNetArray),
        VS_N(vpiRealVar), VS_N(vpiShortRealVar), VS_N(vpiStringVar), VS_N(vpiBitVar), VS_N(vpiStructVar), VS_N(vpiUnionVar),
        VS_N(vpiStructNet), VS_N(vpiUnionNet), VS_N(vpiParameter), VS_N(vpiConstant), VS_N(vpiRange), VS_N(vpiIterator),
        VS_N(vpiCallback), VS_N(vpiMember), VS_N(vpiInternalScope), VS_N(vpiInstance), VS_N(vpiNet), VS_N(vpiMemory),
        VS_N(vpiMemoryWord), VS_N(vpiNetBit), VS_N(vpiRegBit), VS_N(vpiPort), VS_N(vpiVariables)}, t);
}
inline const char* relation_name(int32_t t) {
    return name_of({VS_N(vpiLeftRange), VS_N(vpiRightRange), VS_N(vpiIndex), VS_N(vpiScope), VS_N(vpiParent), VS_N(vpiModule),
        VS_N(vpiHighConn), VS_N(vpiLowConn), VS_N(vpiSysTfCall), VS_N(vpiDriver), VS_N(vpiLoad), VS_N(vpiExpr)}, t);
}
inline const char* property_name(int32_t t) {
    return name_of({VS_N(vpiUndefined), VS_N(vpiType), VS_N(vpiName), VS_N(vpiFullName), VS_N(vpiSize), VS_N(vpiFile),
        VS_N(vpiLineNo), VS_N(vpiTopModule), VS_N(vpiCellInstance), VS_N(vpiDefName), VS_N(vpiProtected), VS_N(vpiTimeUnit),
        VS_N(vpiTimePrecision), VS_N(vpiDefFile), VS_N(vpiDefLineNo), VS_N(vpiScalar), VS_N(vpiVector), VS_N(vpiDirection),
        VS_N(vpiNetType), VS_N(vpiArray), VS_N(vpiPortIndex), VS_N(vpiConstType), VS_N(vpiAutomatic), VS_N(vpiSigned),
        VS_N(vpiLocalParam), VS_N(vpiPacked), VS_N(vpiStop), VS_N(vpiFinish), VS_N(vpiReset),
        VS_N(vpiSetInteractiveScope)}, t);
}
inline const char* const_name(int32_t t) {
    return name_of({VS_N(vpiDecConst), VS_N(vpiRealConst), VS_N(vpiBinaryConst), VS_N(vpiOctConst), VS_N(vpiHexConst),
        VS_N(vpiStringConst), VS_N(vpiIntConst), VS_N(vpiTimeConst)}, t);
}
inline const char* format_name(int32_t t) {
    return name_of({VS_N(vpiBinStrVal), VS_N(vpiOctStrVal), VS_N(vpiDecStrVal), VS_N(vpiHexStrVal), VS_N(vpiScalarVal),
        VS_N(vpiIntVal), VS_N(vpiRealVal), VS_N(vpiStringVal), VS_N(vpiVectorVal), VS_N(vpiStrengthVal), VS_N(vpiTimeVal),
        VS_N(vpiObjTypeVal), VS_N(vpiSuppressVal), VS_N(vpiShortIntVal), VS_N(vpiLongIntVal), VS_N(vpiShortRealVal),
        VS_N(vpiRawTwoStateVal), VS_N(vpiRawFourStateVal)}, t);
}
inline const char* reason_name(int32_t t) {
    return name_of({VS_N(cbValueChange), VS_N(cbStmt), VS_N(cbForce), VS_N(cbRelease), VS_N(cbAtStartOfSimTime),
        VS_N(cbReadWriteSynch), VS_N(cbReadOnlySynch), VS_N(cbNextSimTime), VS_N(cbAfterDelay), VS_N(cbEndOfCompile),
        VS_N(cbStartOfSimulation), VS_N(cbEndOfSimulation), VS_N(cbError), VS_N(cbTchkViolation), VS_N(cbStartOfSave),
        VS_N(cbEndOfSave), VS_N(cbStartOfRestart), VS_N(cbEndOfRestart), VS_N(cbStartOfReset), VS_N(cbEndOfReset),
        VS_N(cbEnterInteractive), VS_N(cbExitInteractive), VS_N(cbInteractiveScopeChange), VS_N(cbUnresolvedSystf),
        VS_N(cbAssign), VS_N(cbDeassign), VS_N(cbDisable), VS_N(cbPLIError), VS_N(cbSignal), VS_N(cbNBASynch),
        VS_N(cbAtEndOfSimTime)}, t);
}
#undef VS_N

struct Callback {
    uint64_t due = 0; // time, for the reasons that have one
    s_cb_data data{};
    s_vpi_time time{};
    s_vpi_value value{};
    std::unique_ptr<Obj> object; // private copy: the caller may release its own handle
    Words last;
    std::string last_text;
};

class Design {
public:
    static Design& instance() { static Design d; return d; }

    // ---- description, called by the generated constructor ----
    void begin(VerilatedContext* context, const void* model, const char* model_name, const char* product,
               std::function<void()> settle) {
        clear();
        context_ = context;
        vsim_rt::Runtime::instance().ctx = context; // svGetTime and its relatives
        model_ = model;
        root_ = model_name && std::strcmp(model_name, "TOP") != 0 ? model_name : "";
        product_ = product;
        settle_ = std::move(settle);
    }
    void end(const void* model) {
        if (model_ != model) return;
        vsim_rt::Runtime::instance().ctx = nullptr;
        clear();
    }
    Type* type(Kind kind, uint32_t width, bool sgn, bool bit, std::vector<Range> packed) {
        types_.push_back(Type{kind, width, sgn, bit, std::move(packed), {}});
        return &types_.back();
    }
    Scope* scope(const char* name, const char* def, Scope* parent, Scope::Is is, int32_t unit, int32_t precision,
                 bool indexed = false, int32_t index = 0) {
        Scope s;
        s.name = name; s.def = def; s.parent = parent; s.is = is; s.unit = unit; s.precision = precision;
        s.indexed = indexed; s.index = index;
        scopes_.push_back(std::move(s));
        Scope* p = &scopes_.back();
        (parent ? parent->children : tops_).push_back(p);
        return p;
    }
    Var& var(Scope* scope, const char* name, const Type* type, std::vector<Dim> dims, void* base, unsigned flags, int dir) {
        vars_.push_back(Var{scope, name, type, std::move(dims), static_cast<char*>(base), flags, dir, nullptr, nullptr});
        scope->vars.push_back(&vars_.back());
        return vars_.back();
    }
    // Storage for a parameter's value, which the model itself does not keep.
    void* constant(std::initializer_list<uint64_t> words) { constants_.emplace_back(words); return constants_.back().data(); }
    std::string* constant_text(std::string s) { texts_.push_back(std::move(s)); return &texts_.back(); }
    std::string* constant_texts(std::initializer_list<const char*> list) {
        text_arrays_.emplace_back();
        for (const char* s : list) text_arrays_.back().emplace_back(s);
        return text_arrays_.back().data();
    }
    // Iteration goes by name, whatever the declaration order.
    void finish() {
        for (Scope& s : scopes_) {
            std::stable_sort(s.children.begin(), s.children.end(), [](auto* a, auto* b) { return scope_name(a) < scope_name(b); });
            std::stable_sort(s.vars.begin(), s.vars.end(), [](auto* a, auto* b) { return shown(a->name) < shown(b->name); });
        }
    }

    // ---- handles ----
    vpiHandle give(std::unique_ptr<Obj> o) {
        if (!o) return nullptr;
        Obj* p = o.get();
        live_.emplace(p, std::move(o));
        return reinterpret_cast<vpiHandle>(p);
    }
    Obj* find(vpiHandle h) {
        const auto* p = reinterpret_cast<const Obj*>(h);
        if (auto it = live_.find(p); it != live_.end()) return it->second.get()->is == Obj::Is::Stale ? nullptr : it->second.get();
        if (auto it = watched_.find(p); it != watched_.end()) return it->second;
        return nullptr;
    }
    Obj* find(vpiHandle h, Obj::Is is) { Obj* o = find(h); return o && o->is == is ? o : nullptr; }
    bool release(vpiHandle h) { return live_.erase(reinterpret_cast<const Obj*>(h)) != 0; }

    // ---- errors ----
    void ok() { failed_ = false; }
    VS_PRINTF_LIKE(3, 4) void raise(int level, const char* format, ...) {
        va_list args;
        va_start(args, format);
        std::vsnprintf(message_, sizeof message_, format, args);
        va_end(args);
        error_ = {vpiRun, level, message_, product_.data(), code_, file_, 0};
        failed_ = true;
        // The static Verilated::fatalOnVpiError() acts on the default context, so either switch turns this off.
        const auto* standard = Verilated::defaultContextp();
        if (level >= vpiError && standard->fatalOnVpiError() && (context_ ? context_ : standard)->fatalOnVpiError()) {
            // A failure that cannot be reported to the caller ends the simulation, unless the host opted out.
            std::printf("%%Error: %s\nAborting...\n", message_);
            std::fflush(nullptr);
            std::_Exit(1);
        }
        const auto saved = error_;
        run(cbPLIError);
        error_ = saved;
        failed_ = true;
    }
    const s_vpi_error_info* error() const { return failed_ ? &error_ : nullptr; }

    // ---- objects ----
    std::unique_ptr<Obj> make(Obj::Is is) { auto o = std::make_unique<Obj>(); o->is = is; return o; }
    std::unique_ptr<Obj> make(const Scope* s) { auto o = make(Obj::Is::Scope); o->scope = s; return o; }
    std::unique_ptr<Obj> make(const Var* v) {
        auto o = make(Obj::Is::Var);
        o->scope = v->scope; o->var = v; o->type = v->type; o->dims = &v->dims;
        o->name = shown(v->name);
        o->full = (v->flags & VAR_TOP_PORT ? prefix() + "TOP." : full_name(v->scope) + (v->scope->is == Scope::Is::Package ? "" : ".")) + o->name;
        return o;
    }
    std::unique_ptr<Obj> make_const(int32_t n) { auto o = make(Obj::Is::Const); o->number = n; return o; }
    std::unique_ptr<Obj> copy(const Obj& from) {
        auto o = make(from.is);
        o->scope = from.scope; o->var = from.var; o->type = from.type; o->dims = from.dims; o->index = from.index;
        o->bit = from.bit; o->packed_used = from.packed_used; o->select_width = from.select_width;
        o->name = from.name; o->full = from.full; o->number = from.number; o->range = from.range; o->callback = from.callback;
        return o;
    }
    std::unique_ptr<Obj> at(const Obj& from, int32_t i) {
        const Range* r = from.current_range();
        if (!r || from.select_width >= 0 || !r->holds(i)) return nullptr;
        auto o = copy(from);
        if (from.array()) {
            const Dim& d = (*from.dims)[from.index.size()];
            o->bit += d.origin + (static_cast<int64_t>(i) - r->low()) * d.step;
        } else {
            ++o->packed_used;
            o->bit += std::abs(static_cast<int64_t>(i) - r->right) * o->bits();
        }
        o->index.push_back(i);
        return o;
    }
    std::unique_ptr<Obj> part(const Obj& from, int32_t left, int32_t right) {
        const Range* r = from.current_range();
        if (from.array() || !r || from.select_width >= 0 || !r->holds(left) || !r->holds(right)) return nullptr;
        const Range want{left, right};
        auto o = copy(from);
        o->packed_used++;
        const int64_t lane = o->bits(); // whole lanes of a multidimensional vector
        o->packed_used--;
        o->bit += (r->left >= r->right ? want.low() - r->right : r->right - want.high()) * lane;
        o->select_width = want.size() * lane;
        return o;
    }
    std::unique_ptr<Obj> member(const Obj& parent, const Member& m) {
        auto o = copy(parent);
        o->name = shown(m.name);
        o->full = parent.full_name() + "." + o->name;
        o->index.clear();
        o->type = m.type; o->dims = &m.dims; o->bit += m.offset;
        return o;
    }
    std::string full_name(const Scope* s) const {
        if (s->is == Scope::Is::Package) return shown(s->name) + "::";
        return (s->parent ? full_name(s->parent) + "." : prefix()) + scope_name(s);
    }
    static std::string scope_name(const Scope* s) {
        return shown(s->name) + (s->indexed ? "[" + std::to_string(s->index) + "]" : "");
    }
    std::string prefix() const { return root_.empty() ? "" : root_ + "."; }

    int32_t object_type(const Obj& o) const {
        switch (o.is) {
            case Obj::Is::Scope:
                return o.scope->is == Scope::Is::Package ? vpiPackage : o.scope->is == Scope::Is::Generate ? vpiGenScope : vpiModule;
            case Obj::Is::Const: return vpiConstant;
            case Obj::Is::Range: return vpiRange;
            case Obj::Is::Iterator: return vpiIterator;
            case Obj::Is::Callback: return vpiCallback;
            case Obj::Is::Stale: return vpiUndefined;
            case Obj::Is::Var: break;
        }
        if (o.var->flags & VAR_PARAM) return vpiParameter;
        const bool net = o.var->flags & VAR_NET;
        if (o.array()) return o.type->aggregate() && net ? vpiNetArray : vpiRegArray;
        switch (o.type->kind) {
            case Kind::Real: return vpiRealVar;
            case Kind::ShortReal: return vpiShortRealVar;
            case Kind::String: return vpiStringVar;
            case Kind::Struct: return net ? vpiStructNet : vpiStructVar;
            case Kind::Union: return net ? vpiUnionNet : vpiUnionVar;
            case Kind::Vector: break;
        }
        return o.type->bit ? vpiBitVar : vpiReg;
    }
    int32_t constant_type(const Obj& o) const {
        if (o.is == Obj::Is::Const) return vpiDecConst;
        if (o.is != Obj::Is::Var || !(o.var->flags & VAR_PARAM)) return vpiUndefined;
        switch (o.type->kind) {
            case Kind::Real: case Kind::ShortReal: return vpiRealConst;
            case Kind::String: return vpiStringConst;
            default: return vpiDecConst;
        }
    }

    // ---- lookup by name ----
    struct Part { std::string name; std::vector<int32_t> index; bool package = false; };
    static bool parse(std::string_view s, std::vector<Part>& parts, std::optional<Range>& select) {
        size_t i = 0;
        const auto number = [&](int32_t& out) {
            const auto r = std::from_chars(s.data() + i, s.data() + s.size(), out);
            if (r.ec != std::errc{}) return false;
            i = static_cast<size_t>(r.ptr - s.data());
            return true;
        };
        while (true) {
            Part p;
            const bool escaped = i < s.size() && s[i] == '\\';
            if (escaped) {
                const size_t end = std::min(s.find(' ', i), s.size());
                p.name = s.substr(i + 1, end - i - 1);
                for (i = end; i < s.size() && s[i] == ' ';) ++i;
            } else {
                const size_t from = i;
                while (i < s.size() && (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '_' || s[i] == '$')) ++i;
                p.name = s.substr(from, i - from);
            }
            if (p.name.empty()) return false;
            while (i < s.size() && s[i] == '[') {
                if (select) return false; // a part-select comes last
                ++i;
                int32_t a = 0, b = 0;
                if (!number(a)) return false;
                if (i < s.size() && s[i] == ':') {
                    ++i;
                    if (!number(b)) return false;
                    select = Range{a, b};
                } else p.index.push_back(a);
                if (i >= s.size() || s[i] != ']') return false;
                ++i;
            }
            const bool last = i == s.size();
            const bool package = s.substr(i, 2) == "::";
            p.package = package;
            parts.push_back(std::move(p));
            if (last) return true;
            if (select) return false;
            if (package) i += 2;
            else if (s[i] == '.') ++i;
            else return false;
            if (i == s.size()) return package; // `pkg::` alone names the package
        }
    }
    static const Scope* child(const std::vector<Scope*>& in, const Part& p) {
        for (const Scope* s : in)
            if (s->name == p.name && (s->indexed ? p.index.size() == 1 && p.index[0] == s->index : p.index.empty()) &&
                (!p.package || s->is == Scope::Is::Package)) return s;
        return nullptr;
    }
    static const Var* variable(const std::vector<Var*>& in, const std::string& name) {
        for (const Var* v : in) if (v->name == name) return v;
        return nullptr;
    }
    std::unique_ptr<Obj> walk_members(std::unique_ptr<Obj> o, const std::vector<Part>& parts, size_t i, const std::optional<Range>& select) {
        for (;; ++i) {
            for (int32_t n : parts[i].index) if (!o || !(o = at(*o, n))) return nullptr;
            if (i + 1 == parts.size()) break;
            const Member* m = find_member(*o, parts[i + 1].name);
            if (!m) return nullptr;
            o = member(*o, *m);
        }
        return select ? part(*o, select->left, select->right) : std::move(o);
    }
    static const Member* find_member(const Obj& o, const std::string& name) {
        if (o.aggregate()) for (const Member& m : o.type->members) if (m.name == name) return &m;
        return nullptr;
    }
    std::unique_ptr<Obj> lookup(std::string_view text, const Obj* from) {
        std::vector<Part> parts;
        std::optional<Range> select;
        if (text.empty() || !parse(text, parts, select)) return nullptr;
        if (parts[0].name == "$root" && parts.size() > 1) { parts.erase(parts.begin()); from = nullptr; }
        if (from && from->is == Obj::Is::Var) {
            const Member* m = find_member(*from, parts[0].name);
            return m ? walk_members(member(*from, *m), parts, 0, select) : nullptr;
        }
        const Scope* scope = from ? from->scope : nullptr;
        size_t i = 0;
        bool port_only = false;
        if (!scope) {
            if (!root_.empty() && parts.size() > 1 && parts[0].name == root_ && !child(tops_, parts[0])) ++i;
            if (parts[i].name == "TOP" && i + 1 < parts.size()) { ++i; port_only = true; }
        }
        for (; i < parts.size(); ++i) {
            if (!port_only) {
                if (const Scope* s = child(scope ? scope->children : tops_, parts[i])) {
                    scope = s;
                    if (i + 1 < parts.size()) continue;
                    return select ? nullptr : make(s);
                }
            }
            const Var* v = nullptr;
            if (scope) v = variable(scope->vars, parts[i].name);
            else
                for (const Scope* top : tops_)
                    if (const Var* c = variable(top->vars, parts[i].name); c && (c->flags & VAR_TOP_PORT)) { v = c; break; }
            if (!v) return nullptr;
            auto o = make(v);
            // A path into a port's member goes through the module that declares it.
            if (scope && i + 1 < parts.size() && (v->flags & VAR_TOP_PORT)) o->full = full_name(scope) + "." + o->name;
            return walk_members(std::move(o), parts, i, select);
        }
        return nullptr;
    }

    // ---- iteration ----
    vpiHandle iterate(std::vector<std::unique_ptr<Obj>> items) {
        auto o = make(Obj::Is::Iterator);
        o->items = std::move(items);
        return give(std::move(o));
    }
    const std::vector<Scope*>& tops() const { return tops_; }
    const std::deque<Scope>& scopes() const { return scopes_; }
    std::shared_ptr<void>& names() { return names_; }

    // ---- values ----
    static char* where(const Obj& o) { return o.var->base + (o.bit >> 3); }
    static bool textual(const Obj& o) { return o.type->kind == Kind::String; }
    static bool real(const Obj& o) { return o.type->kind == Kind::Real || o.type->kind == Kind::ShortReal; }
    static double read_real(const Obj& o) {
        if (o.type->kind == Kind::Real) { double d; std::memcpy(&d, where(o), sizeof d); return d; }
        float f; std::memcpy(&f, where(o), sizeof f); return f;
    }
    static Words read(const Obj& o) { return read_words(o.var->base, o.bit, o.bits()); }
    bool accepts(const Obj& o, int32_t format, bool reading) {
        bool good = false;
        if (o.array() || o.aggregate()) good = false;
        else switch (format) {
            case vpiSuppressVal: good = true; break;
            case vpiRealVal: good = real(o); break;
            case vpiStringVal: good = textual(o) ? reading || !(o.var->flags & VAR_PARAM) : !real(o); break;
            case vpiDecStrVal: good = !real(o) && !textual(o) && (reading || o.type->width <= 64); break;
            case vpiVectorVal: case vpiBinStrVal: case vpiOctStrVal: case vpiHexStrVal: case vpiIntVal: case vpiScalarVal:
                good = !real(o) && !textual(o); break;
            default: break;
        }
        if (good && format == vpiDecStrVal && o.type->width > 64) good = false;
        // Programs compare Verilator's messages, which name its own routine here.
        if (!good) raise(vpiError, "%s: Unsupported format (%s) for '%s'",
                         product_ == "Verilator" ? "vl_check_format" : reading ? "vpi_get_value" : "vpi_put_value",
                         format_name(format), o.full_name().c_str());
        return good;
    }
    static std::string digits(const Words& w, int64_t width, unsigned per) {
        std::string s;
        for (int64_t i = (width + per - 1) / per; i-- > 0;) s += "0123456789abcdef"[field(w, i * per, per)];
        return s;
    }
    char* keep(std::string s) { return keep(std::move(s), text_); }
    static char* keep(std::string s, std::string& in) { in = std::move(s); return in.data(); }
    void get(const Obj& o, p_vpi_value v) {
        if (!accepts(o, v->format, true) || v->format == vpiSuppressVal) return;
        if (v->format == vpiRealVal) { v->value.real = read_real(o); return; }
        if (textual(o)) { v->value.str = keep(*reinterpret_cast<const std::string*>(where(o))); return; }
        format_words(read(o), o.bits(), v);
    }
    void format_words(const Words& w, int64_t width, p_vpi_value v) {
        switch (v->format) {
            case vpiBinStrVal: v->value.str = keep(digits(w, width, 1)); break;
            case vpiOctStrVal: v->value.str = keep(digits(w, width, 3)); break;
            case vpiHexStrVal: v->value.str = keep(digits(w, width, 4)); break;
            case vpiDecStrVal: v->value.str = keep(std::to_string(w[0])); break;
            case vpiIntVal: v->value.integer = static_cast<PLI_INT32>(w[0]); break;
            case vpiScalarVal: v->value.scalar = w[0] & 1 ? vpi1 : vpi0; break;
            case vpiStringVal: {
                std::string s;
                for (int64_t i = (width + 7) / 8; i-- > 0;) {
                    const char c = static_cast<char>(field(w, i * 8, 8));
                    s += c ? c : ' '; // the padding above a short text
                }
                v->value.str = keep(std::move(s));
                break;
            }
            case vpiVectorVal: {
                vector_.resize(static_cast<size_t>((width + 31) / 32));
                for (size_t i = 0; i < vector_.size(); ++i)
                    vector_[i] = {static_cast<PLI_UINT32>(w[i / 2] >> (i % 2 * 32)), 0};
                v->value.vector = vector_.data();
                break;
            }
            default: break;
        }
    }
    // Decodes a caller's value for a `width`-bit target. X and Z become 0, as everywhere in a two-state model.
    bool decode(const Obj& o, const s_vpi_value& v, Words& w, bool forcing = false) {
        const int64_t width = o.bits();
        w.assign(static_cast<size_t>(std::max<int64_t>(1, (width + 63) / 64)), 0);
        // Verilator reports a bad forced value under the name of the variable that holds it.
        const std::string full = o.full_name() + (forcing && product_ == "Verilator" ? "__VforceVal" : "");
        if (v.format == vpiSuppressVal) {
            raise(vpiError, "vpi_put_value: Unsupported format (%s) as requested for '%s'", format_name(v.format), full.c_str());
            return false;
        }
        const bool text = v.format == vpiBinStrVal || v.format == vpiOctStrVal || v.format == vpiHexStrVal ||
                          v.format == vpiDecStrVal || v.format == vpiStringVal;
        if ((text && !v.value.str) || (v.format == vpiVectorVal && !v.value.vector)) {
            raise(vpiWarning, "vpi_put_value: Ignoring null %s value for '%s'", format_name(v.format), full.c_str());
            return false;
        }
        switch (v.format) {
            case vpiVectorVal:
                for (int64_t i = 0; i < (width + 31) / 32; ++i)
                    w[static_cast<size_t>(i / 2)] |= static_cast<uint64_t>(v.value.vector[i].aval & ~v.value.vector[i].bval) << (i % 2 * 32);
                return true;
            case vpiIntVal: {
                // Sign-extended to the width of the target.
                if (v.value.integer < 0) std::fill(w.begin(), w.end(), ~uint64_t{0});
                w[0] = static_cast<uint64_t>(static_cast<int64_t>(v.value.integer));
                return true;
            }
            case vpiScalarVal: w[0] = v.value.scalar == vpi1; return true;
            case vpiStringVal: {
                const std::string_view s = v.value.str;
                for (int64_t i = 0; i < (width + 7) / 8 && i < static_cast<int64_t>(s.size()); ++i)
                    set_field(w, i * 8, 8, static_cast<uint8_t>(s[s.size() - 1 - static_cast<size_t>(i)]));
                return true;
            }
            case vpiDecStrVal: {
                const std::string_view s = v.value.str;
                const size_t from = std::min(s.find_first_not_of(' '), s.size());
                const auto r = std::from_chars(s.data() + from, s.data() + s.size(), w[0]);
                if (r.ec != std::errc{}) {
                    raise(vpiError, "vpi_put_value: Parsing failed for '%s' as value %s for '%s'", v.value.str, format_name(v.format), full.c_str());
                    return false;
                }
                if (r.ptr != s.data() + s.size())
                    raise(vpiWarning, "vpi_put_value: Trailing garbage '%s' in '%s' as value %s for '%s'", r.ptr, v.value.str, format_name(v.format), full.c_str());
                return true;
            }
            default: break;
        }
        const unsigned per = v.format == vpiBinStrVal ? 1 : v.format == vpiOctStrVal ? 3 : 4;
        std::string_view s = v.value.str;
        if (per == 4 && s.size() > 1 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s.remove_prefix(2);
        for (int64_t i = 0; i < (width + per - 1) / per && i < static_cast<int64_t>(s.size()); ++i) {
            const char c = s[s.size() - 1 - static_cast<size_t>(i)];
            const char l = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            const unsigned d = l >= '0' && l <= '9' ? static_cast<unsigned>(l - '0') : l >= 'a' && l <= 'f' ? static_cast<unsigned>(l - 'a') + 10 : 16;
            if (d < (1u << per)) set_field(w, i * per, per, d);
            else if (per != 1 && c != '_')
                raise(vpiWarning, "vpi_put_value: Non %s character '%c' in '%s' as value %s for '%s'", per == 3 ? "octal" : "hex", c,
                      v.value.str, format_name(v.format), full.c_str());
        }
        return true;
    }
    vpiHandle put(vpiHandle handle, p_vpi_value v, int32_t flags) {
        if (!v) { raise(vpiWarning, "Ignoring vpi_put_value with null value pointer"); return nullptr; }
        Obj* o = find(handle);
        if (!o || (o->is != Obj::Is::Var && o->is != Obj::Is::Const)) {
            raise(vpiError, "vpi_put_value: Unsupported vpiHandle (%p)", static_cast<void*>(handle));
            return nullptr;
        }
        if (o->is == Obj::Is::Const || (o->var->flags & VAR_PARAM)) {
            raise(vpiWarning, "vpi_put_value: Ignoring value for %s '%s'", object_name(object_type(*o)),
                  o->is == Obj::Is::Const ? std::to_string(o->number).c_str() : o->full_name().c_str());
            return nullptr;
        }
        const std::string full = o->full_name();
        if (!(o->var->flags & VAR_WRITABLE)) {
            raise(vpiError, "vpi_put_value was used on signal marked read-only, use public_flat_rw instead for '%s'", full.c_str());
            return nullptr;
        }
        const int32_t mode = flags & 0xfff;
        const bool forcing = mode == vpiForceFlag, releasing = mode == vpiReleaseFlag;
        if ((forcing || releasing) && !(o->var->flags & VAR_FORCEABLE)) {
            raise(vpiError, "vpi_put_value used with %s on non-forceable signal '%s'", forcing ? "vpiForceFlag" : "vpiReleaseFlag", full.c_str());
            return nullptr;
        }
        if (!accepts(*o, v->format, false)) return nullptr;
        if (mode == vpiInertialDelay) {
            Pending p;
            p.object = copy(*o);
            p.format = v->format;
            if (v->format == vpiRealVal) p.real = v->value.real;
            else if (textual(*o)) {
                if (!v->value.str) { raise(vpiWarning, "vpi_put_value: Ignoring null value for '%s' with vpiInertialDelay", full.c_str()); return nullptr; }
                p.text = v->value.str;
            } else if (v->format == vpiSuppressVal || !decode(*o, *v, p.words)) {
                raise(vpiWarning, "vpi_put_value: Unsupported p_vpi_value as requested for '%s' with vpiInertialDelay", full.c_str());
                return nullptr;
            }
            pending_.push_back(std::move(p));
            return handle;
        }
        if ((forcing || releasing) && o->var->force_unlink) o->var->force_unlink();
        if (releasing) {
            if (o->var->force_on) {
                write_words(o->var->force_on, o->bit, o->bits(), {});
                changed();
                // A net goes back to its drivers at once; a variable keeps the value until it is next assigned.
                if ((o->var->flags & VAR_CONTINUOUS) && settle_) settle_();
            }
            get(*o, v);
            return handle;
        }
        if (v->format == vpiRealVal) {
            uint64_t raw = 0;
            if (o->type->kind == Kind::Real) std::memcpy(&raw, &v->value.real, sizeof raw);
            else { const auto f = static_cast<float>(v->value.real); std::memcpy(&raw, &f, sizeof f); }
            store(*o, {raw}, forcing);
        } else if (textual(*o)) {
            if (!v->value.str) { raise(vpiWarning, "vpi_put_value: Ignoring null value for '%s'", full.c_str()); return nullptr; }
            *reinterpret_cast<std::string*>(where(*o)) = v->value.str;
            changed();
        } else {
            Words w;
            if (!decode(*o, *v, w, forcing)) return nullptr;
            store(*o, w, forcing);
        }
        return handle;
    }
    void store(const Obj& o, Words w, bool forcing = false) {
        const int64_t width = o.bits();
        if (o.var->force_on) {
            if (forcing) {
                write_words(o.var->force_value, o.bit, width, w);
                write_words(o.var->force_on, o.bit, width, Words(w.size(), ~uint64_t{0}));
            } else { // An active force outranks a deposit.
                const Words on = read_words(o.var->force_on, o.bit, width), now = read(o);
                for (size_t i = 0; i < w.size(); ++i) w[i] = (w[i] & ~on[i]) | (now[i] & on[i]);
            }
        }
        write_words(o.var->base, o.bit, width, w);
        changed();
    }
    void changed() { vsim_rt::g_dirty = true; eval_needed_ = true; }
    void inertial() {
        auto queue = std::move(pending_);
        pending_.clear();
        for (auto& p : queue) {
            if (textual(*p.object)) { *reinterpret_cast<std::string*>(where(*p.object)) = p.text; changed(); continue; }
            if (p.format == vpiRealVal) {
                p.words.assign(1, 0);
                if (p.object->type->kind == Kind::Real) std::memcpy(p.words.data(), &p.real, sizeof p.real);
                else { const auto f = static_cast<float>(p.real); std::memcpy(p.words.data(), &f, sizeof f); }
            }
            store(*p.object, std::move(p.words));
        }
    }
    bool eval_needed() const { return eval_needed_; }
    void clear_eval_needed() { eval_needed_ = false; }

    // ---- arrays of values (IEEE 1800-2023 38.16, 38.33) ----
    // Elements go from the given index towards the right bound's end of the storage and wrap around.
    const Obj* array_target(const char* who, vpiHandle h, const s_vpi_arrayvalue* v, const PLI_INT32* first, PLI_UINT32 count) {
        if (!v || !first) { raise(vpiWarning, "Ignoring %s with null %s pointer", who, v ? "index" : "value"); return nullptr; }
        const Obj* o = find(h, Obj::Is::Var);
        if (!o) { raise(vpiError, "%s: Unsupported vpiHandle (%p)", who, static_cast<void*>(h)); return nullptr; }
        const std::string full = o->full_name();
        if (object_type(*o) != vpiRegArray || o->type->aggregate()) {
            raise(vpiError, "%s: Unsupported type (%s, %s)", who, full.c_str(), object_name(object_type(*o)));
            return nullptr;
        }
        const Range& r = *o->current_range();
        if (!r.holds(first[0])) {
            raise(vpiError, "%s: Index %d for object '%s' is out of bounds [%d,%d]", who, first[0], full.c_str(), r.low(), r.high());
            return nullptr;
        }
        const bool plain = o->type->kind == Kind::Vector && o->open_dims() == 1;
        bool good = plain;
        switch (v->format) {
            case vpiShortIntVal: good = plain && o->type->width <= 16; break;
            case vpiIntVal: good = plain && o->type->width <= 32; break;
            case vpiLongIntVal: good = plain && o->type->width <= 64; break;
            case vpiVectorVal: case vpiRawTwoStateVal: case vpiRawFourStateVal: break;
            default: good = false; break;
        }
        if (!good) { raise(vpiError, "%s: Unsupported format (%s) as requested for '%s'", who, format_name(v->format), full.c_str()); return nullptr; }
        if (count > static_cast<uint64_t>(o->size())) {
            raise(vpiError, "%s: Requested elements (%u) exceed array size (%lld)", who, count, static_cast<long long>(o->size()));
            return nullptr;
        }
        return o;
    }
    template<class F> static void each_element(const Obj& o, bool mirrored, int32_t first, PLI_UINT32 count, F visit) {
        const Dim& d = (*o.dims)[o.index.size()];
        const bool up = d.range.left <= d.range.right;
        // IEEE 1800-2023 38.35 counts from the element named by index_p. For a descending range Verilator counts
        // from its mirror image instead, and programs written for it depend on that.
        int32_t i = !up && mirrored ? d.range.left + d.range.right - first : first;
        for (PLI_UINT32 k = 0; k < count; ++k) {
            visit(k, o.bit + d.origin + (static_cast<int64_t>(i) - d.range.low()) * d.step);
            if (up) i = i == d.range.right ? d.range.left : i + 1;
            else i = i == d.range.right ? d.range.left : i - 1;
        }
    }
    void get_array(vpiHandle h, p_vpi_arrayvalue v, const PLI_INT32* first, PLI_UINT32 count) {
        const Obj* o = array_target("vpi_get_value_array", h, v, first, count);
        if (!o) return;
        if (v->flags & vpiUserAllocFlag) { raise(vpiError, "vpi_get_value_array: Unsupported vpiUserAllocFlag (%x)", v->flags); return; }
        const int64_t width = o->type->width;
        const size_t bytes = static_cast<size_t>((width + 7) / 8), words = static_cast<size_t>((width + 31) / 32);
        const size_t each = v->format == vpiShortIntVal ? 2 : v->format == vpiIntVal ? 4 : v->format == vpiLongIntVal ? 8
            : v->format == vpiVectorVal ? words * sizeof(s_vpi_vecval) : v->format == vpiRawTwoStateVal ? bytes : 2 * bytes;
        array_.assign((each * count + 7) / 8 + 1, 0);
        auto* out = reinterpret_cast<char*>(array_.data());
        v->value.rawvals = out;
        each_element(*o, product_ == "Verilator", first[0], count, [&](PLI_UINT32 k, int64_t bit) {
            const Words w = read_words(o->var->base, bit, width);
            char* to = out + k * each;
            if (v->format == vpiVectorVal)
                for (size_t i = 0; i < words; ++i) {
                    const s_vpi_vecval c{static_cast<PLI_UINT32>(w[i / 2] >> (i % 2 * 32)), 0};
                    std::memcpy(to + i * sizeof c, &c, sizeof c);
                }
            else std::memcpy(to, w.data(), std::min(each, bytes));
        });
    }
    void put_array(vpiHandle h, p_vpi_arrayvalue v, const PLI_INT32* first, PLI_UINT32 count) {
        const Obj* o = array_target("vpi_put_value_array", h, v, first, count);
        if (!o) return;
        if (!(o->var->flags & VAR_WRITABLE) || (o->var->flags & VAR_PARAM)) {
            raise(vpiError, "Ignoring vpi_put_value_array to signal marked read-only, use public_flat_rw instead: '%s'", o->full_name().c_str());
            return;
        }
        if (v->flags & (vpiPropagateOff | vpiOneValue)) { raise(vpiError, "vpi_put_value_array: Unsupported flags (%x)", v->flags); return; }
        if (!v->value.rawvals) { raise(vpiWarning, "Ignoring vpi_put_value_array with null value array"); return; }
        const int64_t width = o->type->width;
        const size_t bytes = static_cast<size_t>((width + 7) / 8), words = static_cast<size_t>((width + 31) / 32);
        each_element(*o, product_ == "Verilator", first[0], count, [&](PLI_UINT32 k, int64_t bit) {
            Words w(static_cast<size_t>((width + 63) / 64), 0);
            switch (v->format) {
                case vpiShortIntVal: w[0] = static_cast<uint16_t>(v->value.shortints[k]); break;
                case vpiIntVal: w[0] = static_cast<uint32_t>(v->value.integers[k]); break;
                case vpiLongIntVal: w[0] = static_cast<uint64_t>(v->value.longints[k]); break;
                case vpiVectorVal:
                    for (size_t i = 0; i < words; ++i) {
                        const auto& c = v->value.vectors[k * words + i];
                        w[i / 2] |= static_cast<uint64_t>(c.aval) << (i % 2 * 32);
                    }
                    break;
                default: std::memcpy(w.data(), v->value.rawvals + k * bytes * (v->format == vpiRawFourStateVal ? 2 : 1), bytes); break;
            }
            write_words(o->var->base, bit, width, w);
        });
        changed();
    }

    // ---- callbacks ----
    uint64_t now() const { return (context_ ? context_ : Verilated::defaultContextp())->time(); }
    static bool timed(int32_t reason) {
        return reason == cbAfterDelay || reason == cbReadOnlySynch || reason == cbReadWriteSynch || reason == cbAtStartOfSimTime ||
               reason == cbAtEndOfSimTime || reason == cbNextSimTime;
    }
    vpiHandle add_callback(p_cb_data data) {
        if (!data) { raise(vpiWarning, "vpi_register_cb: callback data pointer is null"); return nullptr; }
        switch (data->reason) {
            case cbAfterDelay: case cbReadOnlySynch: case cbReadWriteSynch: case cbAtStartOfSimTime: case cbAtEndOfSimTime:
                if (!data->time) { raise(vpiWarning, "vpi_register_cb: %s needs a time", reason_name(data->reason)); return nullptr; }
                break;
            case cbNextSimTime: case cbStartOfSimulation: case cbEndOfSimulation: case cbValueChange: case cbEnterInteractive:
            case cbExitInteractive: case cbInteractiveScopeChange: case cbPLIError: break;
            default:
                raise(vpiWarning, "vpi_register_cb: Unsupported callback type %s", reason_name(data->reason));
                return nullptr;
        }
        if (!data->cb_rtn) { raise(vpiWarning, "vpi_register_cb: callback routine pointer is null"); return nullptr; }
        auto cb = std::make_shared<Callback>();
        const uint64_t id = ++last_callback_;
        cb->data = *data;
        cb->data.obj = nullptr;
        if (data->time) { cb->time = *data->time; cb->data.time = &cb->time; }
        if (data->value) { cb->value = *data->value; cb->data.value = &cb->value; }
        if (data->reason == cbValueChange) {
            const Obj* o = find(data->obj, Obj::Is::Var);
            if (!o) { raise(vpiWarning, "vpi_register_cb: cbValueChange needs a signal"); return nullptr; }
            cb->object = copy(*o);
            watched_.emplace(cb->object.get(), cb->object.get());
            cb->data.obj = reinterpret_cast<vpiHandle>(cb->object.get());
            snapshot(*o, cb->last, cb->last_text);
        }
        if (timed(data->reason)) {
            const uint64_t t = data->time ? (static_cast<uint64_t>(data->time->high) << 32) | data->time->low : 0;
            const bool absolute = data->reason == cbAtStartOfSimTime || data->reason == cbAtEndOfSimTime;
            cb->due = data->reason == cbNextSimTime ? now() + 1 : absolute ? t : now() + t;
        }
        auto o = make(Obj::Is::Callback);
        o->callback = id;
        callbacks_.emplace(id, std::move(cb));
        return give(std::move(o));
    }
    bool remove_callback(vpiHandle h) {
        const Obj* o = find(h, Obj::Is::Callback);
        if (!o) return false;
        drop(o->callback);
        release(h);
        return true;
    }
    // Calls and retires what is due. A callback registered meanwhile waits for the next call.
    bool run(int32_t reason) {
        std::vector<std::pair<uint64_t, uint64_t>> due;
        const uint64_t t = now();
        for (const auto& [id, cb] : callbacks_)
            if (cb->data.reason == reason && (!timed(reason) || cb->due <= t)) due.emplace_back(cb->due, id);
        std::sort(due.begin(), due.end());
        const bool keep = reason == cbPLIError; // stays until it is removed
        bool any = false;
        for (const auto& [when, id] : due) {
            const auto it = callbacks_.find(id);
            if (it == callbacks_.end()) continue; // removed by an earlier one
            if (keep) {
                if (std::find(running_.begin(), running_.end(), id) != running_.end()) continue; // an error inside the handler
                running_.push_back(id);
                s_cb_data data = it->second->data;
                data.cb_rtn(&data);
                running_.pop_back();
            } else {
                const std::shared_ptr<Callback> cb = it->second;
                callbacks_.erase(it);
                invoke(*cb, nullptr);
            }
            any = true;
        }
        return any;
    }
    bool run_value_changes() {
        std::vector<uint64_t> ids;
        for (const auto& [id, cb] : callbacks_) if (cb->data.reason == cbValueChange) ids.push_back(id);
        bool any = false;
        for (uint64_t id : ids) {
            const auto it = callbacks_.find(id);
            if (it == callbacks_.end()) continue; // removed by an earlier one
            const std::shared_ptr<Callback> cb = it->second;
            Words words;
            std::string text;
            snapshot(*cb->object, words, text);
            if (words == cb->last && text == cb->last_text) continue;
            // For a whole array the routine gets the index and the value of the first element that changed.
            auto changed = copy(*cb->object);
            if (changed->array()) {
                size_t word = 0;
                std::string_view before = cb->last_text;
                find_change(changed, cb->last, word, before);
                cb->data.index = changed->index.empty() ? 0 : changed->index.back();
            }
            cb->last = std::move(words);
            cb->last_text = std::move(text);
            invoke(*cb, changed.get());
            // The object stays usable until the routine returns, even when that routine removed the callback.
            if (!callbacks_.contains(id)) watched_.erase(cb->object.get());
            any = true;
        }
        return any;
    }
    bool has_callbacks(int32_t reason) const {
        return std::any_of(callbacks_.begin(), callbacks_.end(), [&](const auto& c) { return c.second->data.reason == reason; });
    }
    uint64_t next_deadline() const {
        uint64_t best = ~uint64_t{0};
        for (const auto& [id, cb] : callbacks_)
            if (timed(cb->data.reason) && cb->data.reason != cbNextSimTime) best = std::min(best, cb->due);
        return best;
    }

    VerilatedContext* context() const { return context_ ? context_ : Verilated::defaultContextp(); }
    char* product() { return product_.data(); }
    // Ends the process with a failing status. Hosts with a main program of their own do not look at how the model ended.
    [[noreturn]] static void abort() {
        std::printf("Aborting...\n");
        std::fflush(nullptr);
        std::_Exit(1);
    }
    // $stop from an application ends the process, as it does in Verilator: nothing can unwind through its frames.
    [[noreturn]] static void stop() {
        std::printf("%%Error: Verilog $stop\n");
        abort();
    }
    const Scope* scope_of(vpiHandle h) { const Obj* o = find(h, Obj::Is::Scope); return o ? o->scope : nullptr; }

private:
    struct Pending { std::unique_ptr<Obj> object; int32_t format = 0; Words words; std::string text; double real = 0; };

    void snapshot(const Obj& o, Words& words, std::string& text) {
        if (o.aggregate()) return; // Verilog has no value change on a whole aggregate here
        if (o.array()) { // element after element, in index order
            const Range& r = *o.current_range();
            for (int32_t i = r.low(); i <= r.high(); ++i)
                if (auto element = at(o, i)) snapshot(*element, words, text);
            return;
        }
        if (textual(o)) { text += *reinterpret_cast<const std::string*>(where(o)); text += '\0'; }
        else { const Words w = read(o); words.insert(words.end(), w.begin(), w.end()); }
    }
    // Narrows an array to its lowest element that differs from the snapshot, which `word` and `before` walk through.
    bool find_change(std::unique_ptr<Obj>& from, const Words& last, size_t& word, std::string_view& before) {
        const Range r = *from->current_range();
        for (int32_t i = r.low(); i <= r.high(); ++i) {
            auto element = at(*from, i);
            if (!element) return false;
            bool changed;
            if (element->array()) changed = find_change(element, last, word, before);
            else {
                Words w;
                std::string s;
                snapshot(*element, w, s);
                changed = !std::equal(w.begin(), w.end(), last.begin() + static_cast<ptrdiff_t>(word)) || !before.starts_with(s);
                word += w.size();
                before.remove_prefix(std::min(before.size(), s.size()));
            }
            if (changed) { from = std::move(element); return true; }
        }
        return false;
    }
    void drop(uint64_t id) {
        const auto it = callbacks_.find(id);
        if (it == callbacks_.end()) return;
        if (it->second->object && it->second.use_count() == 1) watched_.erase(it->second->object.get());
        callbacks_.erase(it);
    }
    void invoke(Callback& cb, const Obj* changed) {
        if (cb.data.time) {
            const uint64_t t = now();
            if (cb.time.type == vpiScaledRealTime) cb.time.real = static_cast<double>(t);
            else if (cb.time.type == vpiSimTime) { cb.time.high = static_cast<PLI_UINT32>(t >> 32); cb.time.low = static_cast<PLI_UINT32>(t); }
        }
        if (changed && cb.data.value && !changed->array() && !changed->aggregate()) get(*changed, &cb.value);
        cb.data.cb_rtn(&cb.data);
    }
    void clear() {
        for (auto& [p, o] : live_) if (o->is != Obj::Is::Callback) { o->is = Obj::Is::Stale; o->items.clear(); }
        for (auto it = callbacks_.begin(); it != callbacks_.end();) it = it->second->object ? callbacks_.erase(it) : std::next(it);
        watched_.clear();
        pending_.clear();
        tops_.clear(); scopes_.clear(); vars_.clear(); types_.clear(); constants_.clear(); texts_.clear(); text_arrays_.clear();
        context_ = nullptr; model_ = nullptr; settle_ = nullptr; root_.clear();
        names_.reset();
    }

    VerilatedContext* context_ = nullptr;
    const void* model_ = nullptr;
    std::shared_ptr<void> names_; // The description as Verilator's scope and variable classes, once asked for.
    std::string root_, product_ = "VeloSim";
    std::function<void()> settle_;
    std::deque<Type> types_;
    std::deque<Scope> scopes_;
    std::deque<Var> vars_;
    std::deque<std::vector<uint64_t>> constants_;
    std::deque<std::string> texts_;
    std::deque<std::vector<std::string>> text_arrays_;
    std::vector<Scope*> tops_;
    std::unordered_map<const Obj*, std::unique_ptr<Obj>> live_;
    std::map<uint64_t, std::shared_ptr<Callback>> callbacks_;
    std::unordered_map<const Obj*, Obj*> watched_; // the callbacks' own copies
    std::vector<uint64_t> running_;
    uint64_t last_callback_ = 0;
    std::vector<Pending> pending_;
    bool eval_needed_ = false;
    // Results handed to the caller stay valid until the next call that returns the same kind.
    std::string text_;
    std::vector<s_vpi_vecval> vector_;
    std::vector<uint64_t> array_;
    char message_[4096] = "", code_[1] = "", file_[1] = "";
    s_vpi_error_info error_{};
    bool failed_ = false;
};

} // namespace vsim_vpi

// ---------------------------------------------------------------------------------------------------------------
// VPI C API (IEEE 1800-2023 clause 38)
// ---------------------------------------------------------------------------------------------------------------
#define VS_VPI_ENTER auto& d = vsim_vpi::Design::instance(); d.ok()
#define VS_VPI_MISSING() (d.raise(vpiError, "Unsupported VPI function: %s", __func__))

extern "C" {

inline VS_VPI_EXPORT vpiHandle vpi_handle_by_name(PLI_BYTE8* name, vpiHandle scope) {
    VS_VPI_ENTER;
    using Is = vsim_vpi::Obj::Is;
    if (!name) return nullptr;
    const auto* from = d.find(scope);
    if (from && from->is != Is::Scope && from->is != Is::Var) from = nullptr;
    return d.give(d.lookup(name, from));
}
inline VS_VPI_EXPORT vpiHandle vpi_handle_by_index(vpiHandle object, PLI_INT32 index) {
    VS_VPI_ENTER;
    const auto* o = d.find(object, vsim_vpi::Obj::Is::Var);
    if (!o) { d.raise(vpiInternal, "vpi_handle_by_index: cannot index vpiHandle (%p)", static_cast<void*>(object)); return nullptr; }
    return d.give(d.at(*o, index));
}
inline VS_VPI_EXPORT vpiHandle vpi_handle_by_multi_index(vpiHandle object, PLI_INT32 count, PLI_INT32* indices) {
    VS_VPI_ENTER;
    const auto* o = d.find(object, vsim_vpi::Obj::Is::Var);
    if (!o || !indices || count <= 0) return nullptr;
    auto at = d.copy(*o);
    for (PLI_INT32 i = 0; at && i < count; ++i) at = d.at(*at, indices[i]);
    return d.give(std::move(at));
}
inline VS_VPI_EXPORT vpiHandle vpi_handle(PLI_INT32 relation, vpiHandle object) {
    VS_VPI_ENTER;
    using Is = vsim_vpi::Obj::Is;
    const auto* o = d.find(object);
    switch (relation) {
        case vpiLeftRange: case vpiRightRange: {
            const vsim_vpi::Range* r = nullptr;
            if (o && o->is == Is::Var) r = o->current_range();
            else if (o && o->is == Is::Range) r = &o->range;
            else {
                d.raise(vpiWarning, "vpi_handle: Unsupported vpiHandle (%p) for type %s, nothing will be returned", static_cast<void*>(object), vsim_vpi::relation_name(relation));
                return nullptr;
            }
            return r ? d.give(d.make_const(relation == vpiLeftRange ? r->left : r->right)) : nullptr;
        }
        case vpiIndex: return o && o->is == Is::Var && !o->index.empty() ? d.give(d.make_const(o->index.back())) : nullptr;
        case vpiScope: case vpiModule:
            if (o && o->is == Is::Var) return d.give(d.make(o->scope));
            if (o && o->is == Is::Scope && o->scope->parent) return d.give(d.make(o->scope->parent));
            return nullptr;
        case vpiParent: return o && o->is == Is::Var ? d.give(d.make(o->var)) : nullptr;
        default:
            d.raise(vpiWarning, "vpi_handle: Unsupported type %s, nothing will be returned", vsim_vpi::relation_name(relation));
            return nullptr;
    }
}
inline VS_VPI_EXPORT vpiHandle vpi_handle_multi(PLI_INT32, vpiHandle, vpiHandle, ...) { VS_VPI_ENTER; VS_VPI_MISSING(); return nullptr; }
inline VS_VPI_EXPORT vpiHandle vpi_iterate(PLI_INT32 kind, vpiHandle object) {
    VS_VPI_ENTER;
    using namespace vsim_vpi;
    using Is = Obj::Is;
    const Obj* o = d.find(object);
    const Scope* scope = o && o->is == Is::Scope ? o->scope : nullptr;
    const Obj* var = o && o->is == Is::Var ? o : nullptr;
    std::vector<std::unique_ptr<Obj>> items;
    switch (kind) {
        case vpiRange:
            if (!var) return nullptr;
            for (size_t i = var->index.size(); var->array() && i < var->dims->size(); ++i) {
                items.push_back(d.make(Is::Range));
                items.back()->range = (*var->dims)[i].range;
            }
            for (size_t i = var->packed_used; !var->array() && i < var->type->packed.size(); ++i) {
                items.push_back(d.make(Is::Range));
                items.back()->range = var->type->packed[i];
            }
            if (items.empty()) items.push_back(d.make(Is::Range)); // [0:0] for a single bit
            break;
        case vpiReg:
            if (scope) { for (const Var* v : scope->vars) items.push_back(d.make(v)); break; }
            if (!var) return nullptr;
            if (var->array()) items.push_back(d.copy(*var));
            // Expand one dimension at a time, right bound first.
            while (!items.empty() && items.front()->array()) {
                std::vector<std::unique_ptr<Obj>> next;
                for (const auto& i : items) {
                    const Range r = *i->current_range();
                    for (int64_t n = r.right; r.holds(static_cast<int32_t>(n)); n += r.left >= r.right ? 1 : -1)
                        next.push_back(d.at(*i, static_cast<int32_t>(n)));
                }
                items = std::move(next);
            }
            break;
        case vpiMember: {
            if (!var || !var->type->aggregate()) return nullptr;
            if (var->array()) return nullptr;
            for (const Member& m : var->type->members) items.push_back(d.member(*var, m));
            std::stable_sort(items.begin(), items.end(), [](const auto& a, const auto& b) { return a->name < b->name; });
            break;
        }
        case vpiParameter:
            if (!scope) return nullptr;
            for (const Var* v : scope->vars) if (v->flags & VAR_PARAM) items.push_back(d.make(v));
            break;
        case vpiModule: case vpiInternalScope: case vpiInstance: {
            if (kind == vpiInstance && object) return nullptr;
            const auto& in = scope ? scope->children : d.tops();
            if (in.empty()) return nullptr;
            for (const Scope* s : in)
                if (kind != vpiModule || s->is == Scope::Is::Module) items.push_back(d.make(s));
            break;
        }
        default:
            d.raise(vpiWarning, "vpi_iterate: Unsupported type %s, nothing will be returned", object_name(kind));
            return nullptr;
    }
    return d.iterate(std::move(items));
}
inline VS_VPI_EXPORT vpiHandle vpi_scan(vpiHandle iterator) {
    VS_VPI_ENTER;
    auto* o = d.find(iterator, vsim_vpi::Obj::Is::Iterator);
    if (!o) return nullptr;
    if (o->next < o->items.size()) return d.give(std::move(o->items[o->next++]));
    d.release(iterator); // IEEE 1800-2023 38.40: an exhausted iterator frees itself
    return nullptr;
}
inline VS_VPI_EXPORT PLI_INT32 vpi_release_handle(vpiHandle object) {
    VS_VPI_ENTER;
    if (!object) return 0;
    if (d.release(object)) return 1;
    d.raise(vpiInternal, "vpi_release_handle: %p is not a live handle; was it released twice?", static_cast<void*>(object));
    return 0;
}
inline VS_VPI_EXPORT PLI_INT32 vpi_free_object(vpiHandle object) { return vpi_release_handle(object); }
inline VS_VPI_EXPORT PLI_INT32 vpi_compare_objects(vpiHandle, vpiHandle) { VS_VPI_ENTER; VS_VPI_MISSING(); return 0; }

inline VS_VPI_EXPORT PLI_INT32 vpi_get(PLI_INT32 property, vpiHandle object) {
    VS_VPI_ENTER;
    using Is = vsim_vpi::Obj::Is;
    const auto* o = d.find(object);
    const auto* var = o && o->is == Is::Var ? o : nullptr;
    switch (property) {
        case vpiTimePrecision: return d.context()->timeprecision();
        case vpiTimeUnit: return o && o->is == Is::Scope ? o->scope->unit : d.context()->timeunit();
        case vpiType: return o ? d.object_type(*o) : vpiUndefined;
        case vpiConstType: return o ? d.constant_type(*o) : vpiUndefined;
        case vpiDirection: return var ? var->var->dir : vpiUndefined;
        case vpiScalar: case vpiVector: {
            if (!var) return vpiUndefined;
            const bool vector = !var->type->packed.empty() && var->current_range();
            return property == vpiVector ? vector : !vector;
        }
        case vpiSize: return var ? static_cast<PLI_INT32>(var->size()) : o && o->is == Is::Range ? static_cast<PLI_INT32>(o->range.size()) : vpiUndefined;
        case vpiSigned: return var ? var->type->sgn || d.real(*var) : vpiUndefined;
        case vpiPacked: if (var && var->type->aggregate()) return 0; break;
        default: break;
    }
    d.raise(vpiError, "vpi_get: Unsupported property %s, nothing will be returned", vsim_vpi::property_name(property));
    return vpiUndefined;
}
inline VS_VPI_EXPORT PLI_INT64 vpi_get64(PLI_INT32, vpiHandle) { VS_VPI_ENTER; VS_VPI_MISSING(); return vpiUndefined; }
inline VS_VPI_EXPORT PLI_BYTE8* vpi_get_str(PLI_INT32 property, vpiHandle object) {
    VS_VPI_ENTER;
    using Is = vsim_vpi::Obj::Is;
    const auto* o = d.find(object);
    if (!o) return nullptr;
    const bool scope = o->is == Is::Scope, var = o->is == Is::Var;
    switch (property) {
        case vpiName: return scope ? d.keep(d.scope_name(o->scope), o->name_text) : var ? d.keep(o->name, o->name_text) : nullptr;
        case vpiFullName: return scope ? d.keep(d.full_name(o->scope), o->full_text) : var ? d.keep(o->full_name(), o->full_text) : nullptr;
        case vpiDefName: return d.keep(scope ? o->scope->def : std::string());
        case vpiType: return d.keep(vsim_vpi::object_name(d.object_type(*o)));
        case vpiConstType: return d.keep(vsim_vpi::const_name(d.constant_type(*o)));
        default:
            d.raise(vpiWarning, "vpi_get_str: Unsupported type %s, nothing will be returned", vsim_vpi::property_name(property));
            return nullptr;
    }
}
inline VS_VPI_EXPORT void vpi_get_value(vpiHandle object, p_vpi_value value) {
    VS_VPI_ENTER;
    using Is = vsim_vpi::Obj::Is;
    if (!value) return;
    const auto* o = d.find(object);
    if (o && o->is == Is::Var) d.get(*o, value);
    else if (o && o->is == Is::Const) {
        if (value->format == vpiIntVal) value->value.integer = o->number;
        else d.raise(vpiError, "vpi_get_value: Unsupported format (%s) for a constant", vsim_vpi::format_name(value->format));
    } else d.raise(vpiError, "vpi_get_value: Unsupported vpiHandle (%p)", static_cast<void*>(object));
}
inline VS_VPI_EXPORT vpiHandle vpi_put_value(vpiHandle object, p_vpi_value value, p_vpi_time, PLI_INT32 flags) {
    VS_VPI_ENTER;
    return d.put(object, value, flags);
}
inline VS_VPI_EXPORT void vpi_get_value_array(vpiHandle object, p_vpi_arrayvalue value, PLI_INT32* index, PLI_UINT32 count) {
    VS_VPI_ENTER;
    if (object) d.get_array(object, value, index, count);
}
inline VS_VPI_EXPORT void vpi_put_value_array(vpiHandle object, p_vpi_arrayvalue value, PLI_INT32* index, PLI_UINT32 count) {
    VS_VPI_ENTER;
    d.put_array(object, value, index, count);
}
inline VS_VPI_EXPORT void vpi_get_delays(vpiHandle, p_vpi_delay) { VS_VPI_ENTER; VS_VPI_MISSING(); }
inline VS_VPI_EXPORT void vpi_put_delays(vpiHandle, p_vpi_delay) { VS_VPI_ENTER; VS_VPI_MISSING(); }

inline VS_VPI_EXPORT void vpi_get_time(vpiHandle object, p_vpi_time time) {
    VS_VPI_ENTER;
    if (!time) { d.raise(vpiWarning, "Ignoring vpi_get_time with null time pointer"); return; }
    const uint64_t t = d.now();
    if (time->type == vpiSimTime) {
        time->high = static_cast<PLI_UINT32>(t >> 32);
        time->low = static_cast<PLI_UINT32>(t);
    } else if (time->type == vpiScaledRealTime) {
        const auto* scope = d.scope_of(object);
        const int ticks = scope ? scope->unit - d.context()->timeprecision() : 0;
        // Dividing by an exact power of ten rounds once; multiplying by its inverse would round twice.
        time->real = ticks >= 0 ? static_cast<double>(t) / std::pow(10.0, ticks) : static_cast<double>(t) * std::pow(10.0, -ticks);
    } else d.raise(vpiError, "vpi_get_time: Unsupported type (%d)", time->type);
}
inline VS_VPI_EXPORT vpiHandle vpi_register_cb(p_cb_data data) { VS_VPI_ENTER; return d.add_callback(data); }
inline VS_VPI_EXPORT PLI_INT32 vpi_remove_cb(vpiHandle object) { VS_VPI_ENTER; return d.remove_callback(object); }
inline VS_VPI_EXPORT void vpi_get_cb_info(vpiHandle, p_cb_data) { VS_VPI_ENTER; VS_VPI_MISSING(); }
inline VS_VPI_EXPORT vpiHandle vpi_register_systf(p_vpi_systf_data) { VS_VPI_ENTER; VS_VPI_MISSING(); return nullptr; }
inline VS_VPI_EXPORT void vpi_get_systf_info(vpiHandle, p_vpi_systf_data) { VS_VPI_ENTER; VS_VPI_MISSING(); }

inline VS_VPI_EXPORT PLI_INT32 vpi_chk_error(p_vpi_error_info info) {
    const auto* e = vsim_vpi::Design::instance().error();
    if (!e) return 0;
    if (info) *info = *e;
    return e->level;
}
inline VS_VPI_EXPORT PLI_INT32 vpi_control(PLI_INT32 operation, ...) {
    VS_VPI_ENTER;
    switch (operation) {
        case vpiFinish:
            d.context()->gotFinish(true);
            return 1;
        case vpiStop: d.stop();
        default:
            d.raise(vpiWarning, "vpi_control: Unsupported type %s, ignoring", vsim_vpi::property_name(operation));
            return 0;
    }
}

inline VS_VPI_EXPORT PLI_INT32 vpi_vprintf(PLI_BYTE8* format, va_list args) { VS_VPI_ENTER; (void)d; return std::vprintf(format, args); }
inline VS_VPI_EXPORT PLI_INT32 vpi_printf(PLI_BYTE8* format, ...) {
    va_list args;
    va_start(args, format);
    const int n = vpi_vprintf(format, args);
    va_end(args);
    return n;
}
inline VS_VPI_EXPORT PLI_INT32 vpi_flush(void) { VS_VPI_ENTER; (void)d; return std::fflush(stdout) ? 1 : 0; }

// The descriptors are the ones that $fopen without a mode returns, so the design and the application can share them.
inline VS_VPI_EXPORT PLI_UINT32 vpi_mcd_open(PLI_BYTE8* path) {
    VS_VPI_ENTER;
    (void)d;
    return path ? vsim_rt::sv_fopen(path, "", false) : 0;
}
inline VS_VPI_EXPORT PLI_UINT32 vpi_mcd_close(PLI_UINT32 mcd) { VS_VPI_ENTER; (void)d; vsim_rt::sv_fclose(mcd); return 0; }
inline VS_VPI_EXPORT PLI_BYTE8* vpi_mcd_name(PLI_UINT32) { VS_VPI_ENTER; VS_VPI_MISSING(); return nullptr; }
inline VS_VPI_EXPORT PLI_INT32 vpi_mcd_vprintf(PLI_UINT32 mcd, PLI_BYTE8* format, va_list args) {
    VS_VPI_ENTER;
    (void)d;
    va_list again;
    va_copy(again, args);
    const int n = std::vsnprintf(nullptr, 0, format, again);
    va_end(again);
    if (n <= 0 || !mcd) return 0;
    std::string s(static_cast<size_t>(n) + 1, '\0');
    std::vsnprintf(s.data(), s.size(), format, args);
    s.pop_back();
    vsim_rt::sv_fwrite(mcd, s);
    return n;
}
inline VS_VPI_EXPORT PLI_INT32 vpi_mcd_printf(PLI_UINT32 mcd, PLI_BYTE8* format, ...) {
    va_list args;
    va_start(args, format);
    const int n = vpi_mcd_vprintf(mcd, format, args);
    va_end(args);
    return n;
}
inline VS_VPI_EXPORT PLI_INT32 vpi_mcd_flush(PLI_UINT32 mcd) {
    VS_VPI_ENTER;
    (void)d;
    if (!mcd) return 1;
    vsim_rt::sv_fflush(mcd, false);
    return 0;
}

inline VS_VPI_EXPORT PLI_INT32 vpi_get_data(PLI_INT32, PLI_BYTE8*, PLI_INT32) { VS_VPI_ENTER; VS_VPI_MISSING(); return 0; }
inline VS_VPI_EXPORT PLI_INT32 vpi_put_data(PLI_INT32, PLI_BYTE8*, PLI_INT32) { VS_VPI_ENTER; VS_VPI_MISSING(); return 0; }
inline VS_VPI_EXPORT void* vpi_get_userdata(vpiHandle) { VS_VPI_ENTER; VS_VPI_MISSING(); return nullptr; }
inline VS_VPI_EXPORT PLI_INT32 vpi_put_userdata(vpiHandle, void*) { VS_VPI_ENTER; VS_VPI_MISSING(); return 0; }

inline VS_VPI_EXPORT PLI_INT32 vpi_get_vlog_info(p_vpi_vlog_info info) {
    VS_VPI_ENTER;
    static char version[] = "1.0";
    static char* none[] = {nullptr};
    if (!info) return 0;
    char** argv = d.context()->argv();
    info->argc = d.context()->argc();
    info->argv = argv ? argv : none;
    info->product = d.product();
    info->version = version;
    return 1;
}
} // extern "C"
#undef VS_VPI_ENTER
#undef VS_VPI_MISSING

namespace vsim_vpi {
// A host library opened at run time finds these by name, so the program has to contain all of them.
inline void keep_exports() {
#define VS_K(f) reinterpret_cast<const void*>(&f)
    static const void* const keep[] = {VS_K(vpi_handle_by_name), VS_K(vpi_handle_by_index), VS_K(vpi_handle_by_multi_index),
        VS_K(vpi_handle), VS_K(vpi_handle_multi), VS_K(vpi_iterate), VS_K(vpi_scan), VS_K(vpi_release_handle), VS_K(vpi_free_object),
        VS_K(vpi_compare_objects), VS_K(vpi_get), VS_K(vpi_get64), VS_K(vpi_get_str), VS_K(vpi_get_value), VS_K(vpi_put_value),
        VS_K(vpi_get_value_array), VS_K(vpi_put_value_array), VS_K(vpi_get_delays), VS_K(vpi_put_delays), VS_K(vpi_get_time),
        VS_K(vpi_register_cb), VS_K(vpi_remove_cb), VS_K(vpi_get_cb_info), VS_K(vpi_register_systf), VS_K(vpi_get_systf_info),
        VS_K(vpi_chk_error), VS_K(vpi_control), VS_K(vpi_vprintf), VS_K(vpi_printf), VS_K(vpi_flush), VS_K(vpi_mcd_open),
        VS_K(vpi_mcd_close), VS_K(vpi_mcd_name), VS_K(vpi_mcd_vprintf), VS_K(vpi_mcd_printf), VS_K(vpi_mcd_flush),
        VS_K(vpi_get_data), VS_K(vpi_put_data), VS_K(vpi_get_userdata), VS_K(vpi_put_userdata), VS_K(vpi_get_vlog_info)};
#undef VS_K
    static const void* const* volatile sink = keep;
    (void)sink;
}
} // namespace vsim_vpi

// Callback dispatch for hosts that own the simulation loop.
struct VerilatedVpi {
    static vsim_vpi::Design& design() { return vsim_vpi::Design::instance(); }
    static bool callCbs(uint32_t reason) { return design().run(static_cast<int32_t>(reason)); }
    static void callTimedCbs() { design().run(cbAfterDelay); }
    static bool callValueCbs() { return design().run_value_changes(); }
    static uint64_t cbNextDeadline() { return design().next_deadline(); }
    static bool hasCbs(uint32_t reason) { return design().has_callbacks(static_cast<int32_t>(reason)); }
    static void doInertialPuts() { design().inertial(); }
    static bool evalNeeded() { return design().eval_needed(); }
    static void clearEvalNeeded() { design().clear_eval_needed(); }
    static void selfTest() {}
    static void dumpCbs() {}
};

// ---- the same description as Verilator's own scope and variable classes ----
enum VerilatedVarType : uint8_t {
    VLVT_UNKNOWN = 0, VLVT_PTR, VLVT_UINT8, VLVT_UINT16, VLVT_UINT32, VLVT_UINT64, VLVT_WDATA, VLVT_STRING, VLVT_REAL, VLVT_STRUCT, VLVT_UNION
};
struct VerilatedCStrCmp { bool operator()(const char* a, const char* b) const { return std::strcmp(a, b) < 0; } };

class VerilatedRange {
    vsim_vpi::Range range_;
public:
    explicit VerilatedRange(vsim_vpi::Range r) : range_(r) {}
    int left() const { return range_.left; }
    int right() const { return range_.right; }
    int low() const { return range_.low(); }
    int high() const { return range_.high(); }
    int elements() const { return static_cast<int>(range_.size()); }
    int increment() const { return left() >= right() ? 1 : -1; }
};

class VerilatedVar {
    const vsim_vpi::Var* var_;
    std::vector<VerilatedRange> ranges_; // unpacked, then packed
public:
    explicit VerilatedVar(const vsim_vpi::Var& v) : var_(&v) {
        for (const auto& d : v.dims) ranges_.emplace_back(d.range);
        for (const auto& r : v.type->packed) ranges_.emplace_back(r);
    }
    const char* name() const { return var_->name.c_str(); }
    void* datap() const { return var_->base; }
    bool isParam() const { return var_->flags & vsim_vpi::VAR_PARAM; }
    bool isPublicRW() const { return var_->flags & vsim_vpi::VAR_WRITABLE; }
    bool isForceable() const { return var_->flags & vsim_vpi::VAR_FORCEABLE; }
    bool isContinuously() const { return var_->flags & vsim_vpi::VAR_CONTINUOUS; }
    bool isNet() const { return var_->flags & vsim_vpi::VAR_NET; }
    bool isSigned() const { return var_->type->sgn; }
    bool isBitVar() const { return var_->type->bit; }
    VerilatedVarType vltype() const {
        using vsim_vpi::Kind;
        switch (var_->type->kind) {
            case Kind::Real: case Kind::ShortReal: return VLVT_REAL;
            case Kind::String: return VLVT_STRING;
            case Kind::Struct: return VLVT_STRUCT;
            case Kind::Union: return VLVT_UNION;
            case Kind::Vector: break;
        }
        const uint32_t w = var_->type->width;
        return w <= 8 ? VLVT_UINT8 : w <= 16 ? VLVT_UINT16 : w <= 32 ? VLVT_UINT32 : w <= 64 ? VLVT_UINT64 : VLVT_WDATA;
    }
    uint32_t entBits() const { return var_->type->width; }
    // Wide values are kept in 64-bit words here, in 32-bit words by Verilator.
    uint32_t entSize() const {
        switch (vltype()) {
            case VLVT_STRING: return sizeof(std::string);
            case VLVT_REAL: return var_->type->kind == vsim_vpi::Kind::ShortReal ? sizeof(float) : sizeof(double);
            default: return vsim_rt::stride_of(var_->type->width);
        }
    }
    int udims() const { return static_cast<int>(var_->dims.size()); }
    int pdims() const { return static_cast<int>(ranges_.size()) - udims(); }
    int dims() const { return static_cast<int>(ranges_.size()); }
    const VerilatedRange* range(int dim) const { return dim >= 0 && dim < dims() ? &ranges_[static_cast<size_t>(dim)] : nullptr; }
};
class VerilatedVarNameMap : public std::map<const char*, VerilatedVar, VerilatedCStrCmp> {};

class VerilatedScope {
    std::string name_;
    const vsim_vpi::Scope* scope_;
    mutable VerilatedVarNameMap vars_;
public:
    enum Type : uint8_t { SCOPE_MODULE, SCOPE_OTHER, SCOPE_PACKAGE };
    VerilatedScope(std::string name, const vsim_vpi::Scope& s) : name_(std::move(name)), scope_(&s) {
        for (const auto* v : s.vars) vars_.emplace(v->name.c_str(), VerilatedVar(*v));
    }
    const char* name() const { return name_.c_str(); }
    const char* identifier() const { return scope_->name.c_str(); }
    const char* defname() const { return scope_->def.c_str(); }
    int8_t timeunit() const { return static_cast<int8_t>(scope_->unit); }
    Type type() const {
        using Is = vsim_vpi::Scope::Is;
        return scope_->is == Is::Module ? SCOPE_MODULE : scope_->is == Is::Package ? SCOPE_PACKAGE : SCOPE_OTHER;
    }
    VerilatedVar* varFind(const char* name) const {
        const auto it = vars_.find(name);
        return it == vars_.end() ? nullptr : &it->second;
    }
    VerilatedVarNameMap* varsp() const { return vars_.empty() ? nullptr : &vars_; }
    void scopeDump() const {
        std::printf("    SCOPE %p: %s\n", static_cast<const void*>(this), name());
        for (const auto& [n, v] : vars_) std::printf("       VAR %p: %s\n", v.datap(), n);
    }
};
class VerilatedScopeNameMap : public std::map<const char*, const VerilatedScope*, VerilatedCStrCmp> {};

namespace vsim_vpi {
struct ScopeNames {
    std::deque<VerilatedScope> scopes;
    VerilatedScopeNameMap map;
    static ScopeNames& get() {
        Design& d = Design::instance();
        if (!d.names()) {
            auto made = std::make_shared<ScopeNames>();
            for (const Scope& s : d.scopes()) {
                std::string name = d.full_name(&s);
                if (s.is == Scope::Is::Package) name.resize(name.size() - 2);
                const auto& scope = made->scopes.emplace_back(std::move(name), s);
                made->map.emplace(scope.name(), &scope);
            }
            d.names() = made;
        }
        return *std::static_pointer_cast<ScopeNames>(d.names());
    }
};
} // namespace vsim_vpi
inline const VerilatedScopeNameMap* Verilated::scopeNameMap() { return &vsim_vpi::ScopeNames::get().map; }
inline const VerilatedScope* Verilated::scopeFind(const char* name) {
    const auto& map = *scopeNameMap();
    const auto it = name ? map.find(name) : map.end();
    return it == map.end() ? nullptr : it->second;
}
inline const VerilatedScopeNameMap* VerilatedContext::scopeNameMap() { return Verilated::scopeNameMap(); }
inline const VerilatedScope* VerilatedContext::scopeFind(const char* name) const { return Verilated::scopeFind(name); }

// ---- small utilities that applications written for Verilator use ----
#ifndef VL_PRINTF
#define VL_PRINTF std::printf
#define VL_SNPRINTF std::snprintf
#define VL_VPRINTF std::vprintf
#define VL_STRINGIFY(x) VL_STRINGIFY2(x)
#define VL_STRINGIFY2(x) #x
#define VL_LIKELY(x) __builtin_expect(!!(x), 1)
#define VL_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define VL_DO_DANGLING(statement, pointer) do { do { statement; } while (0); (pointer) = nullptr; } while (0)
#endif
inline uint64_t vl_time_stamp64() { return Verilated::time(); }
[[noreturn]] inline void vl_fatal(const char* file, int line, const char*, const char* message) {
    std::printf("%%Error: %s%s%d: %s\n", file ? file : "", file && *file ? ":" : "", line, message);
    vsim_vpi::Design::abort();
}
[[noreturn]] inline void vl_stop(const char* file, int line, const char* scope) { vl_fatal(file, line, scope, "Verilog $stop"); }
