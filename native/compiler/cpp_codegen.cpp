// Direct C++26 RTL compiler back end: elaborated UHDM (in memory) -> fast 2-state C++ model header.
// Signals up to 64 bits use native integers; wider signals use AVX2-accelerated vsim_rt::Wide<N>.
// Independent logic cones are partitioned automatically and can be evaluated by a lock-free worker pool.
#include "cpp_codegen.hpp"
#include "vfe/numeric/time.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <numeric>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace velosim::compiler {
namespace {

using vfe::uhdm::UhdmDatabase;
using vfe::uhdm::UhdmNode;
using vfe::uhdm::UhdmObjectType;
using vfe::uhdm::UhdmVpi;
using Node = UhdmNode;
using OT = UhdmObjectType;
using V = UhdmVpi;

constexpr uint32_t kMaxWidth = 65536;

struct Cls;

struct Sig {
    int id = 0;
    std::string cpp;    // access path (rewritten to R<k>.name for NBA-struct members)
    std::string shadow; // NBA shadow access path
    uint32_t w = 1;
    bool sgn = false;
    bool nba = false;
    bool local = false;
    bool top_port = false;
    Node* string_record = nullptr; // Nominal unpacked input, copied by value.
    bool static_prop = false; // Scalar class statics belong to the enclosing simulation model.
    bool forced = false; // target of a procedural `force` (stores are suppressed while fz<id> is set)
    bool is_net = false;
    Node* node = nullptr;
    Node* init = nullptr;
    bool blk_init = false; // automatic local declared inside a nested block: initialised at block entry
    std::string sv_name; // HDL name (for VPI / tracing)
    int scope_idx = 0;
    int dir = 0; // 0 internal, 1 input, 2 output, 3 inout
    int32_t left_range = 0, right_range = 0;
    bool has_range = false;
    std::vector<std::pair<int32_t, int32_t>> packed_ranges;
    int vkind = 0; // 1 = real/shortreal (IEEE bits), 2 = string (std::string), 3 = class handle, 5 = named event
    bool is_shortreal = false;
    Cls* cls = nullptr; // non-null when vkind == 3
    struct Arr* parr = nullptr; // container-typed input formal (queue/dynamic/assoc)
    std::vector<std::pair<uint64_t, std::string>> enum_vals; // populated for EnumVar
    bool is_2state = false; // declared bit/int/byte-like (never X/Z)
};

struct Arr {
    int id = 0;
    std::string cpp;
    bool static_prop = false; // SV `static` class property array
    uint32_t ew = 1;
    bool esgn = false;
    int64_t lo = 0;
    int64_t left = 0, right = 0; // declared range
    int64_t depth = 0;
    int akind = 0; // 0 = static, 1 = dynamic, 2 = queue, 3 = assoc
    // Inner fixed rows are stored in declaration order, just like a
    // positional pattern. Convert SV subscripts at the point of selection.
    struct Axis {
        int64_t kind;
        uint64_t count;
        int64_t first = 0;
        bool descending = false;
    };
    std::vector<Axis> axes; // Nested sequences only, including the outer dimension.
    std::vector<std::pair<int64_t,uint64_t>> fixed_axes; // Low and extent of each flattened axis.
    bool constant_storage = false; // A selected draw cannot write through a const declaration.
    bool bounded_queue = false; // Legacy marker for unresolved or nested bounds.
    uint32_t queue_limit = 0; // Capacity for flat queues. Zero means unbounded.
    bool block_array = false; // Automatic storage declared inside the generated C++ block.
    bool sparse_rows = false; // Only explicit unsigned owner/cell projections.
    std::string record_owner; // Projected columns share one sparse outer key set.
    bool assoc_str_key = false;
    bool integral_key = false; // Plain packed integer, excluding nominal enum and record keys.
    unsigned string_rank=0; // Complete sparse string paths, not a scalar key.
    Node* string_record = nullptr; // Ordered string fields of a queue element.
    bool wildcard_key = false; // Packed equality, string presentation in compatibility mode.
    bool function_local = false; // Storage belongs to the invocation, not the model.
    uint32_t key_width = 0; // Zero denotes a nonintegral or untyped index.
    bool key_signed = false;
    Cls* key_cls = nullptr; // strong handle keys retain identity until erased
    bool elem_is_str = false;
    bool elem_is_real = false; // Stored IEEE double/float bits must survive element selection.
    bool elem_is_shortreal = false;
    bool elem_is_event = false;
    Cls* elem_cls = nullptr;
    Node* ets = nullptr; // element typespec (struct/union members of `a[i].f`)
    bool nba = false;
    std::string sv_name;
    int scope_idx = 0;
    Node* init = nullptr;
};

struct RW {
    std::set<int> reads;
    std::set<int> writes;
};

struct Fn {
    int id = 0;
    std::string cpp;
    Node* node = nullptr;
    uint32_t rw = 1;
    bool rsgn = false;
    bool is_task = false;
    bool is_virtual = false;
    bool pure_method = false; // explicit abstract method marker on a C# class
    bool is_static = false;
    bool is_ctor = false;
    Cls* owner_cls = nullptr;
    Cls* ret_cls = nullptr;
    bool ret_str = false;
    int ret_akind = 0; // 1 dynamic / 2 queue / 3 associative / 4 fixed unpacked
    Arr* fixed_result = nullptr;
    Arr* return_map = nullptr;
    std::vector<Arr*> automatic_containers;
    uint32_t ret_ew = 1;
    bool ret_estr = false;
    std::vector<Sig*> params;
    std::vector<int> param_dirs; // 1=in, 2=out, 3=inout
    bool interface_inputs = false;
    std::unordered_map<Sig*, Node*> bindings;
    std::vector<Sig*> locals;
    std::vector<struct Arr*> local_arr_inits; // automatic sequences in declaration order
    Sig* ret = nullptr;
    std::string code;
    bool generated = false;
    bool in_progress = false;
    RW rwset;
};

struct Cls {
    int id = 0;
    std::string sv_name;
    std::string cpp;
    Node* node = nullptr;
    Cls* base = nullptr;
    bool is_interface = false;
    bool is_process = false;
    bool is_semaphore = false;
    bool is_mailbox = false;
    std::string mb_elem_cpp = "vsim_rt::VAnyVal";
    uint32_t mb_elem_w = 64;
    int mb_elem_vkind = -1;
    bool mb_elem_is_shortreal = false;
    Cls* mb_elem_cls = nullptr;
    std::vector<Cls*> interfaces; // direct edges, independent of the concrete base
    std::vector<Cls*> contracts;  // transitive, deduplicated across diamonds
    std::vector<Sig*> fields;
    std::vector<Arr*> arr_fields;
    std::vector<Fn*> methods;
    Fn* ctor = nullptr;
    std::string finit_code;   // own instance initializers, in declaration order
    std::string implicit_ctor; // synthesized only when this class declares no new
    std::unordered_map<std::string, Sig*> field_map;
    std::unordered_map<std::string, Arr*> arr_field_map;
    std::unordered_map<std::string, Fn*> method_map;
    std::unordered_map<std::string, uint64_t> param_map;
    Sig* find_field(const std::string& n) const {
        if (auto it = field_map.find(n); it != field_map.end()) return it->second;
        return base ? base->find_field(n) : nullptr;
    }
    Arr* find_arr_field(const std::string& n) const {
        if (auto it = arr_field_map.find(n); it != arr_field_map.end()) return it->second;
        return base ? base->find_arr_field(n) : nullptr;
    }
    Fn* find_method(const std::string& n) const {
        if (auto it = method_map.find(n); it != method_map.end()) return it->second;
        if (base) return base->find_method(n);
        // Interface handles can call prototypes inherited from any parent.
        if (is_interface)
            for (auto* parent : contracts)
                if (auto it = parent->method_map.find(n); it != parent->method_map.end()) return it->second;
        return nullptr;
    }
    bool find_param(const std::string& n, uint64_t& out) const {
        if (auto it = param_map.find(n); it != param_map.end()) { out = it->second; return true; }
        return base ? base->find_param(n, out) : false;
    }
};

struct Ref {
    Sig* sig = nullptr;
    Arr* arr = nullptr;
    Fn* fn = nullptr;
    Node* param = nullptr;
    Node* expr = nullptr;
    bool found() const { return sig || arr || fn || param || expr; }
};

struct SW {
    uint32_t w = 1;
    bool s = false;
};

struct ConstVal {
    bool ok = false;
    std::vector<uint64_t> words; // little-endian limbs, masked to w bits
    uint32_t w = 32;
    bool sgn = false;
    bool fill = false; // unbased unsized ('0 / '1)
    std::vector<uint64_t> a4, b4; // four-state planes (X=(1,1), Z=(0,1)); used only by --4state
    uint64_t v() const { return words.empty() ? 0 : words[0]; }
};

struct LV {
    Sig* sig = nullptr;
    Arr* arr = nullptr;
    std::string idx;
    bool slice = false;
    std::string lo;
    uint32_t w = 1;
    bool concat = false;
    std::vector<LV> parts;
};

enum class IK { Cont, Bind, Comb, Seq, Initial, Final, Periodic };

struct Item {
    IK k = IK::Cont;
    Node* continuous = nullptr; // Preserve driver delay and declaration identity.
    Node* lhs = nullptr;
    Node* rhs = nullptr;
    Node* body = nullptr;
    Node* iff = nullptr; // `@(posedge clk iff cond)` guard
    Node* lscope = nullptr;
    Node* rscope = nullptr;
    std::vector<std::pair<bool, Node*>> edges;
    std::vector<Node*> chg_nodes;
    Node* change_event = nullptr; // Explicit @(signal), distinct from @*.
    Node* change_body = nullptr;
    std::string code;
    RW rw;
    bool is_static = false;
    bool is_event_init = false;
    int part = 0; // partition index, -1 = epilogue
    int grp = -1;  // statements split from one always_comb share a group
    int gidx = 0;
    std::vector<std::pair<int, bool>> edge_use;
    std::vector<int> chg_use;
    // Straight-line initial segments share one process counter per instance.
    int delayed_edge = -1; // index of a suspended edge process, independent per instance
    int wait_process = -1;
    size_t wait_stage = 0;
    Node* arm_signal = nullptr; // sample at suspension, after the preceding blocking writes
    uint64_t wait_count = 1;
    std::vector<Node*> segment;
};

struct PartInfo {
    std::vector<std::string> edge_code;
    std::unordered_map<std::string, int> edge_ids;
    std::vector<std::string> chg_code;
    std::vector<std::string> chg_types;
    std::unordered_map<std::string, int> chg_ids;
    std::vector<int> comb; // item indices in evaluation order
    std::vector<int> seq;
    std::vector<Sig*> nba_sigs;
    std::vector<Arr*> nba_arrs;
    std::vector<Sig*> pins; // top inputs read by this partition's comb logic
    size_t cost = 0;
};

std::string lit(uint64_t v) {
    char b[40];
    std::snprintf(b, sizeof b, "0x%llxULL", static_cast<unsigned long long>(v));
    return b;
}

uint64_t maskv(uint32_t w) { return w >= 64 ? ~uint64_t{0} : ((uint64_t{1} << w) - 1u); }

std::string stype(uint32_t w) {
    if (w <= 8) return "uint8_t";
    if (w <= 16) return "uint16_t";
    if (w <= 32) return "uint32_t";
    if (w <= 64) return "uint64_t";
    return "vsim_rt::Wide<" + std::to_string(w) + ">";
}

std::string ty(uint32_t w) { return w <= 64 ? "uint64_t" : "vsim_rt::Wide<" + std::to_string(w) + ">"; }

std::string sanitize(std::string s) {
    for (char& c : s) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) c = '_';
    }
    if (s.empty() || std::isdigit(static_cast<unsigned char>(s[0]))) s = "_" + s;
    static const std::unordered_set<std::string> kCppKw = {
        "alignas","alignof","and","and_eq","asm","auto","bitand","bitor","bool","break","case","catch","char",
        "char8_t","char16_t","char32_t","class","compl","concept","const","consteval","constexpr","constinit",
        "const_cast","continue","co_await","co_return","co_yield","decltype","default","delete","do","double",
        "dynamic_cast","else","enum","explicit","export","extern","false","float","for","friend","goto","if",
        "inline","int","long","mutable","namespace","new","noexcept","not","not_eq","nullptr","operator","or",
        "or_eq","private","protected","public","register","reinterpret_cast","requires","return","short","signed",
        "sizeof","static","static_assert","static_cast","struct","switch","template","this","thread_local","throw",
        "true","try","typedef","typeid","typename","union","unsigned","using","virtual","void","volatile",
        "wchar_t","while","xor","xor_eq"
    };
    if (kCppKw.count(s)) s = "_" + s;
    return s;
}

std::span<Node* const> lst(const Node* n, std::string_view f) { return n ? n->get_field_list(f) : std::span<Node* const>{}; }
Node* ref1(const Node* n, std::string_view f) { return n ? n->get_field_ref(f) : nullptr; }

Node* unwrap_ts(Node* ts) {
    for (int i = 0; i < 8 && ts && ts->object_type() == OT::RefTypespec; ++i) ts = ts->get_field_ref("Actual_typespec");
    return ts;
}

bool ts_signed(const Node* n) {
    Node* ts = unwrap_ts(ref1(n, "Typespec"));
    // A literal's nominal type refers to its underlying signedness.
    if (ts && ts->object_type()==OT::EnumTypespec && n->object_type()==OT::Constant)
        ts=unwrap_ts(ref1(ts,"Base_typespec"));
    return ts && ts->get_field_bool("VpiSigned");
}

// ---- constant helpers over little-endian limb vectors ----
void limbs_shl_or(std::vector<uint64_t>& v, unsigned bits, unsigned digit) {
    uint64_t carry = digit;
    for (auto& x : v) {
        uint64_t nx = (x << bits) | carry;
        carry = bits >= 64 ? 0 : (x >> (64 - bits));
        x = nx;
    }
    if (carry) v.push_back(carry);
}

void limbs_mul_add(std::vector<uint64_t>& v, unsigned mul, unsigned add) {
    uint64_t carry = add;
    for (auto& x : v) {
        const uint64_t xl = x & 0xffffffffULL, xh = x >> 32;
        const uint64_t pl = xl * mul;
        const uint64_t ph = xh * mul;
        const uint64_t lo = pl + (ph << 32);
        uint64_t hi = (ph >> 32) + (lo < pl ? 1 : 0);
        const uint64_t nlo = lo + carry;
        if (nlo < lo) ++hi;
        x = nlo;
        carry = hi;
    }
    if (carry) v.push_back(carry);
}

void limbs_mask(std::vector<uint64_t>& v, uint32_t w) {
    size_t n = (w + 63u) / 64u;
    if (n == 0) n = 1;
    v.resize(n, 0);
    if (w % 64u) v[n - 1] &= maskv(w % 64u);
}

class Gen {
public:
    Gen(const UhdmDatabase& db, const EmitOptions& opts) : db_(db), opts_(opts) {}
    EmitResult run();

protected:
    const UhdmDatabase& db_;
    EmitOptions opts_;
    EmitResult res_;
    std::set<std::string> errset_;

    int next_id_ = 0;
    int next_name_ = 0;
    int next_tmp_ = 0;
    std::vector<std::unique_ptr<Sig>> sigs_;
    std::vector<std::unique_ptr<Arr>> arrs_;
    std::vector<std::unique_ptr<Fn>> fns_;
    std::unordered_map<Fn*, std::vector<Fn*>> interface_variants_;
    std::vector<std::unique_ptr<Cls>> classes_;
    std::vector<Sig*> top_ports_;
    std::unordered_map<const Node*, Sig*> sig_by_node_;
    std::vector<std::unique_ptr<Node>> synth_elems_; // synthetic path elements created by path_elems()
    std::unordered_map<const Node*, Arr*> arr_by_node_;
    std::unordered_map<const Node*, Fn*> fn_by_node_;
    std::unordered_map<const Node*, Cls*> cls_by_node_;
    std::unordered_map<std::string, Cls*> cls_by_name_;
    std::unordered_map<std::string, Fn*> pkg_fns_;
    Cls* cur_cls_ = nullptr;
    bool any_oop_ = false;
    bool has_named_events_ = false;
    bool has_ipc_ = false;
    Cls* process_type_ = nullptr;
    Node* process_site_ = nullptr;
    bool str_ret_raw_ = false;
    bool any_container_ = false;
    std::unordered_map<const Node*, std::unordered_map<std::string, Ref>> scope_names_;
    std::unordered_map<const Node*, std::unordered_map<std::string, Node*>> child_scopes_;
    std::unordered_map<std::string, Node*> top_by_name_;
    Node* top_node_ = nullptr;

    static bool has_attr(const Node* n, const char* nm) {
        if (!n) return false;
        for (Node* a : lst(n, "Attributes"))
            if (a && a->name() == nm) return true;
        return false;
    }
    static std::string attr_val(const Node* n, const char* nm) {
        if (!n) return {};
        for (Node* a : lst(n, "Attributes"))
            if (a && a->name() == nm) return a->get_field_string("VpiValue");
        return {};
    }
    std::vector<std::unique_ptr<Item>> items_;
    std::vector<Node*> init_exprs_;
    std::unordered_set<Node*> startup_inits_;
    // Constant class dictionaries are model state. Constructors invoked by
    // declaration initializers may read them before the first process runs.
    std::vector<std::pair<Arr*, Node*>> static_map_inits_;
    std::vector<std::pair<Arr*, Node*>> arr_inits_; // Keep the declaration scope for RHS resolution.
    std::unordered_map<const Node*, Node*> param_rhs_;

    std::unordered_map<const Node*, SW> self_memo_;
    Node* cur_scope_ = nullptr;
    std::string top_def_name_ = "t";
    int top_tunit_ = -9, top_tprec_ = -12; // top module `timeunit`/`timeprecision` (power of ten, seconds)
    Fn* cur_fn_ = nullptr;
    RW* cur_rw_ = nullptr;
    bool track_ = false;
    bool in_force_ = false;
    bool any_force_ = false;
    // Pass A records whole-signal force dependencies. The final pass uses
    // stable signal IDs because NBA storage is renamed between passes.
    std::map<int, std::map<int, std::pair<Sig*, Sig*>>> force_links_;
    std::vector<int> force_order_;
    Node* unsupported_live_force_ = nullptr;
    int cur_part_ = 0;
    std::string chg_ = "_chg";
    std::vector<std::string> loop_labels_;
    // A disable exits a lexical block by identity, not the innermost
    // C++ loop. Labels are unique even for repeated production expansions.
    std::unordered_map<Node*,std::string> block_exits_;
    std::vector<PartInfo> parts_;
    std::vector<int> epi_; // epilogue item indices in order
    std::vector<int> order_;
    bool cyclic_ = false;
    bool any_wide_ = false;
    std::unordered_set<int> cyc_left_;
    int next_grp_ = 0;
    std::string init_code_;
    struct ScopeMeta { std::string name, def; int parent = -1; bool pkg = false; };
    struct ParamMeta { int scope; std::string name; uint64_t val; uint32_t w; bool sgn; };
    std::vector<ParamMeta> param_meta_;
    std::vector<ScopeMeta> scope_meta_;
    int cur_scope_idx_ = -1;

    struct CoroDynScope {
        int id = 0;
        Node* owner = nullptr;
        std::string struct_name;
        std::string var_name;
        std::vector<Sig*> sigs;
        std::vector<Arr*> arrs;
        std::unordered_map<const Sig*, std::string> sig_fields;
        std::unordered_map<const Arr*, std::string> arr_fields;
    };
    struct CoroTrig {
        int id = 0;
        Node* cond = nullptr;
        Node* scope = nullptr;
        std::vector<std::pair<bool, Node*>> edges;
        std::vector<Node*> level_nodes;
        std::vector<std::string> level_types;
        Node* iff = nullptr;
        std::string key;
        std::string decl_code;
        std::string sample_init_code;
        std::string check_code;
    };
    bool use_coro_ = false;
    bool coro_has_wait_ = false;
    bool coro_has_nba_ = false;
    int coro_helper_id_ = 0;
    std::unordered_set<const Fn*> coro_fns_;
    std::unordered_set<const Node*> disabled_targets_;
    std::unordered_map<const Node*, int> coro_dq_ids_;
    std::unordered_set<const Node*> non_coro_blocks_;
    std::unordered_map<const Node*, std::unique_ptr<CoroDynScope>> coro_dyn_scopes_;
    std::vector<CoroDynScope*> coro_dyn_scope_order_;
    std::unordered_set<const Sig*> coro_promoted_locals_;
    std::vector<CoroDynScope*> active_dyn_scopes_;
    std::vector<std::string> coro_init_launches_;
    std::string coro_helpers_;
    std::unordered_map<Cls*, std::string> coro_cls_helpers_;
    std::vector<CoroTrig> coro_trigs_;
    std::unordered_map<std::string, int> coro_trig_map_;

    static std::string tail_name(std::string s) {
        for (char sep : {'@', '.'}) {
            auto p = s.rfind(sep);
            if (p != std::string::npos) s = s.substr(p + 1);
        }
        return s;
    }
    static std::string cstr(const std::string& s) {
        std::string o;
        for (char c : s) {
            if (c == '\\' || c == '"') o += '\\';
            o += c;
        }
        return o;
    }

    void err(const std::string& m) {
        if (errset_.insert(m).second) res_.errors.push_back(m);
    }

    // Stable code and source coordinates let qualification distinguish an
    // unsupported operation from broken generated C++ or a runtime failure.
    void unsupported(Node* node, const std::string& feature) {
        // Synthetic calls (for example the size query in foreach) may
        // only carry a location on the enclosing source construct.
        Node* loc = node;
        for (unsigned depth = 0; loc && depth < 64 && (!loc->line_no || loc->file.empty()); ++depth)
            loc = loc->parent;
        if (!loc || !loc->line_no || loc->file.empty()) loc = top_node_;
        const auto where = loc ? loc->file + ":" + std::to_string(loc->line_no) + ":" +
            std::to_string(loc->column_no) : "<unknown>:0:0";
        err("VSIM_UNSUPPORTED " + where + " " + feature);
    }

    // ---------------- registration ----------------
    Sig* new_sig(Node* n, std::string cpp, uint32_t w, bool sgn, bool local) {
        auto s = std::make_unique<Sig>();
        s->id = next_id_++;
        s->cpp = std::move(cpp);
        s->shadow = "n_" + s->cpp;
        s->w = w;
        s->sgn = sgn;
        s->local = local;
        s->node = n;
        if (w > 64) any_wide_ = true;
        Sig* p = s.get();
        sigs_.push_back(std::move(s));
        if (n) sig_by_node_[n] = p;
        return p;
    }

    static bool is_signed_var(Node* n) {
        if (n->get_field_bool("VpiSigned")) return true;
        // C# records an explicit unsigned atom in its matching typespec.
        // Consult it for scalar and array leaves before applying the default
        // for legacy graphs that carry only the variable kind.
        if (auto* type = unwrap_ts(ref1(n, "Typespec"))) {
            const auto var = n->object_type();
            const auto ts = type->object_type();
            if ((var == OT::ByteVar && ts == OT::ByteTypespec) ||
                (var == OT::ShortIntVar && ts == OT::ShortIntTypespec) ||
                (var == OT::IntVar && ts == OT::IntTypespec) ||
                (var == OT::LongIntVar && ts == OT::LongIntTypespec) ||
                (var == OT::IntegerVar && ts == OT::IntegerTypespec))
                return type->get_field_bool("VpiSigned");
        }
        switch (n->object_type()) {
            case OT::IntegerVar:
            case OT::IntVar:
            case OT::ShortIntVar:
            case OT::LongIntVar:
            case OT::ByteVar:
            case OT::IntegerNet:
                return true;
            default:
                return false;
        }
    }

    // Declared packed range bounds (e.g. [15:8], [3:10], [-2:5]) for VPI / tracing.
    bool extract_range(Node* v, int32_t& lout, int32_t& rout, std::vector<std::pair<int32_t, int32_t>>* all_out = nullptr) {
        auto rs = lst(v, "Ranges");
        if (rs.empty()) {
            Node* ts = unwrap_ts(ref1(v, "Typespec"));
            if (ts) rs = lst(ts, "Ranges");
        }
        if (rs.empty()) return false;
        auto conv = [](const ConstVal& c) {
            int64_t x = static_cast<int64_t>(c.v());
            if (c.sgn && c.w > 0 && c.w < 64 && ((x >> (c.w - 1)) & 1)) x |= ~((int64_t{1} << c.w) - 1);
            return static_cast<int32_t>(x);
        };
        if (all_out) {
            all_out->clear();
            for (Node* rn : rs) {
                ConstVal l = parse_const(ref1(rn, "Left_expr")), r = parse_const(ref1(rn, "Right_expr"));
                if (l.ok && r.ok) all_out->emplace_back(conv(l), conv(r));
            }
        }
        ConstVal l = parse_const(ref1(rs[0], "Left_expr")), r = parse_const(ref1(rs[0], "Right_expr"));
        if (!l.ok || !r.ok) return false;
        lout = conv(l);
        rout = conv(r);
        return true;
    }

    static bool is_2state_var(Node* n) {
        switch (n->object_type()) {
            case OT::BitVar: case OT::IntVar: case OT::ShortIntVar: case OT::LongIntVar: case OT::ByteVar:
            case OT::ChandleVar: case OT::ShortRealVar: case OT::RealVar: case OT::NamedEvent: return true;
            default: return false;
        }
    }

    Cls* resolve_class_of_var(const Node* v) const {
        if (!v) return nullptr;
        Node* ts = unwrap_ts(ref1(v, "Typespec"));
        if (!ts) return nullptr;
        if (ts->object_type() == OT::ClassTypespec) {
            if (Node* cd = ref1(ts, "Class_defn")) {
                if (auto it = cls_by_node_.find(cd); it != cls_by_node_.end()) return it->second;
            }
            if (auto it = cls_by_name_.find(ts->name()); it != cls_by_name_.end()) return it->second;
        }
        return nullptr;
    }

#include "cpp_codegen_string_records.inc"

    std::string sig_cpp_type(const Sig* s, bool storage = false) const {
        if (s && s->string_record) return string_record_type(s->string_record);
        if (s && s->vkind == 5) return "vsim_rt::VEvent";
        if (s && s->vkind == 3 && s->cls) return "std::shared_ptr<" + s->cls->cpp + ">";
        if (s && s->vkind == 2) return "std::string";
        return storage ? stype(s ? s->w : 1) : ty(s ? s->w : 1);
    }

    // Declarations and typedef returns use the same index conversion.
    void bind_map_domain(Arr* a, Node* owner, Node* ats, const std::string& domain) {
        a->assoc_str_key = domain == "string";
        for (auto* attr:lst(owner,"Attributes")) if (attr->name()=="vfe.string_axes.1") {
            auto rank=attr->get_field_string("VpiValue");
            if (!a->assoc_str_key || a->string_rank || rank.size()!=1 || rank[0]<'2' || rank[0]>'8')
                unsupported(owner,"invalid associative string rank");
            else a->string_rank=rank[0]-'0';
        }
        a->wildcard_key = domain == "wildcard";
        Node* key = ats ? unwrap_ts(ref1(ats, "Index_typespec")) : nullptr;
        if (domain == "class") {
            auto it = cls_by_node_.find(key ? ref1(key, "Class_defn") : nullptr);
            if (it == cls_by_node_.end()) unsupported(owner, "unresolved associative class key");
            else a->key_cls = it->second;
        } else if (key && !a->assoc_str_key) {
            switch (key->object_type()) {
                case OT::BitTypespec: case OT::LogicTypespec: case OT::IntTypespec:
                case OT::ByteTypespec: case OT::ShortIntTypespec: case OT::LongIntTypespec:
                case OT::IntegerTypespec: a->integral_key = true; break;
                default: break;
            }
            const auto width = ts_width(key);
            if (width < 1 || width > kMaxWidth) unsupported(owner, "invalid associative index width");
            else {
                a->key_width = static_cast<uint32_t>(width);
                // Enum index ordering follows the declared base, including
                // the implicit signed int base of an unqualified enum.
                auto* base = key->object_type() == OT::EnumTypespec
                    ? unwrap_ts(ref1(key, "Base_typespec")) : nullptr;
                a->key_signed = (base ? base : key)->get_field_bool("VpiSigned");
                if (width > 64) any_wide_ = true;
            }
        }
    }

    static bool same_map_domain(const Arr* a, const Arr* b) {
        return a && b && a->akind == 3 && b->akind == 3 &&
               a->key_cls == b->key_cls && a->assoc_str_key == b->assoc_str_key && a->string_rank==b->string_rank &&
               a->wildcard_key == b->wildcard_key && a->key_width == b->key_width &&
               a->key_signed == b->key_signed && a->elem_cls == b->elem_cls &&
               a->elem_is_str == b->elem_is_str && a->elem_is_real == b->elem_is_real && a->ew == b->ew && a->esgn == b->esgn;
    }

    std::string map_key_type(const Arr* a) const {
        if (a->key_cls) return "std::shared_ptr<" + a->key_cls->cpp + ">";
        if (a->assoc_str_key) return "std::string";
        return a->key_width > 64 || (a->key_width && !a->key_signed) ? ty(a->key_width) : "int64_t";
    }

    // In two-state compatibility mode the index representations of equal
    // width integral domains are bijective. Rebuild in destination order
    // and carry the missing-key value across. Never reinterpret a class,
    // enum, string, different-width key or a changed element layout.
    bool copy_integral_map(const Arr* dst, const Arr* src, const std::string& target,
                           const std::string& source, std::string& out, const std::string& indent) const {
        if (!compat() || opts_.four_state || !dst->integral_key || !src->integral_key ||
            !dst->key_width || dst->key_width != src->key_width || dst->key_width > 64 ||
            dst->key_signed == src->key_signed || dst->elem_cls != src->elem_cls ||
            dst->elem_is_str != src->elem_is_str || dst->elem_is_real != src->elem_is_real ||
            dst->ew != src->ew || dst->esgn != src->esgn) return false;
        const auto bits = "(static_cast<uint64_t>(_key) & " + lit(maskv(dst->key_width)) + ")";
        const auto key = dst->key_signed ? "vsim_sext(" + bits + ", " + std::to_string(dst->key_width) + ")" : bits;
        out += indent + "{ const auto& _input = " + source + "; " + map_storage(dst) +
               " _copy; _copy.fallback = _input.fallback;\n";
        out += indent + "  for (const auto& [_key, _value] : _input) _copy.emplace(" + key + ", _value);\n";
        out += indent + "  " + target + " = std::move(_copy); }\n";
        return true;
    }

    // Fixed storage uses ascending physical indices. Refuse implicit reversal
    // until a declaration-order conversion is available.
    static bool same_fixed_domain(const Arr* a, const Arr* b) {
        return a && b && !a->akind && !b->akind && a->depth == b->depth &&
               a->left == b->left && a->right == b->right && a->ew == b->ew &&
               a->esgn == b->esgn && a->elem_is_str == b->elem_is_str && a->elem_is_real == b->elem_is_real && !a->elem_cls && !b->elem_cls;
    }

    std::string local_storage(const Arr* a) const {
        if (a->akind == 3) return map_storage(a);
        if (a->queue_limit)
            return "VsimBoundedQueue<" + arr_elem_cpp_type(a) + ", " + std::to_string(a->queue_limit) + ">";
        if (!a->akind) return "std::array<" + arr_elem_cpp_type(a) + ", " + std::to_string(a->depth) + ">";
        return (a->akind == 1 ? "std::vector<" : "std::deque<") + arr_elem_cpp_type(a) + ">";
    }

    std::string map_storage(const Arr* a) const {
        return "VsimMap<" + map_key_type(a) + ", " + arr_elem_cpp_type(a) +
               (a->key_width > 64 && a->key_signed ? ", true>" : ">");
    }

    // Reads, writes, membership and deletion must use the same key domain.
    std::string array_key(Arr* a, Node* index) {
        if (auto it = bound_indices_.find(index); it != bound_indices_.end()) return it->second;
        if (a->key_cls) {
            if (!is_null_node(index) && !class_assignable(infer_cls(index), a->key_cls)) {
                unsupported(index, "incompatible associative class key");
                return "nullptr";
            }
            return gen_cls_expr(index, a->key_cls);
        }
        if (a->string_rank) {
            // SV string elements are nonzero. NUL terminates a component
            // before any extension of it, giving tuple lexicographic order.
            if (!index || index->object_type()!=OT::FuncCall || index->name()!="__vfe_string_path__" ||
                lst(index,"Tf_call_args").size()!=a->string_rank) {
                unsupported(index,"expected all associative string indices");
                return "std::string{}";
            }
            std::string path="(std::string{}";
            for (auto* arg:lst(index,"Tf_call_args")) {
                auto* sig=arg && arg->object_type()==OT::RefObj ? resolve_ref(arg).sig:nullptr;
                if ((!sig || sig->vkind!=2) && (!arg || arg->object_type()!=OT::Constant ||
                    !arg->get_field_string("VpiValue").starts_with("STRING:"))) {
                    unsupported(index,"non-string associative index");
                    return "std::string{}";
                }
                path+=" + ("+gen_str_expr(arg)+") + char(0)";
            }
            return path+")";
        }
        if (a->assoc_str_key) return gen_str_expr(index);
        if (a->akind != 3) return as_i64(index);
        const auto sw = self(index);
        if (!a->key_width) {
            if (a->wildcard_key && (!sw.w || is_real_expr(index) || is_str_expr(index))) {
                unsupported(index,"WILDCARD_KEY: expected a packed integral index");
                return "0LL";
            }
            if (sw.w > 64) {
                // A wildcard key may have redundant leading zero limbs. Only
                // narrow a literal when its complete value fits the backend.
                if (index && index->object_type() == OT::Constant) {
                    const auto cv = parse_const(index);
                    if (cv.ok && !cv.words.empty() &&
                        std::all_of(cv.words.begin() + 1, cv.words.end(), [](uint64_t word) { return word == 0; }))
                        return "static_cast<int64_t>(" + lit(cv.v()) + ")";
                }
                unsupported(index, "wide associative index requires a declared packed key type");
                return "0LL";
            }
            // A wildcard key uses the expression's own unsigned bits.
            // Extending a signed byte first would alias 8'shff with 64'hffff_ffff_ffff_ffff.
            if (a->wildcard_key)
                return "static_cast<int64_t>(" + and_mask(gen(index,sw.w,sw.s),sw.w) + ")";
            return as_i64(index);
        }
        // Convert once to the declared domain before comparing or inserting.
        const auto value = fit(gen(index, sw.w, sw.s), sw.w, sw.s, a->key_width);
        if (a->key_width > 64) return value;
        if (a->key_signed) return "vsim_sext(" + value + ", " + std::to_string(a->key_width) + ")";
        return "static_cast<uint64_t>(" + value + ")";
    }

    // Inner dimensions are stored in declaration order. Build the C++
    // type from the leaf out so a queue of arrays is distinct from an
    // array of queues, including when the outer container is empty.
    std::string sequence_type(const Arr* a, size_t first) const {
        std::string type = a->elem_is_str ? "std::string" : stype(a->ew);
        for (size_t i = a->axes.size(); i > first; --i) {
            const auto& axis = a->axes[i - 1];
            if (axis.kind == V::VpiStaticArray)
                type = "std::array<" + type + ", " + std::to_string(axis.count) + ">";
            else type = (axis.kind == V::VpiQueueArray ? "std::deque<" : "std::vector<") + type + ">";
        }
        return type;
    }

    // Fixed arrays use low-index-first storage. Sequence rows always store
    // declaration order. Reverse the detached value only at that boundary.
    bool compatible_fixed_row(const Arr* rows,const Arr* flat) const {
        return rows->axes.size()==2 && rows->axes[1].kind==V::VpiStaticArray &&
            !flat->akind && flat->axes.empty() && flat->fixed_axes.empty() &&
            flat->depth>0 && uint64_t(flat->depth)==rows->axes[1].count &&
            !flat->elem_cls && !flat->elem_is_real && rows->elem_is_str==flat->elem_is_str &&
            rows->ew==flat->ew && rows->esgn==flat->esgn;
    }

    std::string fixed_row_order(const Arr* flat,std::string value) const {
        if (flat->left<=flat->right) return value;
        return "[&](){ auto _copy="+value+"; std::reverse(_copy.begin(),_copy.end()); return _copy; }()";
    }

    std::string sequence_value(Arr* a, Node* n, size_t level) {
        if (level == a->axes.size()) {
            if (a->elem_is_str) return gen_str_expr(n);
            const SW sw = self(n);
            const auto width = std::max(a->ew, sw.w);
            return "static_cast<" + stype(a->ew) + ">(" +
                   fit(gen(n, width, sw.s), width, false, a->ew) + ")";
        }
        // A whole sequence and a row are both values. Use the native
        // container copy only for identical element and axis layouts.
        if (n && n->object_type()==OT::RefObj) {
            if (auto* src=resolve_arr_expr(n)) {
                if (level==1 && compatible_fixed_row(a,src)) {
                    if (cur_rw_) cur_rw_->reads.insert(src->id);
                    return fixed_row_order(src,arr_expr_cpp(n));
                }
                bool matches=src->ew==a->ew && src->esgn==a->esgn && !src->elem_cls &&
                    src->elem_is_str==a->elem_is_str && !src->elem_is_real && !src->queue_limit &&
                    (src->akind==1 || src->akind==2);
                if (src->axes.empty()) {
                    matches=matches && level+1==a->axes.size() &&
                        a->axes[level].kind==(src->akind==1 ? V::VpiDynamicArray : V::VpiQueueArray);
                } else matches=matches && sequence_type(src,0)==sequence_type(a,level);
                if (!matches) {
                    unsupported(n,"incompatible nested sequence copy");
                    return "{}";
                }
                if (cur_rw_) cur_rw_->reads.insert(src->id);
                return arr_expr_cpp(n);
            }
        }
        if (n && n->object_type()==OT::Operation && n->get_field_int("VpiOpType")==V::VpiMultiConcatOp &&
            lst(n,"Attributes").size()==1 && lst(n,"Attributes").front()->name()=="vfe.pattern.repeat_one") {
            auto ops=lst(n,"Operands");
            if (level==0 && ops.size()==2 && (a->akind==1 || a->akind==2)) {
                auto count=parse_const(ops[0]);
                if (count.ok && count.v()>1 && count.v()<=2147483647)
                    return sequence_type(a,level)+"("+std::to_string(count.v())+", "+sequence_value(a,ops[1],level+1)+")";
            }
            unsupported(n,"invalid repeated row");
            return "{}";
        }
        if (n && n->object_type()==OT::FuncCall && n->name()=="__empty_queue__" &&
            a->axes[level].kind!=V::VpiStaticArray) return sequence_type(a,level)+"{}";
        if (n && n->object_type()==OT::FuncCall && n->name()=="__new_array__" &&
            a->axes[level].kind==V::VpiDynamicArray) {
            auto args = lst(n,"Tf_call_args");
            if (args.size()==1)
                return sequence_type(a,level)+"(static_cast<size_t>(std::max<int64_t>(0,"+as_i64(args[0])+")))";
        }
        if (!n || n->object_type() != OT::Operation ||
            (n->get_field_int("VpiOpType") != V::VpiAssignmentPatternOp &&
             n->get_field_int("VpiOpType") != V::VpiConcatOp)) {
            unsupported(n, "expected a positional nested sequence pattern");
            return "{}";
        }
        const auto items = lst(n, "Operands");
        const auto& axis = a->axes[level];
        if (axis.kind == V::VpiStaticArray && items.size() != axis.count) {
            unsupported(n, "nested fixed row length mismatch");
            return "{}";
        }
        std::string value = sequence_type(a, level) + "{";
        for (Node* item : items) {
            if (resolve_arr_expr(item) && (level+1==a->axes.size() ||
                n->get_field_int("VpiOpType")!=V::VpiAssignmentPatternOp)) {
                unsupported(item,"nested sequence splice");
                return "{}";
            }
            value += sequence_value(a, item, level + 1) + ", ";
        }
        return value + "}";
    }

    std::string arr_elem_cpp_type(const Arr* a) const {
        if (a && a->string_record) return string_record_type(a->string_record);
        if (a && !a->axes.empty()) return sequence_type(a, 1);
        if (a && a->elem_is_event) return "vsim_rt::VEvent";
        if (a && a->elem_cls) return "std::shared_ptr<" + a->elem_cls->cpp + ">";
        if (a && a->elem_is_str) return "std::string";
        return stype(a ? a->ew : 1);
    }

    void collect_classes(Node* design) {
        if (!design) return;
        auto cds = lst(design, "AllClasses");
        if (cds.empty()) return;
        any_oop_ = true;
        // Pass 1: create Cls descriptors
        for (Node* cd : cds) {
            if (!cd || cls_by_node_.count(cd)) continue;
            auto c = std::make_unique<Cls>();
            c->id = static_cast<int>(classes_.size());
            c->sv_name = cd->name();
            c->cpp = "cls_" + std::to_string(c->id) + "_" + sanitize(c->sv_name);
            c->node = cd;
            for (Node* tag : lst(cd, "Attributes"))
                if (tag->name() == "vfe.interface_class") c->is_interface = true;
            Cls* p = c.get();
            classes_.push_back(std::move(c));
            cls_by_node_[cd] = p;
            cls_by_name_[p->sv_name] = p;
            for (auto* tag : lst(cd, "Attributes")) {
                if (tag->name() == "vfe.process.1" && tag->get_field_string("VpiValue") == "1") {
                    p->is_process = true;
                    process_type_ = p;
                    random_classes_.insert(p);
                } else if (tag->name() == "vfe.semaphore.1" && tag->get_field_string("VpiValue") == "1") {
                    p->is_semaphore = true;
                    has_ipc_ = true;
                } else if (tag->name() == "vfe.mailbox.1") {
                    p->is_mailbox = true;
                    has_ipc_ = true;
                }
            }
        }
        // Pass 2: link base classes
        for (auto& c : classes_) {
            for (Node* ts : lst(c->node, "Class_typespecs")) {
                Node* def = ref1(ts, "Class_defn");
                if (!def || def == c->node) continue;
                auto it = cls_by_node_.find(def);
                if (it != cls_by_node_.end() && it->second->is_interface)
                    c->interfaces.push_back(it->second);
            }
            // The first interface parent also appears as Extends for old
            // readers. Only a concrete class inherits storage and ownership.
            if (c->is_interface) continue;
            if (Node* ext = ref1(c->node, "Extends")) {
                Node* bts = unwrap_ts(ref1(ext, "Class_typespec"));
                if (bts) {
                    if (Node* bcd = ref1(bts, "Class_defn")) {
                        if (auto it = cls_by_node_.find(bcd); it != cls_by_node_.end()) c->base = it->second;
                    }
                    if (!c->base) {
                        if (auto it = cls_by_name_.find(bts->name()); it != cls_by_name_.end()) c->base = it->second;
                    }
                }
            }
        }
        // Compute reachability once. Never walk repeated diamond paths
        // while resolving each individual expression.
        for (auto& c : classes_) {
            std::vector<Cls*> pending{c.get()};
            std::unordered_set<Cls*> seen;
            while (!pending.empty()) {
                Cls* next = pending.back();
                pending.pop_back();
                if (!seen.insert(next).second) continue;
                // Use the existing visited set for abstract base chains too.
                // Only interfaces affect assignability outside the base chain.
                if (next != c.get() && (next->is_interface || next->node->get_field_bool("VpiVirtual")))
                    c->contracts.push_back(next);
                if (next->base) pending.push_back(next->base);
                for (auto* parent : next->interfaces) pending.push_back(parent);
            }
        }
        // Pass 3: register class properties and methods
        for (auto& c : classes_) {
            Cls* cp = c.get();
            for (Node* p : lst(cp->node, "Parameters")) {
                if (!p || p->name().empty()) continue;
                ConstVal cv = parse_const(p);
                cp->param_map[p->name()] = cv.ok ? cv.v() : 0ULL;
            }
            auto add_cls_event = [&](Node* ev) {
                if (!ev) return;
                const std::string vn = ev->name();
                if (cp->is_mailbox && vn == "vfe_elem") {
                    cp->mb_elem_vkind = 5;
                    cp->mb_elem_cpp = "vsim_rt::VEvent";
                    has_named_events_ = true;
                    return;
                }
                if (cp->field_map.count(vn) || cp->arr_field_map.count(vn)) return;
                const bool shared = !ev->get_field_bool("VpiAutomatic");
                const auto storage = (shared ? "cs" + std::to_string(cp->id) + "_" : "f_") + sanitize(vn);
                Sig* s = new_sig(ev, storage, 64u, false, !shared);
                s->sv_name = vn;
                s->static_prop = shared;
                s->is_2state = true;
                s->vkind = 5;
                has_named_events_ = true;
                Ref rf;
                rf.sig = s;
                scope_names_[cp->node][vn] = rf;
                cp->fields.push_back(s);
                cp->field_map[vn] = s;
            };
            for (Node* ev : lst(cp->node, "Named_events")) add_cls_event(ev);
            for (Node* cts : lst(cp->node, "Class_typespecs"))
                for (Node* ev : lst(cts, "Named_events")) add_cls_event(ev);
            for (Node* v : lst(cp->node, "Variables")) {
                if (!v) continue;
                const std::string vn = v->name();
                if (cp->is_mailbox && vn == "vfe_elem") {
                    if (v->object_type() == OT::ClassVar) {
                        cp->mb_elem_vkind = 3;
                        cp->mb_elem_cls = resolve_class_of_var(v);
                        if (cp->mb_elem_cls) cp->mb_elem_cpp = "std::shared_ptr<" + cp->mb_elem_cls->cpp + ">";
                    } else if (v->object_type() == OT::StringVar) {
                        cp->mb_elem_vkind = 2;
                        cp->mb_elem_cpp = "std::string";
                    } else if (v->object_type() == OT::ShortRealVar) {
                        cp->mb_elem_vkind = 1;
                        cp->mb_elem_is_shortreal = true;
                        cp->mb_elem_w = 32;
                        cp->mb_elem_cpp = "uint64_t";
                    } else if (v->object_type() == OT::RealVar) {
                        cp->mb_elem_vkind = 1;
                        cp->mb_elem_w = 64;
                        cp->mb_elem_cpp = "uint64_t";
                    } else if (v->object_type() == OT::NamedEvent) {
                        cp->mb_elem_vkind = 5;
                        cp->mb_elem_cpp = "vsim_rt::VEvent";
                        has_named_events_ = true;
                    } else {
                        int64_t msz = v->get_field_int("VpiSize");
                        if (msz <= 0) msz = 1;
                        if (msz > static_cast<int64_t>(kMaxWidth)) msz = kMaxWidth;
                        cp->mb_elem_vkind = 0;
                        cp->mb_elem_w = static_cast<uint32_t>(msz);
                        if (cp->mb_elem_w > 64) any_wide_ = true;
                        cp->mb_elem_cpp = ty(cp->mb_elem_w);
                    }
                    continue;
                }
                if (cp->field_map.count(vn) || cp->arr_field_map.count(vn)) continue;
                if (v->object_type() == OT::ArrayVar) {
                    register_var(v, cp->node, true, nullptr);
                    if (auto it = arr_by_node_.find(v); it != arr_by_node_.end()) {
                        Arr* a = it->second;
                        a->cpp = "f_" + sanitize(vn);
                        a->static_prop = !v->get_field_bool("VpiAutomatic");
                        if (a->static_prop) a->cpp = "ca" + std::to_string(cp->id) + "_" + sanitize(vn);
                        if (a->static_prop && a->akind == 3 && ref1(v, "Expr")) {
                            a->init = ref1(v, "Expr");
                            static_map_inits_.emplace_back(a, cp->node);
                        }
                        cp->arr_fields.push_back(a);
                        cp->arr_field_map[vn] = a;
                    }
                    continue;
                }
                int64_t sz = v->get_field_int("VpiSize");
                if (sz <= 0) sz = 1;
                if (sz > static_cast<int64_t>(kMaxWidth)) sz = kMaxWidth;
                if (v->object_type() == OT::ShortRealVar) sz = 32;
                // The declaring specialization owns one slot per simulation.
                // Derived objects share that slot, independent models do not.
                const bool shared = !v->get_field_bool("VpiAutomatic");
                const auto storage = (shared ? "cs" + std::to_string(cp->id) + "_" : "f_") + sanitize(vn);
                Sig* s = new_sig(v, storage, static_cast<uint32_t>(sz), is_signed_var(v), !shared);
                s->init = ref1(v, "Expr");
                s->sv_name = vn;
                s->static_prop = shared;
                if (shared && s->init) init_exprs_.push_back(v);
                s->is_2state = is_2state_var(v);
                if (v->object_type() == OT::ShortRealVar) { s->vkind = 1; s->is_shortreal = true; s->sgn = true; }
                else if (v->object_type() == OT::RealVar) s->vkind = 1;
                else if (v->object_type() == OT::StringVar) s->vkind = 2;
                else if (v->object_type() == OT::ClassVar) {
                    s->vkind = 3;
                    s->cls = resolve_class_of_var(v);
                } else if (v->object_type() == OT::NamedEvent) {
                    s->vkind = 5;
                    has_named_events_ = true;
                }
                if (extract_range(v, s->left_range, s->right_range)) s->has_range = true;
                else if (s->w > 1) { s->left_range = static_cast<int32_t>(s->w) - 1; s->right_range = 0; s->has_range = true; }
                Ref rf;
                rf.sig = s;
                scope_names_[cp->node][vn] = rf;
                cp->fields.push_back(s);
                cp->field_map[vn] = s;
            }
            // An empty method body is legal. Only an explicit declaration
            // marker can turn it into a pure virtual obligation.
            std::unordered_set<std::string> prototypes;
            for (Node* tag : lst(cp->node, "Attributes")) {
                if (tag->name() == "vfe.pure_method.1")
                    prototypes.insert(tag->get_field_string("VpiValue"));
            }
            for (Node* f : lst(cp->node, "Task_funcs")) {
                register_fn(f, cp->node, false, cp);
                if (auto it = fn_by_node_.find(f); it != fn_by_node_.end()) {
                    Fn* fp = it->second;
                    fp->is_virtual = f->get_field_bool("VpiVirtual");
                    fp->is_static = !f->get_field_bool("VpiAutomatic") && (f->name() != "new");
                    fp->is_ctor = (f->name() == "new");
                    fp->pure_method = prototypes.erase(f->name()) != 0;
                    if (fp->pure_method && (!cp->node->get_field_bool("VpiVirtual") ||
                        !fp->is_virtual || fp->is_static || fp->is_ctor || ref1(f, "Stmt")))
                        unsupported(f, "invalid pure method declaration");
                    // IEEE 1800 §18.6.2: pre_randomize/post_randomize are void; the base class declares them void.
                    if (f->name() == "pre_randomize" || f->name() == "post_randomize") fp->is_task = true;
                    if (fp->is_ctor) {
                        fp->is_task = true;
                        fp->cpp = "__sv_new";
                        cp->ctor = fp;
                    } else {
                        fp->cpp = "m_" + sanitize(f->name());
                    }
                    if (!fp->is_task && ref1(f, "Return")) {
                        Node* rv = ref1(f, "Return");
                        if (rv->object_type() == OT::ClassVar) fp->ret_cls = resolve_class_of_var(rv);
                        else note_container_return(fp, rv);
                    }
                    if (auto mit = cp->method_map.find(f->name()); mit != cp->method_map.end()) {
                        if (ref1(f, "Stmt")) {
                            for (auto& existing : cp->methods) {
                                if (existing == mit->second) { existing = fp; break; }
                            }
                            cp->method_map[f->name()] = fp;
                        }
                    } else {
                        cp->methods.push_back(fp);
                        cp->method_map[f->name()] = fp;
                    }
                }
            }
            if (!prototypes.empty()) unsupported(cp->node, "pure method marker has no prototype");
        }
        // Check SV widths before lowering erases them to the same C++ type.
        for (auto& c : classes_) {
            if (c->is_interface || c->node->get_field_bool("VpiVirtual")) continue;
            for (auto* contract : c->contracts) {
                for (auto* proto : contract->methods) {
                    if (!contract->is_interface && !proto->pure_method) continue;
                    auto* impl = c->find_method(proto->node->name());
                    // A normal base method cannot override an unrelated C++
                    // interface introduced later without a forwarding adapter.
                    bool virtual_method = false;
                    for (Cls* owner = c.get(); owner; owner = owner->base) {
                        auto it = owner->method_map.find(proto->node->name());
                        if (it != owner->method_map.end() && it->second->is_virtual) virtual_method = true;
                    }
                    bool valid = impl && virtual_method && class_assignable(impl->owner_cls, contract) &&
                                 !impl->is_static && ref1(impl->node, "Stmt") &&
                                 impl->is_task == proto->is_task && impl->rw == proto->rw &&
                                 impl->rsgn == proto->rsgn && impl->ret_str == proto->ret_str &&
                                 impl->ret_cls == proto->ret_cls && impl->param_dirs == proto->param_dirs &&
                                 impl->params.size() == proto->params.size();
                    for (size_t i = 0; valid && i < proto->params.size(); ++i) {
                        Sig* a = impl->params[i];
                        Sig* b = proto->params[i];
                        valid = a->w == b->w && a->sgn == b->sgn && a->vkind == b->vkind &&
                                a->cls == b->cls && !a->parr && !b->parr;
                        if (valid && proto->pure_method) {
                            // Native reference passing erases both argument
                            // names and the distinction between ref and inout.
                            valid = a->node && b->node && a->node->name() == b->node->name() &&
                                    a->node->get_field_int("VpiDirection") == b->node->get_field_int("VpiDirection");
                        }
                    }
                    if (!valid)
                        unsupported(c->node, "missing or incompatible implementation of " +
                                    contract->sv_name + "::" + proto->node->name());
                }
            }
        }
    }

    // UHDM constants contain width-masked bits, including negative indices.
    static int64_t array_bound(const ConstVal& value) {
        uint64_t bits = value.v();
        if (value.sgn && value.w && value.w < 64 && (bits & (1ULL << (value.w - 1))))
            bits |= ~maskv(value.w);
        return static_cast<int64_t>(bits);
    }

    void register_var(Node* v, Node* scope, bool local, Fn* fn) {
        if (!v || sig_by_node_.count(v) || arr_by_node_.count(v)) return;
        const std::string name = v->name();
        if (v->object_type() == OT::GenVar) return;
        // Non-ANSI Verilog ports (`output [31:0] outp; reg [31:0] outp;`) can emit both a Variable and a Net
        // with the same name in the same module scope; alias the second node to the existing Sig.
        if (!local && !name.empty() && v->object_type() != OT::ArrayVar) {
            auto sit = scope_names_.find(scope);
            if (sit != scope_names_.end()) {
                auto nit = sit->second.find(name);
                if (nit != sit->second.end() && nit->second.sig) {
                    sig_by_node_[v] = nit->second.sig;
                    return;
                }
            }
        }
        if (v->object_type() == OT::ArrayVar) {
            const int64_t atype = v->get_field_int("VpiArrayType");
            auto ranges = lst(v, "Ranges");
            auto elems = lst(v, "Variables");
            if (elems.empty()) {
                err("unsupported unpacked array '" + name + "' (no element type)");
                return;
            }
            auto a = std::make_unique<Arr>();
            a->id = next_id_++;
            a->constant_storage = v->get_field_bool("VpiConstantVariable");
            a->cpp = "a" + std::to_string(next_name_++) + "_" + sanitize(name);
            for (auto* attr : lst(v,"Attributes"))
                if (attr->name()=="vfe.bounded_queue.1") a->bounded_queue = true;
            if (has_attr(v, "vfe.net_delay.1") && opts_.four_state) {
                unsupported(v, "four-state unpacked net delay");
                return;
            }
            for (auto* attr:lst(v,"Attributes"))
                if (attr->name()=="vfe.record_columns.1") a->record_owner=attr->get_field_string("VpiValue");
                else if (attr->name()=="vfe.sparse_rows.1" && attr->get_field_string("VpiValue")=="32,32") a->sparse_rows=true;
            Node* leaf = elems[0];
            if (leaf->object_type() == OT::ArrayVar) {
                const bool queue_rows = ((atype==V::VpiStaticArray || atype==V::VpiAssocArray) &&
                    (leaf->get_field_int("VpiArrayType")==V::VpiQueueArray ||
                     leaf->get_field_int("VpiArrayType")==V::VpiDynamicArray)) ||
                    (atype==V::VpiAssocArray && !a->record_owner.empty() && leaf->get_field_int("VpiArrayType")==V::VpiStaticArray);
                if (queue_rows) {
                    any_container_ = true;
                    if (ref1(v,"Expr") || a->bounded_queue || (atype==V::VpiStaticArray && ranges.size()!=1)) {
                        unsupported(v,"initialized, bounded or multidimensional queue outer domain");
                        return;
                    }
                }
                const bool member = scope && scope->object_type()==OT::ClassDefn;
                const bool automatic = fn && scope==fn->node && v->get_field_bool("VpiAutomatic");
                if (opts_.four_state || (local && !member && !automatic) ||
                    (member && ref1(v,"Expr")) || (!queue_rows && atype != V::VpiDynamicArray && atype != V::VpiQueueArray)) {
                    unsupported(v, "unsupported nested sequence lifetime, field initializer or simulation mode");
                    return;
                }
                a->axes.push_back({atype, 0});
                while (leaf->object_type() == OT::ArrayVar) {
                    const auto kind = leaf->get_field_int("VpiArrayType");
                    Arr::Axis axis{kind,0};
                    if (kind == V::VpiStaticArray) {
                        const auto bounds = lst(leaf, "Ranges");
                        if (bounds.size() != 1) { unsupported(leaf, "nested fixed row bounds"); return; }
                        const auto l = parse_const(ref1(bounds[0], "Left_expr"));
                        const auto r = parse_const(ref1(bounds[0], "Right_expr"));
                        if (!l.ok || !r.ok || l.w > 64 || r.w > 64) {
                            unsupported(leaf, "nonconstant nested row bounds"); return;
                        }
                        if ((!l.sgn && l.v()>INT64_MAX) || (!r.sgn && r.v()>INT64_MAX)) {
                            unsupported(leaf,"unrepresentable nested row bounds"); return;
                        }
                        const auto left = array_bound(l), right = array_bound(r);
                        axis.first = left;
                        axis.descending = left > right;
                        const auto span = static_cast<uint64_t>(std::max(left, right)) -
                                          static_cast<uint64_t>(std::min(left, right));
                        if (span >= 65536) { unsupported(leaf, "large fixed row"); return; }
                        axis.count = span + 1;
                    } else if (kind != V::VpiDynamicArray && kind != V::VpiQueueArray) {
                        unsupported(leaf, "nested associative sequence"); return;
                    }
                    a->axes.push_back(axis);
                    const auto children = lst(leaf, "Variables");
                    if (children.size() != 1) { unsupported(leaf, "nested element type"); return; }
                    leaf = children[0];
                }
                const bool fixed_queue = !member && atype==V::VpiQueueArray &&
                    a->axes.size()==2 && a->axes[1].kind==V::VpiStaticArray;
                const auto width=leaf->get_field_int("VpiSize");
                if (leaf->object_type()==OT::StringVar ? !fixed_queue :
                    (width<=0 || width>(fixed_queue ? kMaxWidth : 64) ||
                     leaf->object_type()==OT::ClassVar || leaf->object_type()==OT::RealVar ||
                     leaf->object_type()==OT::ShortRealVar || leaf->object_type()==OT::NamedEvent)) {
                    unsupported(leaf, "unsupported nested sequence leaf type or width"); return;
                }
            }
            int64_t ew = leaf->get_field_int("VpiSize");
            a->ets = unwrap_ts(ref1(leaf, "Typespec"));
            const bool leaf_shortreal = leaf->object_type() == OT::ShortRealVar ||
                (a->ets && a->ets->object_type() == OT::ShortRealTypespec);
            const bool leaf_event = leaf->object_type() == OT::NamedEvent ||
                (a->ets && a->ets->object_type() == OT::EventTypespec);
            if (leaf_shortreal) ew = 32;
            else if (leaf_event) ew = 64;
            a->ew = static_cast<uint32_t>(std::clamp<int64_t>(ew <= 0 ? 1 : ew, 1, kMaxWidth));
            if (a->ew > 64) any_wide_ = true;
            a->esgn = is_signed_var(leaf) || leaf_shortreal;
            a->elem_is_shortreal = leaf_shortreal;
            a->elem_is_real = leaf_shortreal || (a->ew == 64 && (leaf->object_type() == OT::RealVar ||
                (a->ets && a->ets->object_type() == OT::RealTypespec)));
            if (leaf_event) {
                a->elem_is_event = true;
                has_named_events_ = true;
            } else if (elems[0]->object_type() == OT::ClassVar) {
                a->elem_cls = resolve_class_of_var(elems[0]);
                any_oop_ = true;
            } else if (leaf->object_type() == OT::StringVar) {
                a->elem_is_str = true;
                any_container_ = true;
            }
            a->sv_name = name;
            a->scope_idx = std::max(cur_scope_idx_, 0);
            if (atype == V::VpiDynamicArray) {
                a->akind = 1;
                any_container_ = true;
            } else if (atype == V::VpiQueueArray) {
                a->akind = 2;
                // A queue range [0:N] is an inclusive maximum. It never
                // describes an initially populated array of N+1 elements.
                if (!ranges.empty()) {
                    const auto lo = parse_const(ref1(ranges[0], "Left_expr"));
                    const auto hi = parse_const(ref1(ranges[0], "Right_expr"));
                    if (ranges.size()!=1 || !a->axes.empty() || !lo.ok || !hi.ok || lo.v()!=0 ||
                        !lo.w || lo.w>64 || !hi.w || hi.w>64 || (hi.sgn && (hi.v() >> (hi.w-1))) ||
                        hi.v()>=2147483647ULL || fn || (scope && scope->object_type()==OT::ClassDefn))
                        unsupported(v, "invalid or unsupported bounded queue shape");
                    else a->queue_limit = static_cast<uint32_t>(hi.v() + 1);
                } else if (a->bounded_queue) unsupported(v, "unresolved queue bound");
                any_container_ = true;
            } else if (atype == V::VpiAssocArray) {
                a->akind = 3;
                bind_map_domain(a.get(), v, unwrap_ts(ref1(v, "Typespec")), v->get_field_string("VpiDecompile"));
                any_container_ = true;
            } else {
                if (ranges.empty()) {
                    err("unsupported unpacked array '" + name + "' (ranges=0)");
                    return;
                }
                int64_t total_depth = 1;
                int64_t first_lo = 0, first_l = 0, first_r = 0;
                for (size_t ri = 0; ri < ranges.size(); ++ri) {
                    ConstVal l = parse_const(ref1(ranges[ri], "Left_expr"));
                    ConstVal r = parse_const(ref1(ranges[ri], "Right_expr"));
                    if (!l.ok || !r.ok) {
                        err("non-constant array range on '" + name + "'");
                        return;
                    }
                    if (l.w > 64 || r.w > 64 || (!l.sgn && l.v() > INT64_MAX) || (!r.sgn && r.v() > INT64_MAX)) {
                        unsupported(v, "array bound outside signed host domain");
                        return;
                    }
                    const int64_t lv = array_bound(l), rv = array_bound(r), lo = std::min(lv, rv);
                    const uint64_t span = static_cast<uint64_t>(std::max(lv, rv)) - static_cast<uint64_t>(lo);
                    if (span >= static_cast<uint64_t>(INT64_MAX / total_depth)) {
                        unsupported(v, "unrepresentable unpacked array depth");
                        return;
                    }
                    if (ri == 0) { first_l = lv; first_r = rv; first_lo = lo; }
                    total_depth *= static_cast<int64_t>(span + 1);
                }
                a->left = first_l; a->right = first_r;
                a->lo = (ranges.size() == 1) ? first_lo : 0;
                a->depth = total_depth;
                // Recover the original signed bounds only from complete,
                // well-formed metadata agreeing with the physical extent.
                uint64_t depth=1;
                for (auto* attr:lst(v,"Attributes")) {
                    if (attr->name()!="vfe.fixed_axis.1") continue;
                    auto bounds=attr->get_field_string("VpiValue");
                    const auto colon=bounds.find(':');
                    auto read=[](std::string_view s,int64_t& value) {
                        auto r=std::from_chars(s.data(),s.data()+s.size(),value);
                        return r.ec==std::errc{} && r.ptr==s.data()+s.size();
                    };
                    int64_t l=0,r=0;
                    if (colon==std::string_view::npos || !read(bounds.substr(0,colon),l) ||
                        !read(bounds.substr(colon+1),r)) {
                        unsupported(v,"malformed fixed array bounds");
                        return;
                    }
                    const auto low=std::min(l,r);
                    const uint64_t count=uint64_t(std::max(l,r))-uint64_t(low)+1;
                    if (!count || count>uint64_t(total_depth)/depth) {
                        unsupported(v,"invalid fixed array extent");
                        return;
                    }
                    depth*=count;
                    a->fixed_axes.emplace_back(low,count);
                }
                if (!a->fixed_axes.empty() && (depth!=uint64_t(total_depth) || a->fixed_axes.size()<2)) {
                    unsupported(v,"fixed array shape disagrees with storage");
                    return;
                }
            }
            bind_string_record(v,a.get());
            Arr* p = a.get();
            arrs_.push_back(std::move(a));
            arr_by_node_[v] = p;
            const bool call_init = ref1(v, "Expr") && ref1(v, "Expr")->object_type() == OT::FuncCall &&
                                   ref1(v, "Expr")->name().rfind("__", 0) != 0;
            if ((p->akind == 3 || call_init || p->akind == 1 || p->akind == 2) && v->get_field_bool("VpiAutomatic") && scope &&
                (scope->object_type() == OT::Begin || scope->object_type() == OT::NamedBegin ||
                 scope->object_type() == OT::ForkStmt || scope->object_type() == OT::NamedFork)) {
                p->block_array = true;
                p->init = ref1(v, "Expr");
                if (!p->akind && p->depth > 65536) unsupported(v, "large automatic fixed array");
            } else if (fn && scope == fn->node && v->get_field_bool("VpiAutomatic")) {
                if (!p->akind && p->depth > 65536) unsupported(v, "large automatic fixed array");
                p->function_local = true;
                p->init = ref1(v, "Expr");
                fn->automatic_containers.push_back(p);
                if (p->init && p->akind != 3 && p->axes.empty()) {
                    if ((p->init->object_type() == OT::FuncCall && p->init->name().rfind("__", 0) != 0) ||
                        ((p->akind == 1 || p->akind == 2) &&
                         (p->init->object_type() == OT::Operation || p->init->object_type() == OT::MethodFuncCall)))
                        fn->local_arr_inits.push_back(p);
                    else unsupported(v, "automatic sequence initializer");
                }
            } else if (ref1(v, "Expr") && (!local || !v->get_field_bool("VpiAutomatic") ||
                       (fn && scope == fn->node && (p->akind == 1 || p->akind == 2) &&
                        (ref1(v, "Expr")->object_type() == OT::Operation ||
                         ref1(v, "Expr")->object_type() == OT::MethodFuncCall)))) {
                // A static function-local or block-local sequence belongs to the model and
                // initializes once at startup, in declaration order.
                p->init = ref1(v, "Expr");
                if (p->akind == 3 && v->get_field_bool("VpiAutomatic"))
                    unsupported(v, "automatic associative declaration outside a sequential block");
                else arr_inits_.emplace_back(p, scope);
            }
            else if (local && fn && (p->akind == 1 || p->akind == 2) && ref1(v, "Expr") && ref1(v, "Expr")->object_type() == OT::FuncCall) { p->init = ref1(v, "Expr"); fn->local_arr_inits.push_back(p); }
            Ref rf;
            rf.arr = p;
            scope_names_[scope][name] = rf;
            return;
        }
        int64_t sz = v->get_field_int("VpiSize");
        Node* vts = unwrap_ts(ref1(v, "Typespec"));
        const bool is_shortreal = v->object_type() == OT::ShortRealVar ||
            (vts && vts->object_type() == OT::ShortRealTypespec);
        const bool is_event = v->object_type() == OT::NamedEvent ||
            (vts && vts->object_type() == OT::EventTypespec);
        if (is_shortreal) sz = 32;
        else if (is_event) sz = 64;
        if (sz <= 0) sz = 1;
        if (sz > static_cast<int64_t>(kMaxWidth)) {
            err("signal '" + name + "' is too wide");
            sz = kMaxWidth;
        }
        // Explicit static block/method declarations use persistent model storage.
        if (local && !v->get_field_bool("VpiAutomatic")) {
            for (auto* attr:lst(v,"Attributes"))
                if (attr->name()=="vfe.static_local.1") local=false;
        }
        // Method receivers and data lifetime are independent. Only newer
        // frontends distinguish an implicit automatic local from a static.
        if (local && fn && scope == fn->node && !v->get_field_bool("VpiAutomatic")) {
            if (!fn->owner_cls && scope->get_field_bool("VpiAutomatic")) local = false;
#ifdef VFE_UHDM_METHOD_LOCAL_LIFETIME
            if (fn->owner_cls) local = false;
#else
            if (fn->owner_cls) unsupported(v, "class local lifetime requires updated frontend");
#endif
        }
        std::string cpp = local ? ("lv" + std::to_string(next_name_++) + "_" + sanitize(name))
                                : ("s" + std::to_string(next_name_++) + "_" + sanitize(name));
        Sig* s = new_sig(v, cpp, static_cast<uint32_t>(sz), is_signed_var(v) || is_shortreal, local);
        s->init = ref1(v, "Expr");
        s->blk_init = local && (s->init || fn || is_event) && scope && (scope->object_type() == OT::Begin || scope->object_type() == OT::NamedBegin || scope->object_type() == OT::ForkStmt || scope->object_type() == OT::NamedFork) && v->get_field_bool("VpiAutomatic");
        s->sv_name = name;
        s->scope_idx = std::max(cur_scope_idx_, 0);
        s->is_2state = is_2state_var(v);
        if (is_shortreal) {
            s->vkind = 1;
            s->is_shortreal = true;
        } else if (v->object_type() == OT::RealVar || (vts && vts->object_type() == OT::RealTypespec)) {
            s->vkind = 1;
        } else if (is_event) {
            s->vkind = 5;
            has_named_events_ = true;
        } else if (v->object_type() == OT::StringVar) s->vkind = 2;
        else if (v->object_type() == OT::ClassVar) {
            s->vkind = 3;
            s->cls = resolve_class_of_var(v);
            any_oop_ = true;
        } else if (v->object_type() == OT::EnumVar) {
            if (Node* ets = unwrap_ts(ref1(v, "Typespec")); ets && ets->object_type() == OT::EnumTypespec) {
                for (Node* ec : lst(ets, "Enum_consts")) {
                    ConstVal cv = parse_const(ec);
                    if (!cv.ok) { unsupported(ec, "unresolved enumeration member"); continue; }
                    s->enum_vals.emplace_back(cv.v(), ec->name());
                }
            }
        }
        if (extract_range(v, s->left_range, s->right_range, &s->packed_ranges)) {
            s->has_range = true;
            // C# lowers lane selections to flat bit offsets, but the
            // packed array typespec carries only the outer axes. Retain
            // the enum element axes too, or a nonzero outer bound would
            // be applied to the already normalized offsets a second time.
            if (Node* ts = unwrap_ts(ref1(v, "Typespec")); ts && ts->object_type() == OT::PackedArrayTypespec) {
                Node* elem = unwrap_ts(ref1(ts, "Elem_typespec"));
                if (elem && elem->object_type() == OT::EnumTypespec) {
                    Node* base = unwrap_ts(ref1(elem, "Base_typespec"));
                    std::vector<std::pair<int32_t, int32_t>> axes;
                    int32_t l, r;
                    if (!base || ts_width(ts) != s->w)
                        unsupported(v, "packed enum storage width mismatch");
                    else if (extract_range(base, l, r, &axes))
                        s->packed_ranges.insert(s->packed_ranges.end(), axes.begin(), axes.end());
                    else s->packed_ranges.emplace_back(static_cast<int32_t>(ts_width(base) - 1), 0);
                }
            }
            if (s->packed_ranges.size() > 1) {
                s->left_range = static_cast<int32_t>(s->w) - 1;
                s->right_range = 0;
            }
        }
        else if (s->w > 1) { s->left_range = static_cast<int32_t>(s->w) - 1; s->right_range = 0; s->has_range = true; }
        Ref rf;
        rf.sig = s;
        scope_names_[scope][name] = rf;
        if (local && fn) fn->locals.push_back(s);
        if (!local && s->init) init_exprs_.push_back(v);
    }

    void collect_block_vars(Node* st, Node* scope, bool local, Fn* fn, Node* startup_root=nullptr) {
        if (!st) return;
        switch (st->object_type()) {
            case OT::ForkStmt:
            case OT::NamedFork:
            case OT::Begin:
            case OT::NamedBegin:
                for (Node* v : lst(st, "Variables")) {
                    register_var(v,st,local,fn);
                    // A nested sequential or fork block can be re-entered in a loop
                    // or bypassed; re-initialize every automatic block declaration on entry.
                    if (st!=startup_root && v->get_field_bool("VpiAutomatic")) {
                        auto it=sig_by_node_.find(v);
                        if (it!=sig_by_node_.end()) it->second->blk_init=true;
                    }
                }
                for (Node* ev : lst(st, "Named_events")) {
                    register_var(ev, st, local, fn);
                    if (st != startup_root && ev->get_field_bool("VpiAutomatic")) {
                        auto it = sig_by_node_.find(ev);
                        if (it != sig_by_node_.end()) it->second->blk_init = true;
                    }
                }
                for (Node* c : lst(st, "Stmts")) collect_block_vars(c, st, local, fn, startup_root);
                break;
            case OT::ForStmt:
                for (Node* v : lst(st, "Variables")) register_var(v, st, local, fn);
                for (Node* ev : lst(st, "Named_events")) register_var(ev, st, local, fn);
                collect_block_vars(ref1(st, "VpiStmt"), st, local, fn, startup_root);
                break;
            case OT::IfStmt:
            case OT::IfElse:
                collect_block_vars(ref1(st, "VpiStmt"), scope, local, fn, startup_root);
                collect_block_vars(ref1(st, "VpiElseStmt"), scope, local, fn, startup_root);
                break;
            case OT::CaseStmt:
                for (Node* ci : lst(st, "Case_items")) collect_block_vars(ref1(ci, "Stmt"), scope, local, fn, startup_root);
                break;
            case OT::WaitStmt:
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::ForeverStmt:
                collect_block_vars(ref1(st, "VpiStmt"), scope, local, fn, startup_root);
                break;
            case OT::EventControl:
            case OT::DelayControl:
                collect_block_vars(ref1(st, "Stmt"), scope, local, fn, startup_root);
                break;
            default:
                break;
        }
    }

    void note_container_return(Fn* p, Node* rv) {
        Node* rts = unwrap_ts(ref1(rv, "Typespec"));
        if (!rts || rts->object_type() != OT::ArrayTypespec) return;
        const int64_t rat = rts->get_field_int("VpiArrayType");
        if (rat != V::VpiDynamicArray && rat != V::VpiQueueArray && rat != V::VpiAssocArray && rat != V::VpiStaticArray) return;
        if (rat == V::VpiStaticArray && p->owner_cls) {
            unsupported(rv, "fixed unpacked return from class method");
            return;
        }
        if (rat == V::VpiAssocArray && p->owner_cls) {
            unsupported(rv, "associative return from class method");
            return;
        }
        p->ret_akind = rat == V::VpiDynamicArray ? 1 : rat == V::VpiQueueArray ? 2 : rat == V::VpiAssocArray ? 3 : 4;
        int64_t sz = rv->get_field_int("VpiSize");
        p->ret_ew = static_cast<uint32_t>(std::clamp<int64_t>(sz <= 0 ? 1 : sz, 1, kMaxWidth));
        p->ret_estr = rv->object_type() == OT::StringVar;
        p->ret_str = false;
        if (p->ret) p->ret->vkind = 0;
        any_container_ = true;
    }

    void register_fn(Node* f, Node* scope, bool is_pkg, Cls* owner = nullptr) {
        if (!f || fn_by_node_.count(f) || (f->object_type() != OT::Function && f->object_type() != OT::Task)) return;
        auto fp = std::make_unique<Fn>();
        fp->id = next_id_++;
        fp->is_task = (f->object_type() == OT::Task);
        const std::string name = f->name();
        fp->cpp = "fn" + std::to_string(next_name_++) + "_" + sanitize(name);
        fp->node = f;
        // Class methods use VpiAutomatic for the method qualifier. Bind
        // the owner before classifying locals and result storage.
        fp->owner_cls = owner;
        int64_t rw = fp->is_task ? 1 : f->get_field_int("VpiSize");
        fp->rw = static_cast<uint32_t>(std::clamp<int64_t>(rw <= 0 ? 1 : rw, 1, kMaxWidth));
        fp->rsgn = !fp->is_task && f->get_field_bool("VpiSigned");
        if (fp->rw > 64) any_wide_ = true;
        Fn* p = fp.get();
        fns_.push_back(std::move(fp));
        fn_by_node_[f] = p;
        Ref rf;
        rf.fn = p;
        scope_names_[scope][name] = rf;
        if (is_pkg) pkg_fns_[name] = p;
        if (!p->is_task) {
            if (Node* rv = ref1(f, "Return")) {
                p->ret = new_sig(rv, "_ret", p->rw, p->rsgn, true);
                note_container_return(p, rv);
                if (p->ret_akind) {
                    // A string element does not make the function a scalar string.
                    if (rv->object_type() == OT::ClassVar || rv->object_type() == OT::RealVar ||
                        rv->object_type() == OT::ShortRealVar || rv->object_type() == OT::NamedEvent)
                        unsupported(rv, "unsupported container return element");
                } else if (rv->object_type() == OT::ClassVar) {
                    p->ret->vkind = 3;
                    p->ret->cls = resolve_class_of_var(rv);
                    p->ret_cls = p->ret->cls;
                } else if (rv->object_type() == OT::StringVar ||
                           (unwrap_ts(ref1(rv, "Typespec")) && unwrap_ts(ref1(rv, "Typespec"))->object_type() == OT::StringTypespec)) {
                    p->ret->vkind = 2;
                    p->ret_str = true;
                } else if (Node* rts = unwrap_ts(ref1(rv, "Typespec")); rv->object_type() == OT::RealVar ||
                           rv->object_type() == OT::ShortRealVar ||
                           (rts && (rts->object_type() == OT::RealTypespec || rts->object_type() == OT::ShortRealTypespec))) {
                    p->ret->vkind = 1;
                    if (rv->object_type() == OT::ShortRealVar || (rts && rts->object_type() == OT::ShortRealTypespec)) {
                        p->ret->is_shortreal = true;
                        p->ret->w = 32;
                        p->ret->sgn = true;
                        p->rw = 32;
                        p->rsgn = true;
                    }
                } else if (rv->object_type() == OT::NamedEvent || (rts && rts->object_type() == OT::EventTypespec)) {
                    p->ret->vkind = 5;
                    p->ret->w = 64;
                    has_named_events_ = true;
                }
                Ref r2;
                r2.sig = p->ret;
                if (p->ret_akind) {
                    // the function name inside its own body denotes the returned container
                    auto a = std::make_unique<Arr>();
                    a->id = next_id_++;
                    a->cpp = "f_retarr";
                    a->ew = p->ret_ew; a->esgn = p->rsgn;
                    a->akind = p->ret_akind == 4 ? 0 : p->ret_akind;
                    if (p->ret_akind == 4) {
                        Node* ts = unwrap_ts(ref1(rv, "Typespec"));
                        int32_t left, right;
                        if (lst(ts, "Ranges").size() != 1 || !extract_range(ts, left, right)) {
                            unsupported(rv, "expected one fixed return dimension");
                            return;
                        }
                        a->left = left;
                        a->right = right;
                        a->lo = std::min(left, right);
                        a->depth = std::max(left, right) - a->lo + 1;
                        if (a->depth > 65536) {
                            unsupported(rv, "large automatic fixed return");
                            return;
                        }
                        p->fixed_result = a.get();
                    }
                    a->elem_is_str = p->ret_estr;
                    if (p->ret_akind == 3) {
                        Node* ts = unwrap_ts(ref1(rv, "Typespec"));
                        const auto domain = ts->name();
                        if (!domain.starts_with("assoc_")) unsupported(rv, "missing associative return domain");
                        else bind_map_domain(a.get(), rv, ts, domain.substr(6));
                        p->return_map = a.get();
                    }
                    a->sv_name = name;
                    r2.sig = nullptr;
                    r2.arr = a.get();
                    arr_by_node_[rv] = a.get(); sig_by_node_.erase(rv);
                    arrs_.push_back(std::move(a));
                }
                scope_names_[f][name] = r2;
            }
        }
        int pi = 0;
        for (Node* io : lst(f, "Io_decls")) {
            int64_t dir = io->get_field_int("VpiDirection");
            int dcode = (dir == V::VpiOutput) ? 2 : (dir == V::VpiInout || dir == V::VpiRef) ? 3 : 1;
            int64_t w = io->get_field_int("VpiSize");
            Sig* s = new_sig(io, "a" + std::to_string(pi++), static_cast<uint32_t>(std::clamp<int64_t>(w <= 0 ? 1 : w, 1, kMaxWidth)),
                             io->get_field_bool("VpiSigned"), true);
            if (Cls* ic = resolve_class_of_var(io)) {
                s->vkind = 3;
                s->cls = ic;
            } else if (Node* its = unwrap_ts(ref1(io, "Typespec")); its && its->object_type() == OT::StringTypespec) {
                s->vkind = 2;
            } else if (its && (its->object_type() == OT::RealTypespec || its->object_type() == OT::ShortRealTypespec)) {
                s->vkind = 1;
                if (its->object_type() == OT::ShortRealTypespec) {
                    s->is_shortreal = true;
                    s->w = 32;
                    s->sgn = true;
                }
            } else if (its && its->object_type() == OT::EventTypespec) {
                s->vkind = 5;
                s->w = 64;
                has_named_events_ = true;
            }
            if (owner && dcode==1) {
                auto* type=unwrap_ts(ref1(io,"Typespec"));
                for (auto* field:owner->arr_fields)
                    if (type && field->string_record==type) s->string_record=type;
            }
            if (auto* ts = unwrap_ts(ref1(io, "Typespec")); ts && ts->object_type() == OT::InterfaceTypespec)
                p->interface_inputs = true;
            p->params.push_back(s);
            p->param_dirs.push_back(dcode);
            Ref r2;
            r2.sig = s;
            int64_t iat = 0; std::string iakey;
            Node* its2 = unwrap_ts(ref1(io, "Typespec"));
            if (its2 && its2->object_type() == OT::ArrayTypespec) {
                iat = its2->get_field_int("VpiArrayType");
                iakey = its2->name();
            }
            if ((iat == V::VpiDynamicArray || iat == V::VpiQueueArray || iat == V::VpiAssocArray) && s->vkind == 0) {
                auto a = std::make_unique<Arr>();
                a->id = next_id_++;
                a->cpp = "f_p" + std::to_string(next_name_++) + "_" + sanitize(io->name());
                a->ew = s->w; a->esgn = s->sgn;
                Node* iets = unwrap_ts(ref1(its2, "Elem_typespec"));
                if (iets && iets->object_type() == OT::ShortRealTypespec) {
                    a->elem_is_real = true;
                    a->elem_is_shortreal = true;
                    a->ew = 32;
                    a->esgn = true;
                } else if (iets && iets->object_type() == OT::RealTypespec) {
                    a->elem_is_real = true;
                } else if (iets && iets->object_type() == OT::EventTypespec) {
                    a->elem_is_event = true;
                    a->ew = 64;
                    has_named_events_ = true;
                }
                a->akind = iat == V::VpiDynamicArray ? 1 : iat == V::VpiQueueArray ? 2 : 3;
                a->assoc_str_key = (iakey == "assoc_string");
                a->wildcard_key = (iakey == "assoc_wildcard");
                a->sv_name = io->name();
                any_container_ = true;
                if (a->ew > 64) any_wide_ = true;
                s->parr = a.get();
                s->cpp = a->cpp;
                arr_by_node_[io] = a.get();
                sig_by_node_.erase(io);
                r2.sig = nullptr;
                r2.arr = a.get();
                arrs_.push_back(std::move(a));
            }
            scope_names_[f][io->name()] = r2;
        }
        for (Node* v : lst(f, "Variables")) register_var(v, f, true, p);
        for (Node* ev : lst(f, "Named_events")) register_var(ev, f, true, p);
        collect_block_vars(ref1(f, "Stmt"), f, true, p);
        res_.stats.functions++;
    }

    void walk_scope(Node* scope, Node* parent_scope, bool extra_top = false) {
        if (!parent_scope && !extra_top) top_node_ = scope;
        else if (parent_scope) {
            std::string cname = tail_name(scope->name());
            if (!cname.empty()) child_scopes_[parent_scope][cname] = scope;
        }
        res_.stats.modules++;
        const int saved_scope_idx = cur_scope_idx_;
        {
            std::string inst = tail_name(scope->name());
            std::string def = tail_name(scope->def_name());
            if (inst.empty()) inst = def;
            if (saved_scope_idx < 0 && !def.empty()) inst = def;
            scope_meta_.push_back({inst, def.empty() ? inst : def, saved_scope_idx});
            cur_scope_idx_ = static_cast<int>(scope_meta_.size()) - 1;
        }
        // Generated blocks inherit the enclosing module's clock. Child
        // modules without declarations use the compilation default.
        if (parent_scope && scope->object_type() == OT::ModuleInst) {
            const auto unit = scope->get_field_int("VpiTimeUnit");
            const auto precision = scope->get_field_int("VpiTimePrecision");
            if ((unit ? unit : opts_.time_unit_exponent) != top_tunit_ ||
                (precision ? precision : opts_.time_precision_exponent) != top_tprec_)
                mixed_clock_scope_ = scope;
        }
        if (parent_scope) alias_iface_port_members(scope, parent_scope);
        for (Node* v : lst(scope, "Variables")) register_var(v, scope, false, nullptr);
        for (Node* ev : lst(scope, "Named_events")) register_var(ev, scope, false, nullptr);
        for (Node* n : lst(scope, "Nets")) {
            register_var(n, scope, false, nullptr);
            for (Node* expr : lst(n, "Exprs"))
                if (expr->object_type() == OT::DelayControl) {
                    if (opts_.four_state) unsupported(expr, "four-state inertial net delay");
                    net_controls_[n] = expr;
                }
            if (auto nit = sig_by_node_.find(n); nit != sig_by_node_.end()) nit->second->is_net = true;
        }
        for (Node* pa : lst(scope, "Param_assigns"))
            if (Node* l = ref1(pa, "Lhs")) param_rhs_[l] = ref1(pa, "Rhs");
        for (Node* pa : lst(scope, "Param_assigns")) {
            Node* l = ref1(pa, "Lhs");
            if (!l || l->name().empty()) continue;
            if (auto& slot = scope_names_[scope][tail_name(l->name())]; !slot.found()) slot.param = l;
            ConstVal cv = parse_const(l);
            if (cv.ok && !cv.fill && cv.w >= 1 && cv.w <= 64) param_meta_.push_back({cur_scope_idx_, tail_name(l->name()), cv.v(), cv.w, cv.sgn});
        }
        for (Node* f : lst(scope, "Task_funcs")) register_fn(f, scope, false);
        for (Node* asr : lst(scope, "Assertions")) sva_items_.push_back({asr, scope});
        for (Node* ca : lst(scope, "Cont_assigns")) {
            if (ca->get_field_string("VpiValue") != "alias") continue;
            // `alias a = b`: both nets share one storage signal (whole-net aliases of equal width).
            Node* l = ref1(ca, "Lhs");
            Node* r = ref1(ca, "Rhs");
            Node* la = l && l->object_type() == OT::RefObj ? ref1(l, "Actual_group") : nullptr;
            Node* ra = r && r->object_type() == OT::RefObj ? ref1(r, "Actual_group") : nullptr;
            auto li = la ? sig_by_node_.find(la) : sig_by_node_.end();
            auto ri = ra ? sig_by_node_.find(ra) : sig_by_node_.end();
            if (li == sig_by_node_.end() || ri == sig_by_node_.end() || li->second == ri->second) continue;
            Sig* keep = li->second;
            Sig* drop = ri->second;
            if (keep->w != drop->w || keep->vkind != 0 || drop->vkind != 0) { err("unsupported alias of nets with different types"); continue; }
            if (drop->top_port && !keep->top_port) std::swap(keep, drop);
            for (auto& [n, s] : sig_by_node_)
                if (s == drop) s = keep;
            for (auto& [sc, names] : scope_names_)
                for (auto& [nm, ref] : names)
                    if (ref.sig == drop) ref.sig = keep;
        }
        for (Node* ca : lst(scope, "Cont_assigns")) {
            if (ca->get_field_string("VpiValue") == "alias") continue;
            auto it = std::make_unique<Item>();
            it->k = IK::Cont;
            it->continuous = ca;
            if (opts_.four_state && ref1(ca, "Delay"))
                unsupported(ref1(ca, "Delay"), "four-state inertial assignment delay");
            if (ca->get_field_bool("VpiNetDeclAssign"))
                if (auto* lhs = ref1(ca, "Lhs")) initialized_nets_.insert(ref1(lhs, "Actual_group"));
            it->lhs = ref1(ca, "Lhs");
            it->rhs = ref1(ca, "Rhs");
            it->lscope = it->rscope = scope;
            items_.push_back(std::move(it));
            res_.stats.cont_assigns++;
        }
        for (Node* p : lst(scope, "Process")) add_process(p, scope);
        for (Node* m : lst(scope, "Modules")) walk_scope(m, scope);
        // Bindings after every sibling is walked: an interface instance declared after the module that takes it
        // as a port must exist before that port's members can alias it (Phase 1d).
        for (Node* m : lst(scope, "Modules")) {
            alias_iface_port_members(m, scope);
            add_bindings(m, scope);
        }
        for (Node* gsa : lst(scope, "Gen_scope_arrays")) {
            std::string gsan = tail_name(gsa->name());
            for (Node* gs : lst(gsa, "Gen_scopes")) {
                if (!gsan.empty()) child_scopes_[scope][gsan] = gs;
                walk_scope(gs, scope);
            }
        }
        cur_scope_idx_ = saved_scope_idx;
    }

    // Interface ports are flattened by the frontend into one port per member (`isub.value`). Bidirectional
    // member access needs one storage location, so alias the child's flattened member to the actual signal
    // the parent connects (the interface instance's member, or the parent's own flattened member) instead
    // of copying through a one-way port binding (Phase 1d).
    std::unordered_set<const Node*> aliased_ports_;
    void alias_iface_port_members(Node* child, Node* parent) {
        for (Node* port : lst(child, "Ports")) {
            if (aliased_ports_.count(port)) continue;
            if (port->get_field_int("VpiDirection") == V::VpiRef) {
                Node* high = ref1(port, "High_conn");
                Node* low = ref1(port, "Low_conn");
                Node* lowv = low ? (low->object_type() == OT::RefObj ? ref1(low, "Actual_group") : low) : nullptr;
                if (!high || !lowv) continue;
                if (sig_by_node_.count(lowv) || arr_by_node_.count(lowv)) continue;
                Sig* tgt_sig = nullptr;
                Arr* tgt_arr = nullptr;
                if (high->object_type() == OT::RefObj) {
                    Node* ha = ref1(high, "Actual_group");
                    if (ha) {
                        if (auto it = sig_by_node_.find(ha); it != sig_by_node_.end()) tgt_sig = it->second;
                        else if (auto ait = arr_by_node_.find(ha); ait != arr_by_node_.end()) tgt_arr = ait->second;
                    }
                    if (!tgt_sig && !tgt_arr) {
                        if (auto sit = scope_names_.find(parent); sit != scope_names_.end()) {
                            auto nit = sit->second.find(tail_name(high->name()));
                            if (nit != sit->second.end()) {
                                tgt_sig = nit->second.sig;
                                tgt_arr = nit->second.arr;
                            }
                        }
                    }
                } else if (high->object_type() == OT::HierPath) {
                    std::string joined;
                    for (Node* e : lst(high, "Path_elems")) joined += (joined.empty() ? "" : ".") + e->name();
                    if (auto sit = scope_names_.find(parent); sit != scope_names_.end()) {
                        if (auto nit = sit->second.find(joined); nit != sit->second.end()) {
                            tgt_sig = nit->second.sig;
                            tgt_arr = nit->second.arr;
                        }
                    }
                    if (!tgt_sig && !tgt_arr) {
                        Node* save = cur_scope_;
                        cur_scope_ = parent;
                        const size_t nerr = res_.errors.size();
                        auto elems = path_elems(high);
                        size_t si = 0;
                        if (!elems.empty()) {
                            Ref hr = hierarchy_root(elems, si, true);
                            if (hr.arr && si == elems.size()) tgt_arr = hr.arr;
                        }
                        if (!tgt_sig && !tgt_arr) {
                            Slice s = resolve_hier(high);
                            if (s.ok && s.sig && s.lo == 0 && s.w == s.sig->w) tgt_sig = s.sig;
                        }
                        if (!tgt_arr && !tgt_sig) tgt_arr = resolve_arr_expr(high);
                        while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                        cur_scope_ = save;
                    }
                }
                if (tgt_arr) {
                    if (opts_.four_state) {
                        unsupported(port, "four-state ref array port");
                        aliased_ports_.insert(port);
                        continue;
                    }
                    arr_by_node_[lowv] = tgt_arr;
                    if (!lowv->name().empty()) scope_names_[child][lowv->name()].arr = tgt_arr;
                    aliased_ports_.insert(port);
                    continue;
                }
                if (tgt_sig && (!opts_.four_state || tgt_sig->vkind == 0)) {
                    sig_by_node_[lowv] = tgt_sig;
                    if (!lowv->name().empty()) scope_names_[child][lowv->name()].sig = tgt_sig;
                    aliased_ports_.insert(port);
                    continue;
                }
            }
            // Compatibility mode collapses a direct output handle and its
            // same-class parent variable into one slot. A one-way binding
            // would overwrite a parent constructor with the child's null.
            if (port->name().find('.') == std::string::npos) {
                if (!compat() || opts_.four_state ||
                    port->get_field_int("VpiDirection") != V::VpiOutput) continue;
                Node* high = ref1(port, "High_conn");
                Node* low = ref1(port, "Low_conn");
                Node* target = high && high->object_type() == OT::RefObj ? ref1(high, "Actual_group") : nullptr;
                Node* local = low ? ref1(low, "Actual_group") : nullptr;
                if (!local || local->object_type() != OT::ClassVar || sig_by_node_.count(local) ||
                    !target || target->object_type() != OT::ClassVar) continue;
                auto found = sig_by_node_.find(target);
                if (found == sig_by_node_.end()) continue;
                Sig* slot = found->second;
                if (!slot->cls || slot->cls != resolve_class_of_var(local)) continue;
                sig_by_node_[local] = slot;
                scope_names_[child][local->name()].sig = slot;
                aliased_ports_.insert(port);
                continue;
            }
            Node* high = ref1(port, "High_conn");
            Node* low = ref1(port, "Low_conn");
            Node* lowv = low ? ref1(low, "Actual_group") : nullptr;
            if (!high || !lowv || sig_by_node_.count(lowv) || arr_by_node_.count(lowv)) continue;
            Sig* tgt = nullptr;
            if (high->object_type() == OT::RefObj) {
                Node* ha = ref1(high, "Actual_group");
                if (auto it = ha ? sig_by_node_.find(ha) : sig_by_node_.end(); it != sig_by_node_.end()) tgt = it->second;
            } else if (high->object_type() == OT::HierPath) {
                // `isuba.value` where `isuba` is itself a (flattened) interface port of the parent
                std::string joined;
                for (Node* e : lst(high, "Path_elems")) joined += (joined.empty() ? "" : ".") + e->name();
                if (auto sit = scope_names_.find(parent); sit != scope_names_.end())
                    if (auto nit = sit->second.find(joined); nit != sit->second.end() && nit->second.sig) tgt = nit->second.sig;
            }
            if (!tgt && high->object_type() == OT::HierPath) {
                Node* save = cur_scope_;
                cur_scope_ = parent;
                const size_t nerr = res_.errors.size();
                Slice s = resolve_hier(high);
                // a failed resolve must not leave an error behind: the binding path below still handles it
                while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                cur_scope_ = save;
                if (s.ok && s.sig && s.lo == 0 && s.w == s.sig->w) tgt = s.sig;
            }
            if (!tgt || tgt->vkind != 0) continue;
            sig_by_node_[lowv] = tgt;
            scope_names_[child][lowv->name()].sig = tgt;
            aliased_ports_.insert(port);
        }
    }

    void add_bindings(Node* child, Node* parent) {
        for (Node* port : lst(child, "Ports")) {
            if (aliased_ports_.count(port)) continue;
            Node* high = ref1(port, "High_conn");
            Node* low = ref1(port, "Low_conn");
            if (!high || !low) continue;
            int64_t dir = port->get_field_int("VpiDirection");
            auto it = std::make_unique<Item>();
            it->k = IK::Bind;
            if (dir == V::VpiInput) {
                it->lhs = low;
                it->rhs = high;
                it->lscope = child;
                it->rscope = parent;
            } else if (dir == V::VpiOutput) {
                it->lhs = high;
                it->rhs = low;
                it->lscope = parent;
                it->rscope = child;
            } else if (dir == V::VpiInout) {
                // Two-state model: an inout behaves as an input driven from the parent (no tri-state resolution).
                it->lhs = low;
                it->rhs = high;
                it->lscope = child;
                it->rscope = parent;
            } else {
                err("unsupported port direction on '" + port->name() + "' (ref)");
                continue;
            }
            items_.push_back(std::move(it));
            res_.stats.bindings++;
        }
    }

    static void collect_edges(Node* cond, std::vector<std::pair<bool, Node*>>& out, bool& level,
                              Node** iff = nullptr, bool* iff_conflict = nullptr) {
        if (!cond) {
            level = true;
            return;
        }
        if (cond->object_type() == OT::Operation) {
            int64_t t = cond->get_field_int("VpiOpType");
            auto ops = lst(cond, "Operands");
            if (t == V::VpiPosedgeOp && !ops.empty()) {
                out.emplace_back(true, ops[0]);
                if (iff && ops.size() > 1) {
                    if (*iff && *iff != ops[1] && iff_conflict) *iff_conflict = true;
                    *iff = ops[1];
                }
                return;
            }
            if (t == V::VpiNegedgeOp && !ops.empty()) {
                out.emplace_back(false, ops[0]);
                if (iff && ops.size() > 1) {
                    if (*iff && *iff != ops[1] && iff_conflict) *iff_conflict = true;
                    *iff = ops[1];
                }
                return;
            }
            if (t == V::VpiIffOp && ops.size() >= 2) {
                if (iff) {
                    if (*iff && *iff != ops[1] && iff_conflict) *iff_conflict = true;
                    *iff = ops[1];
                }
                collect_edges(ops[0], out, level, iff, iff_conflict);
                return;
            }
            if (t == V::VpiEventOrOp) {
                for (Node* o : ops) collect_edges(o, out, level, iff, iff_conflict);
                return;
            }
        }
        level = true;
    }

    int wait_processes_ = 0;
    bool wait_prefix_ = false;

    // Only a root initial block has a single entry and no re-entrant
    // lifetime. Its registered model fields already survive suspension.
    // Keep stack maps and container declarations on the scoped path.
    bool persistent_startup_block(Node* block) const {
        if (!block || block->object_type()!=OT::Begin) return false;
        for (auto* v : lst(block,"Variables")) {
            const auto it = sig_by_node_.find(v);
            if (it==sig_by_node_.end() || it->second->local || it->second->blk_init)
                return false;
        }
        return true;
    }

    // Lower a finite chain of direct waits to guarded edge processes. The
    // trigger vector is sampled before any segment changes the program counter.
    bool split_initial_waits(Item& initial, Node* scope) {
        if (!initial.body || opts_.four_state || !compat() || !opts_.require_executable_timing)
            return false;
        std::vector<Node*> statements;
        // Preserve timing controls as boundaries. Descend only through
        // anonymous blocks without locals or the model-backed root.
        auto flatten = [&](auto&& visit, Node* stmt) -> void {
            if (!stmt) return;
            if (stmt==initial.body ? persistent_startup_block(stmt) :
                stmt->object_type() == OT::Begin && lst(stmt, "Variables").empty()) {
                for (Node* child : lst(stmt, "Stmts")) visit(visit, child);
                return;
            }
            statements.push_back(stmt);
            if (stmt->object_type() == OT::EventControl || stmt->object_type() == OT::DelayControl)
                visit(visit, ref1(stmt, "Stmt"));
        };
        flatten(flatten, initial.body);

        Item* current = &initial;
        size_t stage = 0;
        for (Node* stmt : statements) {
            if (!stmt) continue;
            const bool repeat = stmt->object_type() == OT::Repeat;
            Node* control = repeat ? ref1(stmt, "VpiStmt") : stmt;
            if (!control || control->object_type() != OT::EventControl) {
                current->segment.push_back(stmt);
                continue;
            }
            if (!opts_.allow_delays || opts_.threads != 1 || opts_.emit_vpi) {
                unsupported(control, "initial edge wait requires single-thread timing without VPI");
                return true;
            }
            auto seq = std::make_unique<Item>();
            seq->lscope = seq->rscope = scope;
            seq->k = IK::Seq;
            seq->body = control;
            seq->wait_process = wait_processes_;
            seq->wait_stage = stage++;
            Node* action = ref1(control, "Stmt");
            if (repeat) {
                Node* count = ref1(stmt, "VpiCondition");
                ConstVal cv;
                if (count && count->object_type() == OT::Constant) cv = parse_const(count);
                if (!cv.ok || cv.fill || !cv.w || cv.w > 64 || !cv.v() ||
                    (cv.sgn && (cv.v() >> (cv.w - 1))) ||
                    std::any_of(cv.b4.begin(), cv.b4.end(), [](uint64_t x) { return x != 0; }) ||
                    (action && action->object_type() != OT::NullStmt)) {
                    unsupported(control, "repeat wait requires a positive constant and empty action");
                    return true;
                }
                seq->wait_count = cv.v();
            }
            Node* cond = ref1(control, "VpiCondition");
            bool level = false;
            Node* guard = nullptr;
            collect_edges(cond, seq->edges, level, &guard);
            if (cond && cond->object_type() == OT::RefObj) {
                seq->edges = {{true, cond}, {false, cond}};
            } else if (level || guard || seq->edges.empty() || seq->edges.size() > 2 ||
                       !seq->edges.front().second || seq->edges.front().second->object_type() != OT::RefObj ||
                       (seq->edges.size() == 2 &&
                        (!seq->edges.back().second || seq->edges.back().second->object_type() != OT::RefObj ||
                         seq->edges.front().first == seq->edges.back().first ||
                         seq->edges.front().second->name() != seq->edges.back().second->name()))) {
                unsupported(control, "initial wait requires one direct scalar edge");
                return true;
            }
            current->arm_signal = seq->edges.front().second;
            current = seq.get();
            items_.push_back(std::move(seq));
        }
        if (!stage) {
            initial.segment.clear();
            return false;
        }
        initial.wait_process = wait_processes_++;
        ++res_.stats.seq_procs;
        return true;
    }

    // A free-running initial clock has the same periodic body as an
    // always clock. Only a single non-suspending constant assignment
    // may precede it. Keep that prefix in the time-zero process list.
    bool initial_clock(Item& initial, Node* scope) {
        if (!initial.body || opts_.four_state || !compat() || !opts_.require_executable_timing)
            return false;
        Node* loop = initial.body;
        Node* prefix = nullptr;
        if (loop->object_type() == OT::Begin && lst(loop, "Variables").empty()) {
            auto body = lst(loop, "Stmts");
            if (body.size() != 1 && body.size() != 2) return false;
            loop = body[body.size() - 1];
            if (body.size() == 2) {
                prefix = body[0];
                if (!prefix || prefix->object_type() != OT::Assignment || !prefix->get_field_bool("VpiBlocking") ||
                    !ref1(prefix, "Lhs") || ref1(prefix, "Lhs")->object_type() != OT::RefObj ||
                    !ref1(prefix, "Rhs") || ref1(prefix, "Rhs")->object_type() != OT::Constant) return false;
            }
        }
        if (!loop || loop->object_type() != OT::ForeverStmt) return false;
        Node* delay = ref1(loop, "VpiStmt");
        if (delay && delay->object_type() == OT::Begin && lst(delay, "Variables").empty()) {
            auto body = lst(delay, "Stmts");
            if (body.size() == 1) delay = body[0];
        }
        if (!delay || delay->object_type() != OT::DelayControl) return false;
        if (prefix) {
            auto once = std::make_unique<Item>();
            once->lscope = once->rscope = scope;
            once->k = IK::Initial;
            once->body = prefix;
            items_.push_back(std::move(once));
        }
        initial.k = IK::Periodic;
        initial.body = delay;
        return true;
    }

    void add_process(Node* p, Node* scope) {
        auto it = std::make_unique<Item>();
        it->lscope = it->rscope = scope;
        if (p->object_type() == OT::Initial || p->object_type() == OT::FinalStmt) {
            it->k = p->object_type() == OT::Initial ? IK::Initial : IK::Final;
            it->is_event_init = (it->k == IK::Initial) && has_attr(p, "vfe.event.init.1");
            it->body = ref1(p, "Stmt");
            const bool startup=it->k==IK::Initial && !opts_.four_state && compat();
            collect_block_vars(it->body,scope,false,nullptr,startup ? it->body : nullptr);
            if (it->k == IK::Initial && !opts_.four_state && compat() &&
                opts_.require_executable_timing && persistent_startup_block(it->body)) {
                // Static initializers run before processes. An automatic
                // initializer runs once when this process starts instead.
                for (auto* v : lst(it->body,"Variables"))
                    if (v->get_field_bool("VpiAutomatic") && sig_by_node_.at(v)->init)
                        startup_inits_.insert(v);
            }
            items_.push_back(std::move(it));
            return;
        }
        if (p->object_type() != OT::Always) return;
        int64_t at = p->get_field_int("VpiAlwaysType");
        Node* st = ref1(p, "Stmt");
        auto expr_uses_named_event = [&](auto&& self_e, Node* e, unsigned d = 0) -> bool {
            if (!e || d > 64) return false;
            if (e->object_type() == OT::NamedEvent) return true;
            if (e->object_type() == OT::RefObj) {
                Node* ag = ref1(e, "Actual_group");
                if (ag) {
                    if (ag->object_type() == OT::NamedEvent) return true;
                    if (auto sit = sig_by_node_.find(ag); sit != sig_by_node_.end() && sit->second->vkind == 5) return true;
                    if (auto ait = arr_by_node_.find(ag); ait != arr_by_node_.end() && ait->second->elem_is_event) return true;
                }
            }
            if (e->object_type() == OT::BitSelect || e->object_type() == OT::VarSelect)
                return self_e(self_e, ref1(e, "Actual_group"), d + 1);
            if (e->object_type() == OT::HierPath) {
                auto elems = path_elems(e);
                return !elems.empty() && self_e(self_e, elems.back(), d + 1);
            }
            if (e->object_type() == OT::Operation) {
                for (Node* op : lst(e, "Operands"))
                    if (self_e(self_e, op, d + 1)) return true;
            }
            return false;
        };
        auto is_ipc_block_call = [&](Node* s) -> bool {
            if (!s || (s->object_type() != OT::TaskCall && s->object_type() != OT::MethodTaskCall)) return false;
            const std::string& nm = s->name();
            if (nm == "await" && (has_ipc_ || process_type_)) return true;
            if ((nm == "get" || nm == "put" || nm == "peek") && has_ipc_) {
                if (Node* pfx = ref1(s, "Prefix")) {
                    if (Cls* pc = infer_cls(pfx)) return pc->is_semaphore || pc->is_mailbox;
                }
            }
            return false;
        };
        auto needs_coro_periodic = [&](Node* root) -> bool {
            if (!root || at != V::VpiAlways || !opts_.enable_coroutines || opts_.four_state || !compat() ||
                !opts_.require_executable_timing || !opts_.allow_delays || opts_.threads != 1 || vpi())
                return false;
            bool found = false;
            auto scan = [&](auto&& self_s, Node* cur, bool top_ec) -> void {
                if (!cur || found) return;
                switch (cur->object_type()) {
                    case OT::DelayControl:
                    case OT::WaitStmt:
                    case OT::WaitFork:
                    case OT::DisableFork:
                    case OT::ForkStmt:
                    case OT::NamedFork:
                    case OT::EventStmt:
                    case OT::Disable:
                        found = true;
                        return;
                    case OT::EventControl:
                        if (!top_ec || expr_uses_named_event(expr_uses_named_event, ref1(cur, "VpiCondition"))) {
                            found = true;
                            return;
                        }
                        self_s(self_s, ref1(cur, "Stmt"), false);
                        return;
                    case OT::TaskCall:
                    case OT::MethodTaskCall:
                        if (is_ipc_block_call(cur)) { found = true; return; }
                        return;
                    case OT::SysTaskCall:
                        if (cur->name() == "vfe.event.trigger" || cur->name() == "vfe.event.nbtrigger" ||
                            cur->name() == "vfe.event.nbtrigger_ev" || cur->name() == "vfe.event.wait_order") {
                            found = true;
                            return;
                        }
                        return;
                    case OT::Begin:
                    case OT::NamedBegin:
                        for (Node* c : lst(cur, "Stmts")) self_s(self_s, c, false);
                        return;
                    case OT::IfStmt:
                    case OT::IfElse:
                        self_s(self_s, ref1(cur, "VpiStmt"), false);
                        self_s(self_s, ref1(cur, "VpiElseStmt"), false);
                        return;
                    case OT::CaseStmt:
                        for (Node* ci : lst(cur, "Case_items")) self_s(self_s, ref1(ci, "Stmt"), false);
                        return;
                    case OT::ForStmt:
                    case OT::WhileStmt:
                    case OT::DoWhile:
                    case OT::Repeat:
                    case OT::ForeverStmt:
                        self_s(self_s, ref1(cur, "VpiStmt"), false);
                        return;
                    default:
                        return;
                }
            };
            scan(scan, root, true);
            return found;
        };
        if (at == V::VpiAlways &&
            ((opts_.require_executable_timing && compat() && st && st->object_type() == OT::DelayControl) ||
             needs_coro_periodic(st))) {
            it->k = IK::Periodic;
            it->body = st;
            collect_block_vars(it->body, scope, false, nullptr);
            items_.push_back(std::move(it));
            return;
        }
        if (at == V::VpiAlwaysComb || at == V::VpiAlwaysLatch) {
            it->k = IK::Comb;
            it->body = st;
        } else if (st && st->object_type() == OT::EventControl) {
            std::vector<std::pair<bool, Node*>> edges;
            bool level = false, iff_conflict = false;
            Node* iffg = nullptr;
            Node* cond = ref1(st, "VpiCondition");
            collect_edges(cond, edges, level, &iffg, &iff_conflict);
            if (iff_conflict) {
                err("conflicting iff guards in event sensitivity list");
                return;
            }
            it->iff = iffg;
            if (!cond) {
                it->k = IK::Comb;
                it->body = ref1(st, "Stmt");
            } else if (!edges.empty() && !level) {
                it->k = IK::Seq;
                it->edges = std::move(edges);
                it->body = ref1(st, "Stmt");
            } else if (edges.empty() && it->iff) {
                it->k = IK::Seq;
                it->body = ref1(st, "Stmt");
                auto collect_chg = [&](auto&& self_c, Node* n) -> void {
                    if (!n) return;
                    if (n->object_type() == OT::Operation) {
                        int64_t t = n->get_field_int("VpiOpType");
                        auto ops = lst(n, "Operands");
                        if (t == V::VpiIffOp && !ops.empty()) { self_c(self_c, ops[0]); return; }
                        if (t == V::VpiEventOrOp) { for (Node* o : ops) self_c(self_c, o); return; }
                    }
                    it->chg_nodes.push_back(n);
                };
                collect_chg(collect_chg, cond);
            } else if (edges.empty()) {
                it->k = IK::Comb;
                it->body = ref1(st, "Stmt");
                it->change_event = cond;
                it->change_body = it->body;
            } else {
                err("mixed edge/level sensitivity list is not supported");
                return;
            }
        } else {
            it->k = IK::Comb;
            it->body = st;
        }
        collect_block_vars(it->body, scope, false, nullptr);
        if (it->k == IK::Seq) res_.stats.seq_procs++;
        else res_.stats.comb_procs++;
        // Split a combinational block into per-statement items (sequential order is kept by group edges)
        // so statement-level dataflow, not block-level dataflow, decides evaluation order.
        if (it->k == IK::Comb && it->body && (it->body->object_type() == OT::Begin || it->body->object_type() == OT::NamedBegin)) {
            auto stmts = lst(it->body, "Stmts");
            if (stmts.size() > 1) {
                const int g = next_grp_++;
                int gi = 0;
                for (Node* st1 : stmts) {
                    auto sub = std::make_unique<Item>();
                    sub->k = IK::Comb;
                    sub->body = st1;
                    sub->change_event = it->change_event;
                    sub->change_body = it->change_body;
                    sub->lscope = sub->rscope = it->lscope;
                    sub->grp = g;
                    sub->gidx = gi++;
                    items_.push_back(std::move(sub));
                }
                return;
            }
        }
        items_.push_back(std::move(it));
    }

    // ---------------- name resolution ----------------
    Ref lookup_name(const std::string& name, const Node* from) {
        auto probe = [&](const Node* p) -> Ref {
            auto it = scope_names_.find(p);
            if (it != scope_names_.end()) {
                auto jt = it->second.find(name);
                if (jt != it->second.end()) return jt->second;
            }
            return {};
        };
        for (const Node* p = from; p; p = p->parent)
            if (Ref r = probe(p); r.found()) return r;
        if (cur_fn_)
            if (Ref r = probe(cur_fn_->node); r.found()) return r;
        for (const Node* p = cur_scope_; p; p = p->parent)
            if (Ref r = probe(p); r.found()) return r;
        if (auto it = pkg_fns_.find(name); it != pkg_fns_.end()) {
            Ref r;
            r.fn = it->second;
            return r;
        }
        return {};
    }

    Ref resolve_actual(Node* actual, const std::string& name, const Node* from) {
        if (actual) {
            if (auto it = sig_by_node_.find(actual); it != sig_by_node_.end()) {
                Ref r;
                r.sig = it->second;
                return r;
            }
            if (auto it = arr_by_node_.find(actual); it != arr_by_node_.end()) {
                ov_arr_ = nullptr;
                Ref r;
                r.arr = it->second;
                return r;
            }
            if (auto it = fn_by_node_.find(actual); it != fn_by_node_.end()) {
                Ref r;
                r.fn = it->second;
                return r;
            }
            switch (actual->object_type()) {
                case OT::RefObj:
                    return resolve_actual(actual->get_field_ref("Actual_group"), actual->name(), actual);
                case OT::Parameter:
                case OT::TypeParameter: {
                    Ref r;
                    r.param = actual;
                    return r;
                }
                case OT::HierPath: {
                    ClsAccess ca = resolve_cls_hier(actual);
                    if (ca.ok && ca.field_arr) {
                        Ref r;
                        r.arr = ca.field_arr;
                        ov_arr_ = ca.field_arr;
                        ov_expr_ = ca.expr;
                        return r;
                    }
                    Ref r;
                    r.expr = actual;
                    return r;
                }
                // A folded concatenation or packed member can be the
                // anonymous base of a selection. Preserve its explicit width.
                case OT::Constant:
                case OT::BitSelect:
                case OT::PartSelect:
                case OT::IndexedPartSelect:
                case OT::Operation:
                case OT::FuncCall:
                case OT::SysFuncCall: {
                    Ref r;
                    r.expr = actual;
                    return r;
                }
                default:
                    break;
            }
        }
        if (!name.empty()) return lookup_name(name, from);
        return {};
    }

    // Maps an SV index of a declared packed range ([0:7] ascending, [15:8] offset) to the physical bit position.
    bool range_remap(const Ref& b) const { return b.sig && b.sig->has_range && b.sig->w > 1 && (b.sig->left_range < b.sig->right_range || (b.sig->left_range > b.sig->right_range && b.sig->right_range != 0)); }
    std::string map_idx(const Ref& b, const std::string& ix) const {
        if (!range_remap(b)) return ix;
        if (b.sig->left_range < b.sig->right_range) return "(static_cast<int64_t>(" + std::to_string(b.sig->right_range) + ") - (" + ix + "))";
        return "((" + ix + ") - static_cast<int64_t>(" + std::to_string(b.sig->right_range) + "))";
    }
    int64_t map_part_lo(const Ref& b, int64_t l, int64_t r) const {
        if (!range_remap(b)) return std::min(l, r);
        if (b.sig->left_range < b.sig->right_range) return static_cast<int64_t>(b.sig->right_range) - std::max(l, r);
        return std::min(l, r) - static_cast<int64_t>(b.sig->right_range);
    }

    // Access path for an unpacked array: top-level arrays are members of the model, so class methods reach them via _g_top.
    const Arr* ov_arr_ = nullptr;
    std::string ov_expr_;
    std::string acc_arr(const Arr* a) const {
        if (a && a == ov_arr_ && !ov_expr_.empty()) return ov_expr_;
        if (cur_cls_ && !a->function_local && !a->block_array && a->cpp.rfind("f_", 0) != 0 && a->cpp.find("::") == std::string::npos) return "_g_top->" + a->cpp;
        return a->cpp;
    }

    Ref resolve_ref(Node* r) { return resolve_actual(r->get_field_ref("Actual_group"), r->name(), r); }
    Ref base_of(Node* sel) { return resolve_actual(sel->get_field_ref("Actual_group"), sel->name(), sel); }

    // ---------------- constants ----------------
    ConstVal parse_const(const Node* c) {
        ConstVal cv;
        if (!c) return cv;
        if (auto pr = param_rhs_.find(c); pr != param_rhs_.end() && pr->second != c) c = pr->second;
        std::string val = c->get_field_string("VpiValue");
        auto colon = val.find(':');
        if (colon == std::string::npos) return cv;
        std::string pre = val.substr(0, colon);
        std::string rest = val.substr(colon + 1);
        if (pre == "REAL") {
            const double d = std::strtod(rest.c_str(), nullptr);
            uint64_t bits = 0; std::memcpy(&bits, &d, 8);
            cv.words = {bits}; cv.a4 = {bits}; cv.b4 = {0}; cv.w = 64; cv.sgn = true; cv.ok = true;
            return cv;
        }
        if (pre == "STRING") {
            const size_t nb = std::max<size_t>(rest.size(), 1);
            const uint32_t w = static_cast<uint32_t>(std::min<size_t>(nb * 8, kMaxWidth));
            std::vector<uint64_t> words((w + 63) / 64, 0);
            for (size_t i = 0; i < rest.size(); ++i) {
                const size_t bytepos = rest.size() - 1 - i;
                if (bytepos * 8 >= w) continue;
                words[bytepos / 8] |= static_cast<uint64_t>(static_cast<unsigned char>(rest[i])) << ((bytepos % 8) * 8);
            }
            cv.words = words; cv.a4 = words; cv.b4.assign(words.size(), 0); cv.w = w; cv.sgn = false; cv.ok = true;
            return cv;
        }
        int64_t size = c->get_field_int("VpiSize");
        cv.sgn = c->get_field_int("VpiConstType") == V::VpiIntConst || ts_signed(c);
        std::vector<uint64_t> words{0};
        std::vector<uint64_t> a4{0}, b4{0};
        bool neg = false;
        auto radix = [&](unsigned bits, unsigned base) {
            const unsigned dmask = (1u << bits) - 1u;
            for (char ch : rest) {
                if (ch == '_') continue;
                unsigned d = 0, da = 0, db = 0;
                if (ch >= '0' && ch <= '9') d = static_cast<unsigned>(ch - '0');
                else if (ch >= 'a' && ch <= 'f') d = static_cast<unsigned>(ch - 'a' + 10);
                else if (ch >= 'A' && ch <= 'F') d = static_cast<unsigned>(ch - 'A' + 10);
                if (ch == 'x' || ch == 'X') { da = dmask; db = dmask; }
                else if (ch == 'z' || ch == 'Z' || ch == '?') { da = 0; db = dmask; }
                if (d >= base) d = 0; // x / z -> 0 in 2-state
                if (!(db) ) da = d;
                limbs_shl_or(words, bits, d);
                limbs_shl_or(a4, bits, da);
                limbs_shl_or(b4, bits, db);
            }
        };
        if (pre == "INT" || pre == "UINT" || pre == "DEC") {
            std::string digits = rest;
            if (!digits.empty() && digits[0] == '-') {
                neg = true;
                digits.erase(0, 1);
            }
            for (char ch : digits) {
                if (ch == '_') continue;
                if (ch >= '0' && ch <= '9') limbs_mul_add(words, 10, static_cast<unsigned>(ch - '0'));
            }
            if (pre == "INT") cv.sgn = true;
        } else if (pre == "HEX") {
            radix(4, 16);
        } else if (pre == "BIN") {
            radix(1, 2);
        } else if (pre == "OCT") {
            radix(3, 8);
        } else {
            return cv;
        }
        if (size == -1 && pre == "BIN") {
            cv.fill = true;
            cv.w = 1;
        } else if (size > 0) {
            cv.w = static_cast<uint32_t>(std::min<int64_t>(size, kMaxWidth));
        } else if (size == 0 && c->object_type() == OT::Constant && (pre == "HEX" || pre == "BIN")) {
            cv.w = 0;
        } else {
            cv.w = 32;
        }
        if (neg) {
            // two's complement within the constant's width (sign-extended up to a limb boundary)
            size_t n = std::max<size_t>((cv.w + 63u) / 64u, 1);
            words.resize(n, 0);
            uint64_t carry = 1;
            for (auto& x : words) {
                uint64_t nx = ~x + carry;
                carry = (carry && nx == 0) ? 1 : 0;
                x = nx;
            }
        }
        limbs_mask(words, cv.w);
        cv.words = std::move(words);
        if (pre == "INT" || pre == "UINT" || pre == "DEC") { a4 = cv.words; b4.assign(a4.size(), 0); }
        limbs_mask(a4, cv.w);
        limbs_mask(b4, cv.w);
        // A leading X/Z digit pads a based literal to its declared size.
        // Later expression widening uses signedness independently. Only
        // the four-state planes change, keeping the two-state bits zero.
        const size_t first = rest.find_first_not_of('_');
        if (first != std::string::npos && std::string_view("xXzZ?").find(rest[first]) != std::string_view::npos) {
            const unsigned group = pre == "BIN" ? 1 : pre == "OCT" ? 3 : pre == "HEX" ? 4 : 0;
            const size_t supplied = group * static_cast<size_t>(std::count_if(rest.begin(), rest.end(),
                [](char digit) { return digit != '_'; }));
            const bool x = rest[first] == 'x' || rest[first] == 'X';
            for (size_t bit = supplied; bit < cv.w; ++bit) {
                const auto mask = uint64_t{1} << (bit % 64);
                b4[bit / 64] |= mask;
                if (x) a4[bit / 64] |= mask;
            }
        }
        cv.a4 = std::move(a4);
        cv.b4 = std::move(b4);
        cv.ok = true;
        return cv;
    }

    // Emits a constant of `w` own bits, extended to W bits (sign-extend iff S), as a C++ expression of type ty(W).
    std::string const_expr(const ConstVal& cv, uint32_t W, bool S) {
        if (cv.fill) {
            bool one = cv.v() & 1;
            if (!one) return zeroc(W);
            return W <= 64 ? lit(maskv(W)) : ty(W) + "::ones()";
        }
        std::vector<uint64_t> ext = cv.words;
        size_t n = (W + 63u) / 64u;
        bool top = cv.w > 0 && ((cv.words[(cv.w - 1) / 64] >> ((cv.w - 1) % 64)) & 1);
        if (cv.w < W && S && top) {
            ext.resize(n, 0);
            size_t wi = cv.w / 64;
            unsigned off = cv.w % 64;
            if (off) {
                ext[wi] |= ~uint64_t{0} << off;
                ++wi;
            }
            for (; wi < n; ++wi) ext[wi] = ~uint64_t{0};
        }
        limbs_mask(ext, W);
        if (W <= 64) return lit(ext[0]);
        std::string s = ty(W) + "::fromw(";
        for (size_t i = 0; i < n; ++i) {
            if (i) s += ", ";
            s += lit(ext[i]);
        }
        return s + ")";
    }

    static std::string zeroc(uint32_t W) { return W <= 64 ? "0ULL" : ty(W) + "::zero()"; }

    // ---------------- typespec helpers (packed structs / unions) ----------------
    // Range operands are width-masked. Decode their signed endpoints
    // before measuring the distance, just as for unpacked array storage.
    // Subtract in unsigned arithmetic to handle intervals crossing zero.
    int64_t dimension_width(int64_t element, Node* range, const ConstVal& l, const ConstVal& r) {
        const auto left = array_bound(l), right = array_bound(r);
        const auto distance = static_cast<uint64_t>(std::max(left, right))
                            - static_cast<uint64_t>(std::min(left, right));
        if (element <= 0 || distance >= kMaxWidth || static_cast<uint64_t>(element) > kMaxWidth / (distance + 1)) {
            unsupported(range, "VSIM_TYPE_RANGE width exceeds " + std::to_string(kMaxWidth) + " bits");
            return kMaxWidth; // emission is blocked after a diagnostic
        }
        return element * static_cast<int64_t>(distance + 1);
    }

    int64_t ts_width(Node* ts, int depth = 0) {
        ts = unwrap_ts(ts);
        if (!ts || depth > 12) return 1;
        switch (ts->object_type()) {
            case OT::ByteTypespec: return 8;
            case OT::ShortIntTypespec: return 16;
            case OT::IntTypespec:
            case OT::IntegerTypespec: return 32;
            case OT::LongIntTypespec:
            case OT::TimeTypespec: return 64;
            case OT::EnumTypespec: {
                if (Node* b = ts->get_field_ref("Base_typespec")) return ts_width(b, depth + 1);
                return 32;
            }
            case OT::StructTypespec: {
                int64_t total = 0;
                for (Node* m : lst(ts, "Members")) total += ts_width(m->get_field_ref("Typespec"), depth + 1);
                return std::max<int64_t>(1, total);
            }
            case OT::UnionTypespec: {
                int64_t best = 1;
                for (Node* m : lst(ts, "Members")) best = std::max(best, ts_width(m->get_field_ref("Typespec"), depth + 1));
                return best;
            }
            case OT::ArrayTypespec:
            case OT::PackedArrayTypespec: {
                int64_t ew = ts_width(ts->get_field_ref("Elem_typespec"), depth + 1);
                for (Node* r : lst(ts, "Ranges")) {
                    ConstVal l = parse_const(ref1(r, "Left_expr")), rr = parse_const(ref1(r, "Right_expr"));
                    if (l.ok && rr.ok) ew = dimension_width(ew, r, l, rr);
                }
                return std::max<int64_t>(1, ew);
            }
            default: {
                auto ranges = lst(ts, "Ranges");
                if (ranges.empty()) return 1;
                int64_t total = 1;
                for (Node* r : ranges) {
                    ConstVal l = parse_const(ref1(r, "Left_expr")), rr = parse_const(ref1(r, "Right_expr"));
                    if (l.ok && rr.ok) total = dimension_width(total, r, l, rr);
                }
                return std::max<int64_t>(1, total);
            }
        }
    }

    struct Slice {
        bool ok = false;
        Sig* sig = nullptr;
        uint32_t lo = 0;
        uint32_t w = 1;
        bool sgn = false;
        Node* param = nullptr;
    };

    // Path elements with nested HierPath prefixes spliced in (`(this.foo).x` -> this, foo, x) and a redundant
    // leading `this` before `super` dropped (`this.super.m` -> super, m).  Phase 1e.
    std::vector<Node*> path_elems(Node* hp) {
        std::vector<Node*> out;
        auto raw = lst(hp, "Path_elems");
        for (size_t i = 0; i < raw.size(); ++i) {
            Node* e = raw[i];
            if (i == 0 && e && e->object_type() == OT::HierPath) {
                auto inner = path_elems(e);
                out.insert(out.end(), inner.begin(), inner.end());
            } else if (i == 0 && e && e->object_type() == OT::BitSelect && ref1(e, "Actual_group") &&
                       ref1(e, "Actual_group")->object_type() == OT::HierPath &&
                       ref1(e, "VpiIndex") && ref1(e, "VpiIndex")->object_type() == OT::Constant &&
                       !infer_cls(path_elems(ref1(e, "Actual_group")).front())) {
                // `(inst.port)[k].member`: splice `inst` and keep `port[k]` as a synthetic indexed element
                auto inner = path_elems(ref1(e, "Actual_group"));
                if (inner.empty()) { out.push_back(e); continue; }
                out.insert(out.end(), inner.begin(), inner.end() - 1);
                Node* last = inner.back();
                ConstVal ix = parse_const(ref1(e, "VpiIndex"));
                if (!last || !ix.ok) { out.push_back(e); continue; }
                synth_elems_.push_back(std::make_unique<Node>(*last));
                Node* se = synth_elems_.back().get();
                se->set_string("VpiName", last->name() + "[" + std::to_string(static_cast<int64_t>(ix.v())) + "]");
                out.push_back(se);
            } else {
                out.push_back(e);
            }
        }
        if (out.size() >= 2 && out[0] && out[1] && out[0]->object_type() == OT::RefObj && out[0]->name() == "this" &&
            out[1]->object_type() == OT::RefObj && out[1]->name() == "super")
            out.erase(out.begin());
        return out;
    }

    // Scope-walk name of one path element: `name`, or `name[const]` for a constant-indexed element of an
    // instance/interface/generate array or a flattened interface-array port (`bus[0]`). Empty if neither.
    std::string scope_elem_name(Node* e) {
        if (!e) return {};
        if (e->object_type() == OT::RefObj) return e->name();
        if (e->object_type() == OT::BitSelect) {
            Node* base = ref1(e, "Actual_group");
            std::string bn = base ? base->name() : e->name();
            if (auto br = bn.find('['); br != std::string::npos) bn.resize(br);
            Node* ixn = ref1(e, "VpiIndex");
            ConstVal ix = (ixn && ixn->object_type() == OT::Constant) ? parse_const(ixn) : ConstVal{};
            if (bn.empty() || !ix.ok) return e->name();
            return bn + "[" + std::to_string(static_cast<int64_t>(ix.v())) + "]";
        }
        return e->name();
    }

    // Bind the static prefix once per lookup. The first unconsumed
    // element is interpreted by the caller as a packed or class member.
    // A failed speculative class lookup must not diagnose a valid struct.
    Ref hierarchy_root(std::span<Node* const> elems, size_t& start_i, bool allow_arr = false) {
        start_i = 1;
        const bool absolute = elems[0]->name() == "$root";
        Ref root = absolute ? Ref{} : resolve_ref(elems[0]);
        if (cur_fn_ && root.sig && cur_fn_->bindings.contains(root.sig) && elems.size() >= 2) {
            auto* instance = cur_fn_->bindings.at(root.sig);
            auto& names = scope_names_[instance];
            const auto field = names.find(elems[1]->name());
            if (field == names.end() || (!field->second.sig && !(allow_arr && field->second.arr))) return {};
            start_i = 2;
            return field->second;
        }
        if (!root.sig && !(allow_arr && root.arr)) {
            // Walk module/generate child scopes from cur_scope_ (or enclosing scopes / top_node_).
            auto try_walk = [&](Node* sc, size_t idx) -> bool {
                while (sc && idx + 1 < elems.size()) {
                    const std::string nm = scope_elem_name(elems[idx]);
                    auto cit = child_scopes_.find(sc);
                    if (cit != child_scopes_.end()) {
                        auto jt = cit->second.find(nm);
                        if (jt != cit->second.end()) { sc = jt->second; ++idx; continue; }
                    }
                    break;
                }
                if (sc && idx < elems.size()) {
                    auto nit = scope_names_.find(sc);
                    if (nit != scope_names_.end()) {
                        auto kt = nit->second.find(elems[idx]->name());
                        if (kt != nit->second.end() && kt->second.param && idx + 1 == elems.size()) {
                            root = kt->second;
                            start_i = elems.size();
                            return true;
                        }
                        if (kt != nit->second.end() &&
                            (kt->second.sig || (allow_arr && kt->second.arr && idx + 1 == elems.size()))) {
                            root = kt->second;
                            start_i = idx + 1;
                            return true;
                        }
                        // Flattened interface-port members are single signals named `port[idx].member` /
                        // `port.member`: match the longest dotted prefix of the remaining elements (Phase 1d).
                        if (idx + 1 < elems.size()) {
                            std::string joined = scope_elem_name(elems[idx]);
                            for (size_t j = idx + 1; j < elems.size(); ++j) {
                                joined += "." + scope_elem_name(elems[j]);
                                auto jt = nit->second.find(joined);
                                if (jt == nit->second.end()) continue;
                                if (jt->second.sig || (allow_arr && jt->second.arr && j + 1 == elems.size())) {
                                    root = jt->second;
                                    start_i = j + 1;
                                    return true;
                                }
                                if (jt->second.param && j + 1 == elems.size()) { root = jt->second; start_i = elems.size(); return true; }
                            }
                        }
                    }
                }
                return false;
            };
            // An explicit root must select the elaborated top. Never
            // retry a miss as a relative path in a same-named child.
            if (absolute) {
                if (elems.size() >= 3) {
                    if (auto tit = top_by_name_.find(elems[1]->name()); tit != top_by_name_.end())
                        return try_walk(tit->second, 2) ? root : Ref{};
                }
                if (!top_node_ || elems.size() < 3 ||
                    (elems[1]->name() != tail_name(top_node_->name()) &&
                     elems[1]->name() != tail_name(top_node_->def_name()))) return {};
                return try_walk(top_node_, 2) ? root : Ref{};
            }
            bool ok = false;
            if (elems.size() >= 2) {
                if (auto tit = top_by_name_.find(elems[0]->name()); tit != top_by_name_.end())
                    ok = try_walk(tit->second, 1);
            }
            if (!ok && top_node_ && elems.size() >= 2 && elems[0]->name() == tail_name(top_node_->name()))
                ok = try_walk(top_node_, 1);
            for (Node* p = cur_scope_; p && !ok; p = p->parent) {
                ok = try_walk(p, 0);
                // An upward module identifier denotes the nearest enclosing
                // instance of that definition. Resolve the suffix there only.
                if (!ok && elems.size() >= 2 && p->object_type() == OT::ModuleInst &&
                    tail_name(p->def_name()) == elems[0]->name())
                    return try_walk(p, 1) ? root : Ref{};
            }
            if (!ok && top_node_) {
                if (tail_name(top_node_->name()) == elems[0]->name() || tail_name(top_node_->def_name()) == elems[0]->name())
                    ok = try_walk(top_node_, 1);
                if (!ok) ok = try_walk(top_node_, 0);
            }
            if (!ok) return {};
        }
        return root;
    }

    Slice resolve_hier(Node* hp) {
        Slice s;
        auto elems = path_elems(hp);
        if (elems.empty()) return s;
        size_t start_i;
        Ref root = hierarchy_root(elems, start_i);
        if (!root.sig && !root.param) {
            std::string nm = hp->name();
            if (nm.empty())
                for (Node* e : elems) nm += (nm.empty() ? "" : ".") + (e->name().empty() ? "<" + std::string(e->class_name()) + ">" : e->name());
            err("unsupported hierarchical reference '" + nm + "' at line " + std::to_string(hp->line_no));
            return s;
        }
        if (!root.sig && root.param) {
            ConstVal cv = parse_const(root.param);
            if (!cv.ok) { err("unsupported hierarchical reference '" + hp->name() + "'"); return s; }
            s.param = root.param; s.w = cv.w; s.sgn = cv.sgn; s.ok = true;
            return s;
        }
        s.sig = root.sig;
        s.w = root.sig->w;
        Node* ts = unwrap_ts(ref1(root.sig->node, "Typespec"));
        for (size_t i = start_i; i < elems.size(); ++i) {
            const std::string field = elems[i]->name();
            if (!ts || (ts->object_type() != OT::StructTypespec && ts->object_type() != OT::UnionTypespec)) {
                err("member access '" + field + "' on a non-struct/union type");
                return s;
            }
            const bool is_union = ts->object_type() == OT::UnionTypespec;
            std::vector<std::pair<Node*, uint32_t>> infos;
            uint32_t total = 0;
            for (Node* m : lst(ts, "Members")) {
                uint32_t mw = static_cast<uint32_t>(std::clamp<int64_t>(ts_width(m->get_field_ref("Typespec")), 1, kMaxWidth));
                infos.emplace_back(m, mw);
                total += mw;
            }
            bool found = false;
            uint32_t hi = total;
            for (auto& [m, mw] : infos) {
                uint32_t lo = hi - mw;
                if (m->name() == field) {
                    s.lo += is_union ? 0 : lo;
                    s.w = mw;
                    ts = unwrap_ts(m->get_field_ref("Typespec"));
                    s.sgn = ts && ts->get_field_bool("VpiSigned");
                    found = true;
                    break;
                }
                hi = lo;
            }
            if (!found) {
                err("unknown struct member '" + field + "'");
                return s;
            }
        }
        s.ok = true;
        return s;
    }

    // ---------------- self-determined width/sign ----------------
    SW self(Node* n) {
        if (!n) return {1, false};
        if (auto it = self_memo_.find(n); it != self_memo_.end()) return it->second;
        SW r = self_impl(n);
        if (r.w > 64) any_wide_ = true;
        if (r.w > kMaxWidth) {
            err("expression wider than 65536 bits is not supported");
            r.w = kMaxWidth;
        }
        if (r.w > 64) any_wide_ = true;
        self_memo_[n] = r;
        return r;
    }

    // ---- SV OOP & Container helpers ----
    static bool is_null_node(const Node* n) {
        return n && n->object_type() == OT::Constant && n->get_field_string("VpiDecompile") == "null";
    }

    // Preserve expression roots (this, super, calls and indexed handles).
    // For scope-qualified handles use the same storage and member boundary
    // during type inference, reads, writes and method dispatch.
    struct ClassRoot {
        Cls* type = nullptr;
        Sig* storage = nullptr;
        size_t next = 1;
    };

    ClassRoot class_root(std::span<Node* const> elems) {
        if (auto* type = infer_cls(elems.front())) return {type};
        size_t next;
        auto* sig = hierarchy_root(elems, next).sig;
        if (sig && sig->vkind == 3 && next > 1) return {sig->cls, sig, next};
        return {};
    }

    Cls* infer_cls(Node* n) {
        if (!n) return nullptr;
        if (n->object_type()==OT::SysFuncCall && n->name()=="vfe.process.self") return process_type_;
        switch (n->object_type()) {
            case OT::Operation: {
                if (n->get_field_int("VpiOpType") == V::VpiCastOp)
                    return resolve_class_of_var(n);
                return nullptr;
            }
            case OT::RefObj: {
                if (n->name() == "this") return cur_cls_;
                if (n->name() == "super") return cur_cls_ ? cur_cls_->base : nullptr;
                Ref r = resolve_ref(n);
                if (r.sig && r.sig->vkind == 3) return r.sig->cls;
                return nullptr;
            }
            case OT::HierPath: {
                auto elems = path_elems(n);
                if (elems.size() < 2) return nullptr;
                const auto root = class_root(elems);
                Cls* c = root.type;
                for (size_t i = root.next; c && i < elems.size(); ++i) {
                    Sig* f = c->find_field(elems[i]->name());
                    if (!f || f->vkind != 3) return nullptr;
                    c = f->cls;
                }
                return c;
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                if (b.arr && b.arr->elem_cls) return b.arr->elem_cls;
                return nullptr;
            }
            case OT::FuncCall: {
                if (Fn* f = resolve_fn(n)) return f->ret_cls;
                return nullptr;
            }
            case OT::MethodFuncCall: {
                if (n->name() == "new") return scoped_constructor(n);
                Cls* pc = infer_cls(ref1(n, "Prefix"));
                if (pc) {
                    if (Fn* m = pc->find_method(n->name())) return m->ret_cls;
                }
                return nullptr;
            }
            default:
                return nullptr;
        }
    }

    struct ClsAccess {
        bool ok = false;
        std::string expr;
        Sig* field_sig = nullptr;
        Cls* field_owner = nullptr;
        std::string field_receiver; // Receiver shared by value access and per-object field controls.
        Arr* field_arr = nullptr;
        Fn* zero_method = nullptr;
        bool is_container_query = false;
        uint32_t query_w = 32;
        // Packed/unpacked struct member of a class field (`c.p.fst`): bit slice [slice_lo +: slice_w] of the field.
        bool is_slice = false;
        uint32_t slice_lo = 0, slice_w = 0;
        bool slice_sgn = false;
    };

    // True if a struct/union typespec contains a string member at any depth (no bit-level layout).
    bool ts_has_string(Node* ts, int depth = 0) {
        ts = unwrap_ts(ts);
        if (!ts || depth > 16) return false;
        if (ts->object_type() == OT::StringTypespec) return true;
        if (ts->object_type() != OT::StructTypespec && ts->object_type() != OT::UnionTypespec) return false;
        for (Node* m : lst(ts, "Members"))
            if (ts_has_string(m->get_field_ref("Typespec"), depth + 1)) return true;
        return false;
    }

    // Resolve the remaining path elems `rest[0..]` as struct members of typespec `ts`; returns false if not a struct.
    bool struct_slice(Node* ts, std::span<Node* const> rest, uint32_t& lo, uint32_t& w, bool& sgn) {
        lo = 0; sgn = false;
        ts = unwrap_ts(ts);
        for (Node* el : rest) {
            if (!ts || (ts->object_type() != OT::StructTypespec && ts->object_type() != OT::UnionTypespec)) return false;
            const bool is_union = ts->object_type() == OT::UnionTypespec;
            uint32_t total = 0;
            std::vector<std::pair<Node*, uint32_t>> infos;
            for (Node* m : lst(ts, "Members")) {
                uint32_t mw = static_cast<uint32_t>(std::clamp<int64_t>(ts_width(m->get_field_ref("Typespec")), 1, kMaxWidth));
                infos.emplace_back(m, mw);
                total += mw;
            }
            uint32_t hi = total;
            bool found = false;
            for (auto& [m, mw] : infos) {
                const uint32_t mlo = hi - mw;
                if (m->name() == el->name()) {
                    lo += is_union ? 0 : mlo;
                    w = mw;
                    ts = unwrap_ts(m->get_field_ref("Typespec"));
                    sgn = ts && ts->get_field_bool("VpiSigned");
                    found = true;
                    break;
                }
                hi = mlo;
            }
            if (!found) return false;
        }
        return true;
    }

    // ---------------- unified path resolution (Phase 1) ----------------
    // One entry point for every HierPath consumer (width, rvalue, lvalue). Each kind says what the path landed on;
    // later Phase-1 steps extend the walk (generate/instance indices, interfaces, mid-path arrays/classes) here only.
    enum class RK { None, ClsSlice, ClsField, ClsZeroMethod, ClsQuery, ClsArr, SigSlice, Param, ArrElemSlice };
    struct Resolved {
        RK kind = RK::None;
        Arr* arr = nullptr;    // ArrElemSlice: `a[i].f` -> bits [sl.lo +: sl.w] of element a[i]
        Node* sel = nullptr;   // ArrElemSlice: the BitSelect `a[i]`
        ClsAccess ca;   // ClsSlice / ClsField / ClsZeroMethod / ClsQuery / ClsArr
        Slice sl;       // SigSlice / Param
        bool ok() const { return kind != RK::None; }
        // Self-determined width/sign of the resolved value.
        SW sw() const {
            switch (kind) {
                case RK::ClsSlice: return {ca.slice_w, ca.slice_sgn};
                case RK::ClsField: return {ca.field_sig->w, ca.field_sig->sgn};
                case RK::ClsZeroMethod: return {ca.zero_method->rw, ca.zero_method->rsgn};
                case RK::ClsQuery: return {ca.query_w, false};
                case RK::SigSlice: case RK::Param: case RK::ArrElemSlice: return {sl.w, sl.sgn};
                default: return {1, false};
            }
        }
    };
    Resolved resolve_path(Node* hp, bool quiet = false) {
        Resolved r;
        ClsAccess ca = resolve_cls_hier(hp);
        if (ca.ok) {
            r.ca = ca;
            if (ca.is_slice) r.kind = RK::ClsSlice;
            else if (ca.field_sig) r.kind = RK::ClsField;
            else if (ca.zero_method) r.kind = RK::ClsZeroMethod;
            else if (ca.is_container_query) r.kind = RK::ClsQuery;
            else if (ca.field_arr) r.kind = RK::ClsArr;
            if (r.kind != RK::None) return r;
        }
        // `a[i].f.g` on an unpacked array of packed/unpacked structs (Phase 1e).
        if (auto elems = path_elems(hp); elems.size() >= 2 && elems[0]->object_type() == OT::BitSelect) {
            Ref b = base_of(elems[0]);
            if (b.arr && b.arr->ets && !b.arr->elem_is_str && !b.arr->elem_cls && !ts_has_string(b.arr->ets)) {
                uint32_t lo = 0, w = 0; bool sg = false;
                if (struct_slice(b.arr->ets, std::span<Node* const>(elems).subspan(1), lo, w, sg)) {
                    r.kind = RK::ArrElemSlice; r.arr = b.arr; r.sel = elems[0];
                    r.sl.ok = true; r.sl.lo = lo; r.sl.w = w; r.sl.sgn = sg;
                    return r;
                }
            }
        }
        if (quiet) return r;
        Slice s = resolve_hier(hp);
        if (!s.ok) return r;
        r.sl = s;
        r.kind = s.param ? RK::Param : RK::SigSlice;
        return r;
    }

    // Apply the check at use, not when evaluating a handle for assignment,
    // comparison or a static member. Synthetic paths may inherit a location.
    std::string checked_instance(Node* n, const std::string& handle) {
        Node* loc = n;
        for (unsigned depth = 0; loc && depth < 64 && (!loc->line_no || loc->file.empty()); ++depth)
            loc = loc->parent;
        if (!loc || !loc->line_no || loc->file.empty()) loc = top_node_;
        return std::string(cur_cls_ ? "_g_top->" : "") + "_checked_instance(" + handle +
               ", \"" + cstr(loc ? loc->file : "<unknown>") + "\", " +
               std::to_string(loc ? loc->line_no : 0) + ")";
    }

    // Resolve property mode storage for both method calls and the
    // parenthesis-free path form. Never follow the final handle here.
    std::optional<std::string> field_mode(Node* n, Node* pfx, bool trim_mode) {
        Cls* owner = nullptr;
        Sig* field = nullptr;
        Arr* sequence = nullptr;
        std::string receiver;
        if (pfx->object_type() == OT::HierPath) {
            auto access = resolve_cls_hier(pfx, trim_mode);
            if (access.ok && !access.is_slice) {
                field = access.field_sig;
                sequence = access.field_arr;
                owner = access.field_owner;
                receiver = access.field_receiver;
            }
        } else if (cur_cls_ && pfx->object_type() == OT::RefObj) {
            if (auto* a = cur_cls_->find_arr_field(pfx->name()); a && resolve_ref(pfx).arr == a) {
                sequence = a;
                owner = cur_cls_;
                receiver = "this->";
            }
            auto* candidate = cur_cls_->find_field(pfx->name());
            if (candidate && resolve_ref(pfx).sig == candidate) {
                field = candidate;
                owner = cur_cls_;
                receiver = "this->";
            }
        }
        bool random_array = false;
        if (owner && sequence && !sequence->static_prop) {
            // The receiver may inherit the selected array. Only consult the
            // declaration that owns its storage, never a same-named sibling.
            for (auto* cls=owner; cls; cls=cls->base) {
                if (std::find(cls->arr_fields.begin(),cls->arr_fields.end(),sequence)==cls->arr_fields.end()) continue;
                for (auto* v : lst(cls->node, "Variables"))
                    if (v->name()==sequence->sv_name && v->get_field_int("VpiRandType")==2 &&
                        (random_sequence(v, sequence) || handle_sequence(v, sequence))) random_array = true;
                break;
            }
        }
        if (!owner || (!random_array && (!field ||
            (field->node->get_field_int("VpiRandType")!=2 &&
             field->node->get_field_int("VpiRandType")!=3)))) return std::nullopt;
        if (!prepare_random(owner,n)) return std::nullopt;
        return receiver + "_rand_enabled_" + (random_array ? sequence->cpp : field->cpp);
    }

    // Strip the mode operation and, for a named constraint, its rule
    // before walking the same checked handle path used for data reads.
    ClsAccess resolve_cls_hier(Node* n, size_t trim_mode=0) {
        ClsAccess out;
        auto elems = path_elems(n);
        if (trim_mode) {
            if (trim_mode>=elems.size()) return out;
            elems.resize(elems.size()-trim_mode);
        }
        else if (elems.size()>=2 && elems.back()->name()=="constraint_mode") {
            if (auto query=named_mode(n,n,true)) {
                out.ok=true;
                out.is_container_query=true;
                out.query_w=32;
                out.expr=*query;
                return out;
            }
        }
        else if (elems.size()>=2 && elems.back()->name()=="rand_mode") {
            auto bit=field_mode(n,elems.size()==2 ? elems.front() : n,elems.size()!=2);
            if (bit) {
                out.ok=true;
                out.is_container_query=true;
                out.query_w=32;
                out.expr="static_cast<uint64_t>(" + *bit + ")";
                return out;
            }
        }
        if (elems.size() < 2) return out;
        // Parenthesis-free container or string zero-arg method calls (`a.size`, `foo.or`, `s.len`)
        if (elems.size() == 2) {
            std::string fn = elems[1]->name();
            if (Arr* a = resolve_arr_expr(elems[0])) {
                std::string ac = arr_expr_cpp(elems[0]);
                if (fn == "size" || fn == "num") {
                    out.ok = true; out.is_container_query = true; out.query_w = 32;
                    out.expr = (a->akind == 0) ? (std::to_string(a->depth) + "ULL") : ("static_cast<uint64_t>(" + ac + ".size())");
                    return out;
                }
                if (fn == "pop_back" || fn == "pop_front" || fn == "sum" || fn == "product" || fn == "min" || fn == "max" || fn == "or" || fn == "and" || fn == "xor") {
                    // Fixed arrays share the sequence runtime, even in a
                    // design with no queues, classes or dynamic arrays.
                    any_container_ = true;
                    out.ok = true; out.is_container_query = true; out.query_w = a->ew;
                    if (auto reduction=wide_map_reduction(a,ac,fn); !reduction.empty()) out.expr=std::move(reduction);
                    else if (fn == "pop_back") out.expr = "vsim_q_pop_back(" + ac + ")";
                    else if (fn == "pop_front") out.expr = "vsim_q_pop_front(" + ac + ")";
                    else if (fn == "sum") out.expr = "vsim_seq_sum(" + ac + ")";
                    else if (fn == "product") out.expr = "vsim_seq_product(" + ac + ")";
                    else if (fn == "min") out.expr = "vsim_seq_min(" + ac + ")";
                    else if (fn == "max") out.expr = "vsim_seq_max(" + ac + ")";
                    else if (fn == "or") out.expr = "vsim_seq_or(" + ac + ")";
                    else if (fn == "and") out.expr = "vsim_seq_and(" + ac + ")";
                    else out.expr = "vsim_seq_xor(" + ac + ")";
                    return out;
                }
            }
            if (elems[0]->object_type() == OT::RefObj) {
                Ref r = resolve_ref(elems[0]);
                if (r.sig && r.sig->vkind == 2 && fn == "len") {
                    out.ok = true; out.is_container_query = true; out.query_w = 32;
                    out.expr = "static_cast<uint64_t>(" + rd_raw(r.sig) + ".size())";
                    return out;
                }
                if (r.sig && !r.sig->enum_vals.empty() &&
                    (fn == "num" || fn == "first" || fn == "last" || fn == "next" || fn == "prev" || fn == "name")) {
                    const auto& ev = r.sig->enum_vals;
                    out.ok = true; out.is_container_query = true;
                    out.query_w = (fn == "name") ? 64 : (fn == "num" ? 32 : r.sig->w);
                    if (fn == "num") out.expr = std::to_string(ev.size()) + "ULL";
                    else if (fn == "first") out.expr = lit(ev.front().first);
                    else if (fn == "last") out.expr = lit(ev.back().first);
                    else if (fn == "name" && compat()) {
                        std::string code = "[&]() -> uint64_t { switch (" + rd(r.sig) + ") { ";
                        for (const auto& [val, nm] : ev) code += "case " + lit(val) + ": return vsim_rt::sv_str_to_u64(\"" + cstr(nm) + "\"); ";
                        code += "default: return 0ULL; } }()";
                        out.expr = std::move(code);
                    } else {
                        std::string code = "[&]() -> uint64_t { static constexpr uint64_t _ev[] = {";
                        for (size_t k = 0; k < ev.size(); ++k) { if (k) code += ", "; code += lit(ev[k].first); }
                        code += "}; const uint64_t _cur = " + rd(r.sig) + "; for (size_t _i = 0; _i < " + std::to_string(ev.size()) + "; ++_i) if (_ev[_i] == _cur) { int64_t _j = (static_cast<int64_t>(_i) " + (fn == "next" ? "+ 1" : "- 1") + ") % " + std::to_string(ev.size()) + "; if (_j < 0) _j += " + std::to_string(ev.size()) + "; return _ev[_j]; } return _ev[0]; }()";
                        out.expr = std::move(code);
                    }
                    return out;
                }
            }
        }
        const auto root = class_root(elems);
        Cls* c = root.type;
        if (!c) return out;
        bool is_super = (elems[0]->object_type() == OT::RefObj && elems[0]->name() == "super");
        std::string acc = root.storage ? rd_raw(root.storage) : gen_cls_expr(elems[0]);
        if (root.next == elems.size()) {
            out.ok = true;
            out.field_sig = root.storage;
            out.expr = acc;
            return out;
        }
        for (size_t i = root.next; i < elems.size(); ++i) {
            std::string fn = elems[i]->name();
            if (Sig* f = c->find_field(fn)) {
                if (f->static_prop) {
                    acc = rd_raw(f);
                    out.field_owner = c;
                    out.field_receiver = cur_cls_ ? "_g_top->" : "";
                }
                else {
                    out.field_owner = c;
                    out.field_receiver = i == 1 && is_super ? c->cpp + "::" : checked_instance(n, acc) + "->";
                    acc = out.field_receiver + f->cpp;
                }
                if (i + 1 == elems.size()) {
                    out.ok = true;
                    out.expr = acc;
                    out.field_sig = f;
                    return out;
                }
                if (f->vkind != 3 || !f->cls) {
                    // `c.p.fst`: remaining elems select members of a struct-typed class field
                    uint32_t lo = 0, w = 0; bool sg = false;
                    if (f->vkind == 0 && struct_slice(ref1(f->node, "Typespec"), std::span<Node* const>(elems).subspan(i + 1), lo, w, sg)) {
                        out.field_sig = f; out.expr = acc; out.ok = true;
                        out.is_slice = true; out.slice_lo = lo; out.slice_w = w; out.slice_sgn = sg;
                    }
                    return out;
                }
                c = f->cls;
                is_super = false;
            } else if (Arr* af = c->find_arr_field(fn)) {
                if (i + 1 == elems.size()) {
                    out.ok = true;
                    out.expr = af->static_prop ? (cur_cls_ ? "_g_top->" + af->cpp : af->cpp) :
                        (i == 1 && is_super) ? (c->cpp + "::" + af->cpp) : checked_instance(n, acc) + "->" + af->cpp;
                    out.field_arr = af;
                    out.field_owner = c;
                    out.field_receiver = (i == 1 && is_super) ? "this->" : checked_instance(n, acc) + "->";
                    return out;
                }
                return out;
            } else if (Fn* m = c->find_method(fn); m && i + 1 == elems.size()) {
                out.ok = true;
                out.zero_method = m;
                out.expr = (i == 1 && is_super) ? (c->cpp + "::" + m->cpp + "()") : (m->is_static ? c->cpp + "::" + m->cpp + "()" : checked_instance(n, acc) + "->" + m->cpp + "()");
                return out;
            } else {
                uint64_t pval = 0;
                if (i + 1 == elems.size() && c->find_param(fn, pval)) {
                    out.ok = true;
                    out.is_container_query = true;
                    out.query_w = 32;
                    out.expr = lit(pval);
                    return out;
                }
                return out;
            }
        }
        return out;
    }

    // All class copy-out paths must address the same storage as assignment.
    // Reads of indexed handles return copies, so a read expression cannot
    // be used as an lvalue. Evaluate a selected index and RHS just once.
    std::string class_store(Node* lhs, const std::string& value) {
        if (lhs->object_type() != OT::BitSelect)
            return gen_cls_expr(lhs) + " = " + value + "; ";
        Arr* a = base_of(lhs).arr;
        if (!a || !a->elem_cls) {
            unsupported(lhs, "unresolved indexed class destination");
            return {};
        }
        const auto array = acc_arr(a);
        Node* index = ref1(lhs, "VpiIndex");
        if (a->akind == 3)
            return array + "[" + array_key(a, index) + "] = " + value + "; ";
        // Unsigned subtraction handles negative declared lower bounds without
        // overflowing on invalid extreme indices. Queues can grow at size().
        const auto offset = "static_cast<uint64_t>(" + as_i64(index) + ") - " +
            lit(a->akind == 0 ? static_cast<uint64_t>(a->lo) : 0);
        return "[&](auto& dst, uint64_t pos, auto val) { if (pos < dst.size()) dst[pos] = val;" +
            std::string(a->akind == 2 ? " else if (pos == dst.size()) dst.push_back(val);" : "") +
            " }(" + array + ", " + offset + ", " + value + "); ";
    }

    // Both forms of $cast evaluate the source once. Failed enum membership
    // cannot modify the destination, even transiently in a combinational block.
    std::string checked_cast(Node* lhs, Node* rhs, bool comb) {
        // A direct variable read has no side effects. Reject incompatible
        // static domains before generating a store or a C++ pointer cast.
        // In particular, null values in unrelated class variables do not
        // have the semantics of the untyped null literal.
        if (lhs->object_type() == OT::RefObj && rhs->object_type() == OT::RefObj) {
            const auto dst = resolve_ref(lhs);
            const auto src = resolve_ref(rhs);
            if (dst.sig && !dst.sig->parr) {
                if (src.arr || (src.sig && src.sig->parr)) return "0ULL";
                if (src.sig) {
                    const auto opaque = [](const Sig* s) {
                        return s->node && s->node->object_type() == OT::ChandleVar;
                    };
                    if (opaque(dst.sig) != opaque(src.sig)) return "0ULL";
                    Cls* to = dst.sig->cls;
                    Cls* from = src.sig->cls;
                    if ((to != nullptr) != (from != nullptr)) return "0ULL";
                    if (to && !to->is_interface && !from->is_interface &&
                        !class_assignable(from,to) && !class_assignable(to,from)) return "0ULL";
                }
            }
        }
        if (Cls* target = infer_cls(lhs)) return class_cast(lhs, rhs, target);
        if (lhs->object_type() != OT::RefObj) return {};
        Sig* dest = resolve_ref(lhs).sig;
        if (!dest || dest->enum_vals.empty()) return {};
        const SW sw = self(rhs);
        const auto width = std::max(sw.w, dest->w);
        if (width > 64) {
            unsupported(lhs, "wide dynamic enum cast");
            return "0ULL";
        }
        const bool sign = dest->sgn && sw.s;
        std::string out = "[&]() -> uint64_t { const uint64_t _candidate = " +
                          gen(rhs, width, sign) + "; switch (_candidate) { ";
        for (const auto& member : dest->enum_vals) {
            auto bits = member.first & maskv(dest->w);
            if (sign && dest->w && ((bits >> (dest->w - 1)) & 1ULL))
                bits |= maskv(width) & ~maskv(dest->w);
            out += "case " + lit(bits) + ": ";
        }
        out += "{ ";
        emit_store(parse_lv(lhs), and_mask("_candidate", dest->w), false, comb, out, 0);
        return out + "return 1ULL; } default: return 0ULL; } }()";
    }

    std::string class_cast(Node* lhs, Node* rhs, Cls* target) {
        const auto src = gen_cls_expr(rhs);
        const auto write = class_store(lhs, "_converted");
        const auto type = "std::shared_ptr<" + target->cpp + ">";
        // Failed casts leave the previous destination intact. A null source
        // is a successful conversion to a typed null handle.
        if (is_null_node(rhs))
            return "[&]() -> uint64_t { " + type + " _converted{}; " + write + "return 1ULL; }()";
        if (src == "nullptr") {
            unsupported(rhs, "unresolved class cast source");
            return "0ULL";
        }
        return "[&]() -> uint64_t { auto _source = (" + src +
            "); auto _converted = std::dynamic_pointer_cast<" + target->cpp +
            ">(_source); if (_source && !_converted) return 0ULL; " + write + "return 1ULL; }()";
    }

    // Concrete inheritance and interface conformance are independent.
    bool class_assignable(Cls* source, Cls* target) const {
        if (source && target && target->is_interface)
            return source == target || std::find(source->contracts.begin(), source->contracts.end(), target)
                                       != source->contracts.end();
        for (size_t depth = 0; source && depth < classes_.size(); ++depth) {
            if (source == target) return true;
            source = source->base;
        }
        return false;
    }

    // A valid output must have a destination. Validate the assignment
    // from formal to actual before emitting C++ for the write-back.
    std::string copy_object_output(Node* actual, Sig* formal, const std::string& value) {
        if (formal->vkind == 3) {
            const auto kind = actual->object_type();
            if ((kind == OT::RefObj || kind == OT::HierPath || kind == OT::BitSelect) &&
                class_assignable(formal->cls, infer_cls(actual)))
                return class_store(actual, value);
            unsupported(actual, "class output requires an assignable handle destination");
        } else if (formal->vkind == 5) {
            if (actual->object_type() == OT::RefObj) {
                auto ref = resolve_ref(actual);
                if (ref.sig && ref.sig->vkind == 5) {
                    if (!ref.sig->local && cur_rw_) cur_rw_->writes.insert(ref.sig->id);
                    return rd_raw(ref.sig) + " = " + value + "; ";
                }
            } else if (actual->object_type() == OT::HierPath) {
                ClsAccess ca = resolve_cls_hier(actual);
                if (ca.ok && ca.field_sig && ca.field_sig->vkind == 5) return ca.expr + " = " + value + "; ";
                Slice sl = resolve_hier(actual);
                if (sl.ok && sl.sig && sl.sig->vkind == 5) {
                    if (!sl.sig->local && cur_rw_) cur_rw_->writes.insert(sl.sig->id);
                    return rd_raw(sl.sig) + " = " + value + "; ";
                }
            } else if (actual->object_type() == OT::BitSelect) {
                Ref b = base_of(actual);
                Node* idx = ref1(actual, "VpiIndex");
                if (b.arr && b.arr->elem_is_event) {
                    if (cur_rw_) cur_rw_->writes.insert(b.arr->id);
                    if (b.arr->akind == 3)
                        return acc_arr(b.arr) + "[" + array_key(b.arr, idx) + "] = " + value + "; ";
                    if (b.arr->akind == 0)
                        return "{ const int64_t _ix = (" + as_i64(idx) + ") - " + std::to_string(b.arr->lo) +
                               "; if (_ix >= 0 && _ix < " + std::to_string(b.arr->depth) + ") " +
                               acc_arr(b.arr) + "[static_cast<size_t>(_ix)] = " + value + "; } ";
                    return std::string(b.arr->akind == 2 ? "vsim_seq_wr<true>(" : "vsim_seq_wr<false>(") +
                           acc_arr(b.arr) + ", " + array_key(b.arr, idx) + ", " + value + "); ";
                }
            }
            unsupported(actual, "event output requires a writable named event destination");
        } else {
            if (actual->object_type() == OT::RefObj) {
                auto ref = resolve_ref(actual);
                if (ref.sig && ref.sig->vkind == 2)
                    return rd_raw(ref.sig) + " = " + value + "; ";
            } else if (actual->object_type() == OT::HierPath) {
                ClsAccess ca = resolve_cls_hier(actual);
                if (ca.ok && ca.field_sig && ca.field_sig->vkind == 2)
                    return ca.expr + " = " + value + "; ";
            }
            unsupported(actual, "string output requires a writable string variable");
        }
        return {};
    }

    std::string gen_input_arg(Sig* param, Node* arg_expr) {
        if (!arg_expr) arg_expr = ref1(param->node, "Expr");
        if (!arg_expr) {
            if (param->vkind == 3) return "nullptr";
            if (param->vkind == 2) return "std::string()";
            if (param->vkind == 5) return "vsim_rt::VEvent::null_event()";
            return zeroc(param->w);
        }
        if (param->vkind == 3) return gen_cls_expr(arg_expr, param->cls);
        if (param->vkind == 2) return gen_str_expr(arg_expr);
        if (param->vkind == 5) return gen_event_expr(arg_expr);
        if (param->vkind == 1) return real_store_expr(param->is_shortreal, gen_real(arg_expr));
        SW a = self(arg_expr);
        uint32_t W = std::max(a.w, param->w);
        return fit(gen(arg_expr, W, a.s), W, false, param->w);
    }

    std::string marshal_to_any(Node* expr) {
        if (!expr || is_null_node(expr)) return "vsim_rt::VAnyVal(nullptr)";
        if (Cls* c = infer_cls(expr)) return "vsim_rt::VAnyVal(" + gen_cls_expr(expr, c) + ")";
        if (is_str_expr(expr)) return "vsim_rt::VAnyVal(" + gen_str_expr(expr) + ")";
        if (is_real_expr(expr)) return "vsim_rt::VAnyVal(static_cast<double>(" + gen_real(expr) + "))";
        if (is_event_expr(expr)) {
            unsupported(expr, "untyped mailbox cannot marshal named event handles");
            return "vsim_rt::VAnyVal{}";
        }
        SW a = self(expr);
        const uint32_t w = std::max<uint32_t>(a.w, 1);
        return "vsim_rt::VAnyVal(static_cast<uint64_t>(" + to64(gen(expr, w, a.s), w) + "))";
    }

    void unmarshal_from_any(Node* lhs, const std::string& tv, std::string& out, int in, bool comb) {
        if (!lhs) return;
        const std::string I = ind_s(in);
        if (Cls* lcls = infer_cls(lhs)) {
            out += I + class_store(lhs, tv + ".as_ptr<" + lcls->cpp + ">()") + "\n";
            return;
        }
        if (is_str_expr(lhs)) {
            if (lhs->object_type() == OT::RefObj) {
                Ref lr = resolve_ref(lhs);
                if (lr.sig && lr.sig->vkind == 2) {
                    if (!lr.sig->local && cur_rw_) cur_rw_->writes.insert(lr.sig->id);
                    out += I + rd_raw(lr.sig) + " = " + tv + ".as_str();\n";
                    return;
                }
            } else if (lhs->object_type() == OT::HierPath) {
                ClsAccess ca = resolve_cls_hier(lhs);
                if (ca.ok && ca.field_sig && ca.field_sig->vkind == 2) {
                    out += I + ca.expr + " = " + tv + ".as_str();\n";
                    return;
                }
            }
            TgtInfo ti = tgt_info(lhs);
            store_str(ti, tv + ".as_str()", out, in, comb);
            return;
        }
        if (is_event_expr(lhs)) {
            unsupported(lhs, "untyped mailbox cannot unmarshal named event handles");
            return;
        }
        if (is_real_expr(lhs)) {
            const bool dst_sr = is_shortreal_expr(lhs);
            const std::string v = real_store_expr(dst_sr, tv + ".as_double()");
            if (lhs->object_type() == OT::HierPath) {
                ClsAccess ca = resolve_cls_hier(lhs);
                if (ca.ok && ca.field_sig) {
                    out += I + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" + v + ");\n";
                    return;
                }
            }
            LV lv = parse_lv(lhs);
            emit_store(lv, v, false, comb, out, in);
            return;
        }
        if (lhs->object_type() == OT::HierPath) {
            ClsAccess ca = resolve_cls_hier(lhs);
            if (ca.ok && ca.field_sig) {
                const uint32_t fw = ca.field_sig->w;
                if (fw <= 64)
                    out += I + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" +
                           and_mask(tv + ".as_u64()", fw) + ");\n";
                else
                    out += I + ca.expr + " = " + ty(fw) + "::from_u64(" + tv + ".as_u64());\n";
                return;
            }
        }
        LV lv = parse_lv(lhs);
        emit_store(lv, fit(tv + ".as_u64()", 64, false, lv.w), false, comb, out, in);
    }

    // Resolve only simple, unique class names. A same-named nested class
    // cannot safely be selected by insertion order in the flat name map.
    Cls* scoped_constructor(Node* call) {
        Node* prefix = ref1(call, "Prefix");
        if (!prefix || prefix->object_type() != OT::RefObj) return nullptr;
        Cls* match = nullptr;
        for (const auto& candidate : classes_) {
            if (candidate->sv_name != prefix->name()) continue;
            if (match) return nullptr;
            match = candidate.get();
        }
        return match;
    }

    // Only families used by a shallow copy need a virtual copy operation.
    std::unordered_set<Cls*> copy_roots_;

    // Allocate the explicitly selected subtype even through a base handle.
    // Literal defaults need no caller scope. Other defaults require binding
    // in the declaration environment and must not capture caller locals.
    std::string construct_class(Node* n, Cls* type, Cls* target) {
        if (!type || type->is_interface || (target && !class_assignable(type, target))) {
            unsupported(n, "unresolved or incompatible constructor target");
            return "nullptr";
        }
        // A virtual class may be a handle target or base, never the
        // concrete type selected by a constructor.
        if (type->node && type->node->get_field_bool("VpiVirtual")) {
            unsupported(n,"CLASS_VIRTUAL_NEW: cannot construct virtual class "+type->node->name());
            return "nullptr";
        }
        const auto actuals = constructor_args(n, type, lst(n, "Tf_call_args"));
        return "[&]{ auto _o = std::make_shared<" + type->cpp + ">(); _o->__sv_new(" + actuals + "); return _o; }()";
    }

    // The default constructor has no formals. Base arguments belong to
    // the inheritance edge and must not be supplied by the allocator.
    std::string constructor_args(Node* n, Cls* type, std::span<Node* const> args) {
        Fn* ctor = type->ctor;
        if (args.size() > (ctor ? ctor->params.size() : 0)) {
            unsupported(n, "too many constructor arguments for " + type->sv_name);
            return "nullptr";
        }
        std::string al;
        for (size_t i = 0; ctor && i < ctor->params.size(); ++i) {
            Sig* p = ctor->params[i];
            Node* arg = i < args.size() ? args[i] : ref1(p->node, "Expr");
            if (sequence_input(ctor,i)) {
                if (i) al += ", ";
                al += sequence_argument(n,p,i<args.size() ? arg : nullptr);
                continue;
            }
            if (!arg || (i >= args.size() && arg->object_type() != OT::Constant)) {
                unsupported(n, std::string(arg ? "nonliteral constructor default for " : "missing constructor argument for ") +
                               type->sv_name + "." + p->node->name());
                return "nullptr";
            }
            if (i) al += ", ";
            // Materialize a fresh value for an input map. A declaration
            // reference copies its fallback too. A keyed pattern is built in
            // caller scope using exactly the formal's index representation.
            if (p->parr && p->parr->akind==3) {
                if (ctor->param_dirs[i]!=1) {
                    unsupported(arg,"associative constructor formal requires input direction");
                    return {};
                }
                if (auto* map=resolve_arr_expr(arg)) {
                    if (!same_map_domain(p->parr,map)) {
                        unsupported(arg,"incompatible associative constructor argument");
                        return {};
                    }
                    if (cur_rw_) cur_rw_->reads.insert(map->id);
                    al+=arr_expr_cpp(arg);
                } else {
                    std::string init;
                    if (arg->object_type()!=OT::Operation ||
                        arg->get_field_int("VpiOpType")!=V::VpiAssignmentPatternOp ||
                        !emit_map_value(p->parr,arg,"_argument",init,"")) {
                        unsupported(arg,"expected associative constructor value or keyed pattern");
                        return {};
                    }
                    al+="[&]{ "+map_storage(p->parr)+" _argument; "+init+"return _argument; }()";
                }
            }
            else if (p->vkind == 3) al += gen_cls_expr(arg, p->cls);
            else if (p->vkind == 2) al += gen_str_expr(arg);
            else {
                SW a = self(arg);
                uint32_t w = std::max(a.w, p->w);
                al += fit(gen(arg, w, a.s), w, false, p->w);
            }
        }
        return al;
    }

    // Only a direct first statement can supply the superclass call.
    // It is emitted in the prologue, before this level's properties.
    static bool super_new(Node* n) {
        if (!n || n->object_type() != OT::MethodTaskCall || n->name() != "new") return false;
        Node* prefix = ref1(n, "Prefix");
        return prefix && prefix->object_type() == OT::RefObj && prefix->name() == "super";
    }
    static Node* first_super(Fn* ctor) {
        if (!ctor || !ctor->is_ctor) return nullptr;
        Node* first = ref1(ctor->node, "Stmt");
        if (first && first->object_type() == OT::Begin) {
            auto stmts = lst(first, "Stmts");
            first = stmts.empty() ? nullptr : stmts.front();
        }
        return super_new(first) ? first : nullptr;
    }

    std::string constructor_prologue(Cls* type) {
        Node* call = first_super(type->ctor);
        std::string code;
        if (type->base) {
            Node* ext = ref1(type->node, "Extends");
            auto args = lst(ext, "Arguments");
            if (call && !args.empty()) unsupported(call, "both extends arguments and explicit super.new");
            if (call) args = lst(call, "Tf_call_args");
            const auto actuals = constructor_args(call ? call : type->node, type->base, args);
            code = "    " + type->base->cpp + "::__sv_new(" + actuals + ");\n";
        } else if (call) {
            unsupported(call, "super.new without a concrete base");
        }
        return code + "    __sv_finit();\n";
    }

    std::string gen_cls_expr(Node* n, Cls* expected_cls = nullptr) {
        if (!n || is_null_node(n)) return "nullptr";
        if (n->object_type()==OT::SysFuncCall && n->name()=="vfe.process.self") {
            if (!process_type_ || (expected_cls && expected_cls!=process_type_) || !lst(n,"Tf_call_args").empty())
                unsupported(n,"invalid process handle");
            process_site_=n;
            return "_g_top->_process_self(\""+cstr(n->file)+"\","+std::to_string(n->line_no)+")";
        }
        switch (n->object_type()) {
            case OT::Operation: {
                const auto op = n->get_field_int("VpiOpType");
                const auto args = lst(n, "Operands");
                if (op == V::VpiCastOp && args.size() == 1) {
                    Cls* target = resolve_class_of_var(n);
                    Cls* source = infer_cls(args[0]);
                    // An explicit class cast may preserve identity or widen
                    // to a base. A checked downcast belongs to $cast.
                    if (target && is_null_node(args[0])) return "nullptr";
                    if (class_assignable(source, target)) return gen_cls_expr(args[0], target);
                    unsupported(n, "unresolved or incompatible static class cast");
                    return "nullptr";
                }
                if (op == V::VpiConditionOp && args.size() == 3 && expected_cls) {
                    const SW condition = self(args[0]);
                    // C++ evaluates exactly one branch and the destination
                    // gives sibling subclasses a common shared handle type.
                    return "(" + nz(gen(args[0], condition.w, condition.s), condition.w) +
                           " ? " + gen_cls_expr(args[1], expected_cls) + " : " +
                           gen_cls_expr(args[2], expected_cls) + ")";
                }
                unsupported(n, "unsupported class handle operation");
                return "nullptr";
            }
            case OT::RefObj: {
                if (n->name() == "this" || n->name() == "super") {
                    if (!cur_cls_ || (expected_cls && !class_assignable(cur_cls_, expected_cls))) {
                        unsupported(n, "unresolved implicit class conversion from " + n->name());
                        return "nullptr";
                    }
                    if (expected_cls && expected_cls != cur_cls_)
                        return "std::dynamic_pointer_cast<" + expected_cls->cpp + ">(this->shared_from_this())";
                    return "std::dynamic_pointer_cast<" + cur_cls_->cpp + ">(this->shared_from_this())";
                }
                Ref r = resolve_ref(n);
                if (r.sig) {
                    std::string acc = (cur_cls_ && !r.sig->local) ? ("_g_top->" + r.sig->cpp) : r.sig->cpp;
                    if (expected_cls && r.sig->cls && !class_assignable(r.sig->cls, expected_cls)) {
                        unsupported(n, "unresolved implicit class conversion from " + r.sig->cls->sv_name +
                                       " to " + expected_cls->sv_name);
                        return "nullptr";
                    }
                    if (expected_cls && r.sig->cls && r.sig->cls != expected_cls)
                        return "std::dynamic_pointer_cast<" + expected_cls->cpp + ">(" + acc + ")";
                    return acc;
                }
                return "nullptr";
            }
            case OT::HierPath: {
                ClsAccess ca = resolve_cls_hier(n);
                if (ca.ok && ca.field_sig && ca.field_sig->cls && expected_cls &&
                    !class_assignable(ca.field_sig->cls, expected_cls)) {
                    unsupported(n, "incompatible hierarchical class handle conversion");
                    return "nullptr";
                }
                if (ca.ok) return ca.expr;
                unsupported(n, "unresolved hierarchical class handle");
                return "nullptr";
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                if (b.arr && b.arr->elem_cls) {
                    Node* idx = ref1(n, "VpiIndex");
                    if (b.arr->akind == 0) return "vsim_ard_w(" + acc_arr(b.arr) + ", " + as_i64(idx) + ", " + std::to_string(b.arr->lo) + ")";
                    if (b.arr->akind == 1 || b.arr->akind == 2) return "vsim_seq_rd(" + acc_arr(b.arr) + ", " + as_i64(idx) + ")";
                    return "vsim_map_rd(" + acc_arr(b.arr) + ", " + array_key(b.arr, idx) + ")";
                }
                return "nullptr";
            }
            case OT::FuncCall: {
                std::string fn = n->name();
                auto args = lst(n, "Tf_call_args");
                if (process_type_ && expected_cls==process_type_ && (fn=="new" || fn=="__copy_new__")) {
                    unsupported(n,"cannot construct a process handle");
                    return "nullptr";
                }
                if (fn == "new") return construct_class(n, expected_cls, expected_cls);
                if (fn == "__copy_new__" && !args.empty()) {
                    Cls* source = infer_cls(args[0]);
                    if (!source || source->is_interface || (expected_cls && !class_assignable(source, expected_cls))) {
                        unsupported(n, "unresolved or incompatible class copy");
                        return "nullptr";
                    }
                    auto* root = source;
                    while (root->base) root = root->base;
                    copy_roots_.insert(root);
                    // The virtual operation preserves the runtime type. The
                    // result is always at least as derived as the source.
                    const auto src = checked_instance(n, gen_cls_expr(args[0], source));
                    return "std::static_pointer_cast<" + source->cpp + ">(" + src + "->__sv_copy())";
                }
                if (Fn* f = resolve_fn(n)) {
                    gen_fn(f);
                    std::string call = ((f->owner_cls && f->is_static && cur_cls_ != f->owner_cls) ? (f->owner_cls->cpp + "::" + f->cpp) : f->cpp) + "(";
                    for (size_t i = 0; i < f->params.size(); ++i) {
                        if (i) call += ", ";
                        if (sequence_input(f,i)) {
                            call += sequence_argument(n,f->params[i],i<args.size() ? args[i] : nullptr);
                            continue;
                        }
                        if (i >= args.size()) call += (f->params[i]->vkind == 3 ? std::string("nullptr") : zeroc(f->params[i]->w));
                        else if (f->params[i]->parr) call += arr_expr_cpp(args[i]);
                        else if (f->params[i]->vkind == 3) call += gen_cls_expr(args[i], f->params[i]->cls);
                        // Class-valued factories still take typed arguments.
                        // Packing strings as numbers loses high bytes and length.
                        else if (f->params[i]->vkind == 2) call += gen_str_expr(args[i]);
                        else {
                            SW a = self(args[i]);
                            uint32_t W = std::max(a.w, f->params[i]->w);
                            call += fit(gen(args[i], W, a.s), W, false, f->params[i]->w);
                        }
                    }
                    return call + ")";
                }
                return "nullptr";
            }
            case OT::MethodFuncCall: {
                if (n->name() == "new") return construct_class(n, scoped_constructor(n), expected_cls);
                return gen_method_call_expr(n);
            }
            default:
                return "nullptr";
        }
    }

    // Each axis uses the numeric low endpoint. A valid total offset alone
    // cannot distinguish an invalid column from the next physical row.
    std::string fixed_offset(Arr* a, std::span<Node* const> indices, Node* use) {
        if (indices.size()!=a->fixed_axes.size()) {
            unsupported(use,"incomplete fixed array selection");
            return "int64_t{-1}";
        }
        std::string code="([&]() -> int64_t { uint64_t _off=0; bool _valid=true; ";
        for (size_t i=0;i<indices.size();++i) {
            auto* ix=indices[i];
            if (!ix || self(ix).w>64 || is_real_expr(ix) || is_str_expr(ix) || resolve_arr_expr(ix)) {
                unsupported(use,"expected integral fixed array index");
                return "int64_t{-1}";
            }
            const auto [low,count]=a->fixed_axes[i];
            code+="{ const uint64_t _axis=uint64_t("+as_i64(ix)+")-"+lit(uint64_t(low))+
                "; _valid &= _axis<"+lit(count)+"; _off=_off*"+lit(count)+"+_axis; } ";
        }
        return code+"return _valid ? int64_t(_off) : int64_t{-1}; }())";
    }

    // Lexical arrays already have a checked flat index. A class member
    // instead arrives as nested BitSelect nodes rooted in a HierPath.
    struct FixedMember {
        Arr* array;
        std::string storage;
        std::vector<Node*> indices;
    };
    std::optional<FixedMember> fixed_member(Node* n) {
        std::vector<Node*> reversed;
        auto* base=n;
        while (base && base->object_type()==OT::BitSelect) {
            reversed.push_back(ref1(base,"VpiIndex"));
            base=ref1(base,"Actual_group");
        }
        if (!base || base->object_type()!=OT::HierPath || reversed.size()<2) return {};
        auto access=resolve_cls_hier(base);
        auto* a=access.field_arr;
        if (!a || a->fixed_axes.empty() || reversed.size()!=a->fixed_axes.size()) return {};
        if (a->ew>64 || a->elem_is_real || a->elem_is_str || a->elem_cls) {
            unsupported(n,"unsupported fixed member element type");
            return {};
        }
        std::reverse(reversed.begin(),reversed.end());
        return FixedMember{a,access.expr,std::move(reversed)};
    }

    // Resolve one unpacked selection before treating the next index as a
    // packed bit. Fixed rows still require declared-bound translation.
    // A field store creates the entire record. Insert sibling defaults
    // without replacing values previously written at the same key.
    std::string record_siblings(Arr* a,Node* site) {
        if (!cur_fn_ || !cur_fn_->owner_cls || a->record_owner.empty()) {
            unsupported(site,"record store requires the declaring class");
            return {};
        }
        std::string code;
        for (auto* member:cur_fn_->owner_cls->arr_fields) {
            if (member==a || member->record_owner!=a->record_owner) continue;
            if (member->akind!=3 || member->assoc_str_key!=a->assoc_str_key ||
                member->key_width!=a->key_width || member->key_signed!=a->key_signed)
                unsupported(site,"record columns have inconsistent key types");
            if (cur_rw_) cur_rw_->writes.insert(member->id);
            code+="(void)"+member->cpp+"[_key]; ";
        }
        return code;
    }

    Arr* sequence_row(Node* row) {
        if (!row || row->object_type()!=OT::BitSelect) return nullptr;
        auto* a = base_of(row).arr;
        if (!a || a->axes.size()!=2) return nullptr;
        return a;
    }

    // Unsigned subtraction avoids overflow at either end of the signed
    // domain. An out-of-range offset cannot pass the storage bounds check.
    std::string row_offset(const Arr* a, Node* index) {
        const auto& axis = a->axes[1];
        auto value = as_i64(index);
        if (axis.kind!=V::VpiStaticArray) return value;
        const auto first = lit(static_cast<uint64_t>(axis.first));
        value = "uint64_t("+value+")";
        return "int64_t("+(axis.descending ? first+"-"+value : value+"-"+first)+")";
    }

    // Snapshot the receiver before resolving an index or a value. Either
    // expression can refer to the same declaration on another instance.
    struct RowAccess {
        Arr* array;
        std::string storage, index;
        std::string pointer(bool create) const {
            if (array->akind!=3) return "vsim_outer_row("+storage+", "+index+")";
            if (create) return "(&"+storage+"["+index+"])";
            return "vsim_lookup_row("+storage+", "+index+")";
        }
    };
    RowAccess bind_row(Arr* a, Node* row) {
        auto storage = acc_arr(a);
        auto index = array_key(a,ref1(row,"VpiIndex"));
        if (cur_rw_) cur_rw_->reads.insert(a->id);
        if (a->akind!=3)
            index = "int64_t(uint64_t("+index+") - "+lit(static_cast<uint64_t>(a->lo))+")";
        return {a,storage,index};
    }

    // A queue range yields a sequence even for i:i. Keep packed
    // part-select sizing out of the path for these expressions.
    Arr* queue_slice(Node* n) {
        if (!n || n->object_type() != OT::PartSelect) return nullptr;
        Arr* a = base_of(n).arr;
        if (!a || a->akind != 2) return nullptr;
        if (!a->axes.empty() || !a->record_owner.empty() || a->elem_cls ||
            a->elem_is_real || (!a->elem_is_str && a->ew > 64))
            unsupported(n, "expected a flat integral or string queue slice");
        return a;
    }

    bool slice_compatible(Arr* dst, Arr* src) const {
        return dst->akind == 2 && dst->axes.empty() && src->akind == 2 && src->axes.empty() &&
            dst->elem_is_str == src->elem_is_str && dst->ew == src->ew && dst->esgn == src->esgn &&
            !dst->elem_cls && !dst->elem_is_real && dst->record_owner.empty() && src->record_owner.empty();
    }

    std::string slice_index(Node* slice, const char* field) {
        Node* n = ref1(slice, field);
        if (!n || is_str_expr(n) || is_real_expr(n) || resolve_arr_expr(n) || self(n).w > 64) {
            unsupported(slice, "expected a scalar queue slice bound up to 64 bits");
            return "{}";
        }
        return as_i64(n);
    }

    std::string read_slice(Node* n, Arr* src) {
        if (cur_rw_) cur_rw_->reads.insert(src->id);
        const auto lo = slice_index(n, "Left_range");
        const auto hi = slice_index(n, "Right_range");
        return "([&]() { const int64_t _qlo = " + lo + "; const int64_t _qhi = " + hi +
            "; return vsim_q_slice(" + acc_arr(src) + ", _qlo, _qhi); }())";
    }

    // Snapshot all RHS values before writing through a possibly aliased
    // receiver. Keep each bound expression in its own full expression.
    void assign_slice(Node* lhs, Arr* a, Node* rhs, Node* rscope, std::string& o, const std::string& I) {
        if (cur_rw_) cur_rw_->writes.insert(a->id);
        const auto dst = acc_arr(a);
        const auto lo = slice_index(lhs, "Left_range");
        const auto hi = slice_index(lhs, "Right_range");
        cur_scope_ = rscope;
        o += I + "{ std::deque<" + arr_elem_cpp_type(a) + "> _values;\n";
        if (Arr* src = queue_slice(rhs)) {
            if (!slice_compatible(a, src)) unsupported(rhs, "incompatible queue slice elements");
            else o += I + "  _values = " + read_slice(rhs, src) + ";\n";
        } else if (Arr* src = resolve_arr_expr(rhs)) {
            if (!slice_compatible(a, src)) unsupported(rhs, "incompatible queue slice source");
            else {
                if (cur_rw_) cur_rw_->reads.insert(src->id);
                o += I + "  _values = " + arr_expr_cpp(rhs) + ";\n";
            }
        } else if (!emit_sequence_pattern(a, rhs, "_values", o, I + "  ")) {
            unsupported(rhs, "expected a queue, slice or positional sequence pattern");
        }
        o += I + "  const int64_t _lo = " + lo + "; const int64_t _hi = " + hi + ";\n";
        o += I + "  vsim_q_store(" + dst + ", _lo, _hi, _values); }\n";
    }

    Arr* resolve_arr_expr(Node* n) {
        if (!n) return nullptr;
        if (n->object_type() == OT::RefObj) {
            Ref r = resolve_ref(n);
            return r.arr;
        }
        if (n->object_type() == OT::HierPath) {
            ClsAccess ca = resolve_cls_hier(n);
            if (ca.ok && ca.field_arr) return ca.field_arr;
            auto elems = path_elems(n);
            size_t si = 0;
            if (!elems.empty()) {
                Ref hr = hierarchy_root(elems, si, true);
                if (hr.arr && si == elems.size()) return hr.arr;
            }
        }
        return nullptr;
    }

    // Physical storage starts at the numeric low bound. Array equality pairs
    // elements by declaration position even when bounds and directions differ.
    std::string positional_comparison(Node* n, Node* lhs, Node* rhs, bool four, bool valid, bool ne, bool exact) {
        Arr* a = resolve_arr_expr(lhs);
        Arr* b = resolve_arr_expr(rhs);
        // Sequences compare by length and position. Handle equality is
        // pointer identity. Never let a whole sequence reach scalar lowering.
        const auto sequence = [](const Arr* x) { return x && (x->akind == 1 || x->akind == 2); };
        if (sequence(a) || sequence(b)) {
            if (four || !valid || !sequence(a) || !sequence(b) ||
                !a->axes.empty() || !b->axes.empty() || a->elem_cls != b->elem_cls ||
                a->elem_is_str != b->elem_is_str || a->elem_is_real != b->elem_is_real ||
                (!a->elem_cls && !a->elem_is_str &&
                 (a->ew != b->ew || a->esgn != b->esgn || a->ew > 64))) {
                unsupported(n, "unsupported or incompatible sequence comparison");
                return four ? "vsim_rt::lv_x1()" : "0ULL";
            }
            if (cur_rw_) {
                cur_rw_->reads.insert(a->id);
                cur_rw_->reads.insert(b->id);
            }
            // Bind each operand once. Four iterators allow deque/vector
            // comparisons and reject equal prefixes of unequal lengths.
            return std::string("static_cast<uint64_t>(") + (ne ? "!" : "") +
                   "([](const auto& _a, const auto& _b){ return std::equal(_a.begin(), _a.end(), "
                   "_b.begin(), _b.end()); })(" + arr_expr_cpp(lhs) + ", " + arr_expr_cpp(rhs) + "))";
        }
        if ((!a || a->akind) && (!b || b->akind)) return {};
        auto supported = [](const Arr* x) {
            if (!x || x->akind || x->elem_cls || x->elem_is_str || x->depth <= 0 || x->ew > 64) return false;
            const uint64_t span = static_cast<uint64_t>(std::max(x->left, x->right)) -
                                  static_cast<uint64_t>(std::min(x->left, x->right));
            return span == static_cast<uint64_t>(x->depth - 1);
        };
        if (!valid || !supported(a) || !supported(b) || a->depth != b->depth ||
            a->ew != b->ew || a->esgn != b->esgn) {
            unsupported(n, "unsupported or incompatible fixed array comparison");
            return four ? "vsim_rt::lv_x1()" : "0ULL";
        }
        if (cur_rw_) {
            cur_rw_->reads.insert(a->id);
            cur_rw_->reads.insert(b->id);
        }
        const bool reverse = (a->left > a->right) != (b->left > b->right);
        const std::string args = "(" + arr_expr_cpp(lhs) + ", " + arr_expr_cpp(rhs) + ")";
        const std::string pair = reverse ? "_a[_i], _b[_a.size()-1-_i]" : "_a[_i], _b[_i]";
        // Bind each operand once. A known mismatch dominates unknown bits
        // anywhere in the remaining elements of a logical comparison.
        if (four) {
            const std::string cmp = exact ? "vsim_rt::lv_ceq" : "vsim_rt::lv_eq";
            return "([](const auto& _a, const auto& _b){ auto _eq = vsim_rt::lv_true(); "
                   "for (size_t _i=0; _i<_a.size(); ++_i) _eq = vsim_rt::lv_and(_eq, " +
                   cmp + "(" + pair + ")); return " + (ne ? "vsim_rt::lv_not(_eq)" : "_eq") + "; })" + args;
        }
        const std::string end = reverse ? "_b.rbegin()" : "_b.begin()";
        return std::string("static_cast<uint64_t>(") + (ne ? "!" : "") +
               "([](const auto& _a, const auto& _b){ return std::equal(_a.begin(), _a.end(), " +
               end + "); })" + args + ")";
    }

    // All call paths need the same unpacked input binding. Copy a supplied
    // sequence by value, or construct a fresh default at each call site.
    // Missing inputs and scalar arguments must never turn into empty arrays.
    static bool sequence_input(Fn* fn,size_t i) {
        auto* a=fn->params[i]->parr;
        return fn->param_dirs[i]==1 && a && (a->akind==1 || a->akind==2);
    }

    std::string sequence_argument(Node* call,Sig* param,Node* supplied) {
        auto* dst=param->parr;
        auto* arg=supplied ? supplied : ref1(param->node,"Expr");
        auto fail=[&](const std::string& issue) {
            unsupported(arg ? arg : call,"sequence input "+param->node->name()+": "+issue);
            return std::string("{}");
        };
        if (!arg) return fail("missing actual and default");
        auto type=std::string(dst->akind==2 ? "std::deque<" : "std::vector<")+arr_elem_cpp_type(dst)+">";
        if (arg->object_type()==OT::FuncCall && arg->name()=="__empty_queue__")
            return type+"{}";
        if (auto* src=resolve_arr_expr(arg)) {
            if (!supplied) return fail("nonliteral default requires declaration scope");
            auto value=arr_expr_cpp(arg);
            if (value.empty() || !src->axes.empty() || (src->akind!=1 && src->akind!=2) ||
                src->elem_cls || src->elem_is_str || src->elem_is_real ||
                src->ew!=dst->ew || src->esgn!=dst->esgn)
                return fail("incompatible element type or shape");
            if (cur_rw_) cur_rw_->reads.insert(src->id);
            if (src->akind==dst->akind) return value;
            return "[&]{ const auto& _seq = "+value+"; return "+type+"(_seq.begin(), _seq.end()); }()";
        }
        if (!supplied) {
            for (auto* item:lst(arg,"Operands"))
                if (!item || item->object_type()!=OT::Constant)
                    return fail("expected literal elements in a formal default");
        }
        std::string init;
        if (!emit_sequence_pattern(dst,arg,"_arg",init,""))
            return fail("expected a queue, dynamic array or positional pattern");
        return "[&]{ "+type+" _arg; "+init+"return _arg; }()";
    }

    std::string arr_expr_cpp(Node* n) {
        if (!n) return "";
        if (n->object_type() == OT::RefObj) {
            Ref r = resolve_ref(n);
            if (r.arr) return acc_arr(r.arr);
        }
        if (n->object_type() == OT::HierPath) {
            ClsAccess ca = resolve_cls_hier(n);
            if (ca.ok && ca.field_arr) return ca.expr;
            auto elems = path_elems(n);
            size_t si = 0;
            if (!elems.empty()) {
                Ref hr = hierarchy_root(elems, si, true);
                if (hr.arr && si == elems.size()) return acc_arr(hr.arr);
            }
        }
        return "";
    }

    // Seed from the first stored value. Empty reductions yield zero,
    // including product and AND. Wide operators retain every limb.
    std::string wide_map_reduction(const Arr* a, const std::string& ac, const std::string& method) {
        const char* op = method=="sum" ? "+" : method=="product" ? "*" : method=="and" ? "&" :
                         method=="or" ? "|" : method=="xor" ? "^" : nullptr;
        if (!op || a->akind!=3 || a->ew<=64) return {};
        return "[&]() { const auto& _src="+ac+"; auto _it=_src.begin(); if (_it==_src.end()) return "+
            ty(a->ew)+"{}; auto _value=_it->second; while (++_it!=_src.end()) _value=_value "+
            op+" _it->second; return _value; }()";
    }

    // Sizing and emission may visit the same iterator in either order.
    // Register each declaration once and rediscover index use on both passes.
    void bind_iterators(Node* call, Node* we, bool* uses_index) {
        // bind every hidden var of this call: `<it>.index` -> _wp (position), the iterator -> _wi (value)
        std::function<void(Node*, int)> bind_all = [&](Node* x, int d) {
            if (!x || d > 64) return;
            if (x->object_type() == OT::RefObj || x->object_type() == OT::BitSelect) {
                if (Node* ag = x->get_field_ref("Actual_group"); ag && ag->parent == call) {
                    const bool is_ix = ag->name().size() > 6 && ag->name().ends_with(".index");
                    if (is_ix && uses_index) *uses_index = true;
                    if (sig_by_node_.count(ag)) return;
                    int64_t sz = ag->get_field_int("VpiSize");
                    // A packed record iterator references the complete stored
                    // value. Its field slice may start above the low word.
                    if (sz <= 0 || sz > kMaxWidth || (sz > 64 && ag->object_type()!=OT::StructVar)) sz = 64;
                    Sig* s = new_sig(ag, is_ix ? "_wp" : "_wi", static_cast<uint32_t>(sz), is_signed_var(ag), true);
                    s->cpp = is_ix ? "_wp" : "_wi";
                    if (ag->object_type() == OT::StringVar) s->vkind = 2;
                    if (ag->object_type() == OT::ClassVar) {
                        s->vkind = 3;
                        s->cls = resolve_class_of_var(ag);
                        if (!s->cls) unsupported(ag, "unknown iterator class");
                    }
                }
            }
            if (x->object_type() == OT::Operation) for (Node* y : lst(x, "Operands")) bind_all(y, d + 1);
            // A member projection's first path element owns the iterator
            // binding. Later segments refer to fields on that receiver.
            if (x->object_type()==OT::HierPath) {
                const auto path=lst(x,"Path_elems");
                if (!path.empty()) bind_all(path.front(),d+1);
            }
            // A lowered record field is a slice whose base is the iterator
            // reference. Never follow arbitrary declaration back-references.
            if (x->object_type() == OT::PartSelect && x->get_field_bool("VpiStructMember"))
                bind_all(ref1(x, "Actual_group"), d + 1);
            for (const char* fld : {"VpiIndex", "Left_range", "Right_range", "Prefix", "VpiCondition"}) bind_all(ref1(x, fld), d + 1);
            for (Node* y : lst(x, "Tf_call_args")) bind_all(y, d + 1);
        };
        bind_all(we, 0);
    }

    // Emit the projection with the bound _wi value and optional _wp key.
    bool with_iter_expr(Node* call, std::string& code, uint32_t& key_w, bool& key_s, bool* uses_index = nullptr) {
        Node* we = ref1(call, "With");
        if (!we) return false;
        bind_iterators(call,we,uses_index);
        SW sw = self(we);
        key_w = sw.w;
        key_s = sw.s;
        code = gen(we, sw.w, sw.s);
        return true;
    }

    // Capture object or wide record values before any callbacks, including when the
    // destination aliases it. Distinct keys select original handles or
    // source positions, never the projected value itself.
    bool emit_object_projection(Arr* dst, const std::string& target, Node* call,
                                bool blocking, std::string& out, const std::string& indent) {
        if (!call || call->object_type()!=OT::MethodFuncCall || !ref1(call,"With")) return false;
        const auto method=call->name();
        const bool index=method=="unique_index";
        const bool unique=index || method=="unique";
        const bool first=method=="find_first", last=method=="find_last";
        if (!unique && !first && !last && method!="find") return false;
        auto* prefix=ref1(call,"Prefix");
        auto* src=resolve_arr_expr(prefix);
        if (!src) return false;
        const bool wide=!unique && src->ew>64 && src->ets && src->ets->object_type()==OT::StructTypespec &&
                        src->ets->get_field_bool("VpiPacked");
        if (!wide && !src->elem_cls) return false;
        const bool domain=wide ? dst->ew==src->ew && dst->ets==src->ets :
                          index ? !dst->elem_is_str && !dst->elem_cls && !dst->elem_is_real && dst->ew==32
                                : dst->elem_cls==src->elem_cls;
        std::string key;
        uint32_t width=0;
        bool sign=false, indexed=false;
        if (!blocking || !domain || src->akind==3 || !src->axes.empty() || !src->fixed_axes.empty() ||
            !dst->axes.empty() || dst->bounded_queue || (dst->akind!=1 && dst->akind!=2) ||
            !lst(call,"Tf_call_args").empty() || !with_iter_expr(call,key,width,sign,&indexed) ||
            indexed || !width || width>64 || (!unique && width!=1)) {
            unsupported(call,"expected matching sequence element or int index and scalar projection");
            return true;
        }
        if (cur_rw_) {
            cur_rw_->reads.insert(src->id);
            cur_rw_->writes.insert(dst->id);
        }
        out+=indent+"{ const auto _source="+arr_expr_cpp(prefix)+"; std::decay_t<decltype("+target+")> _matches; ";
        if (unique) out+="std::set<uint64_t> _seen; ";
        if (index) out+="uint32_t _pos=0; ";
        out+="for (const auto& _wi : _source) { ";
        const auto predicate=unique ? "_seen.insert(static_cast<uint64_t>("+key+")).second" : key;
        out+="if ("+predicate+") { ";
        if (last) out+="_matches.clear(); ";
        out+="_matches.push_back("+std::string(index ? "_pos" : "_wi")+"); ";
        if (first) out+="break; ";
        out+="} ";
        if (index) out+="++_pos; ";
        out+="} "+target+"=std::move(_matches); }\n";
        return true;
    }

    // The projection is numeric, but the output of a locator can be a
    // whole string value or the string key of a sparse entry. Stage the
    // result until all reads finish so q=q.find(...) is safe.
    bool emit_text_locator(Arr* dst, const std::string& target, Node* call,
                           bool blocking, std::string& out, const std::string& indent) {
        if (!call || call->object_type()!=OT::MethodFuncCall || !ref1(call,"With")) return false;
        const auto method=call->name();
        const bool index=method=="find_index" || method=="find_first_index" || method=="find_last_index";
        const bool unique=method=="unique";
        if (!index && !unique && method!="find" && method!="find_first" && method!="find_last") return false;
        Node* prefix=ref1(call,"Prefix");
        auto* src=resolve_arr_expr(prefix);
        if (!src) return false;
        const bool text_key=index && src->akind==3 && src->assoc_str_key;
        const bool text_value=!index && src->akind!=3 && src->elem_is_str;
        if (!text_value && !text_key && !dst->elem_is_str) return false;
        if (!(text_value || text_key) || !dst->elem_is_str || !blocking || dst->bounded_queue ||
            (dst->akind!=1 && dst->akind!=2) || !src->axes.empty() || !lst(call,"Tf_call_args").empty() ||
            (text_key && (src->elem_is_str || src->elem_cls || src->ew>64))) {
            unsupported(call,"expected an unbounded string locator destination and compatible source");
            return true;
        }
        std::string predicate;
        uint32_t width=0;
        bool sign=false, indexed=false;
        // Projected unique compares the complete string, retaining the
        // first original value of each distinct key, even on self-assignment.
        if (unique) {
            auto* projection=ref1(call,"With");
            bind_iterators(call,projection,&indexed);
            if (!is_str_expr(projection) || indexed) {
                unsupported(call,"expected a string uniqueness key");
                return true;
            }
            predicate="_seen.insert("+gen_str_expr(projection)+").second";
        } else if (!with_iter_expr(call,predicate,width,sign,&indexed) || width>64 || indexed) {
            unsupported(call,"expected a scalar predicate over the locator value");
            return true;
        }
        if (cur_rw_) {
            cur_rw_->reads.insert(src->id);
            cur_rw_->writes.insert(dst->id);
        }
        const bool first=method=="find_first" || method=="find_first_index";
        const bool last=method=="find_last" || method=="find_last_index";
        out+=indent+"{ const auto& _source="+arr_expr_cpp(prefix)+"; std::decay_t<decltype("+target+")> _found; ";
        if (unique) out+="std::set<std::string> _seen; ";
        out+="for (const auto& _entry : _source) { ";
        out+=text_key ? "const uint64_t _wi=vsim_seq_val(_entry); " : "const auto& _wi=_entry; ";
        out+="(void)_wi; if ("+predicate+") { ";
        if (last) out+="_found.clear(); ";
        out+=text_key ? "_found.push_back(_entry.first); " : "_found.push_back(_wi); ";
        if (first) out+="break; ";
        out+="} } "+target+"=std::move(_found); }\n";
        return true;
    }

    // Seek using open or closed bounds on the composite key. A failed
    // search cannot publish a cursor from a neighboring row. Snapshot
    // the selector before storing since it can alias the cursor.
    std::string gen_sparse_step(Node* call, const std::string& map, bool outer, const std::string& op) {
        auto args = lst(call,"Tf_call_args");
        Node* cursor = args.back();
        auto* key = cursor->object_type()==OT::RefObj ? resolve_ref(cursor).sig : nullptr;
        if (!key || !key->node || key->node->get_field_bool("VpiConstantVariable") ||
            key->parr || key->vkind!=0 || key->w!=32 || key->sgn) {
            unsupported(call,"typed sparse navigation requires a writable int unsigned cursor");
            return "0ULL";
        }
        std::string code = "[&]() -> uint64_t { const auto& _map = "+map+"; ";
        if (!outer) code += "const uint64_t _base = static_cast<uint64_t>(static_cast<uint32_t>("+
                            gen(args[0],32,false)+")) << 32; ";
        if (op=="first") code += outer ? "auto _it=_map.begin(); " : "auto _it=_map.lower_bound(_base); ";
        else if (op=="last") code += outer ? "auto _it=_map.end(); " : "auto _it=_map.upper_bound(_base | 0xffffffffULL); ";
        else {
            auto word = "static_cast<uint64_t>(static_cast<uint32_t>("+gen(cursor,32,false)+"))";
            auto limit = outer ? "("+word+" << 32)" : "(_base | "+word+")";
            if (outer && op=="next") limit += " | 0xffffffffULL";
            code += std::string("auto _it=_map.")+(op=="next" ? "upper_bound(" : "lower_bound(")+limit+"); ";
        }
        if (op=="last" || op=="prev") code += "if (_it==_map.begin()) return 0; --_it; ";
        else code += "if (_it==_map.end()) return 0; ";
        if (!outer) code += "if ((_it->first >> 32)!=(_base >> 32)) return 0; ";
        emit_store(parse_lv(cursor),outer ? "(_it->first >> 32)" : "(_it->first & 0xffffffffULL)",false,false,code,0);
        return code+"return 1; }()";
    }

    // IEEE 1800 associative traversal. Bind the map once and update the
    // caller's cursor only on success. Bounds work even for an absent key.
    std::string gen_assoc_step(Node* call, Arr* array, const std::string& map) {
        if (array->string_rank) {
            auto cursors=lst(call,"Tf_call_args");
            if (cursors.size()!=array->string_rank || (call->name()!="first" && call->name()!="next") ||
                ref1(call,"With")) {
                unsupported(call,"expected complete string traversal");
                return "0ULL";
            }
            std::string key="std::string{}",assign;
            std::unordered_set<Sig*> seen;
            for (auto* ref:cursors) {
                auto* sig=ref && ref->object_type()==OT::RefObj ? resolve_ref(ref).sig:nullptr;
                // A module process keeps its loop variables on the model.
                // Only allow those slots when the call and declaration
                // belong to the same loop. A shadowed module name cannot
                // substitute for the lexical cursor.
                auto* loop=call->parent ? call->parent->parent : nullptr;
                bool cursor=loop && loop->object_type()==OT::ForStmt && sig && sig->node &&
                    sig->node==ref1(ref,"Actual_group") && sig->node->parent==loop;
                if (!sig || sig->vkind!=2 || (!sig->local && !cursor) || !seen.insert(sig).second) {
                    unsupported(call,"expected distinct local string cursors");
                    return "0ULL";
                }
                if (!sig->local) note_write(sig->id);
                const auto name=rd_raw(sig);
                key+="+"+name+"+char(0)";
                assign+="_end=_it->first.find(char(0),_start); "+name+
                        "=_it->first.substr(_start,_end-_start); _start=_end+1; ";
            }
            if (cur_rw_) cur_rw_->reads.insert(array->id);
            auto lookup=call->name()=="first" ? "begin()" : "upper_bound("+key+")";
            return "[&]() -> uint64_t { const auto& _map="+map+"; auto _it=_map."+lookup+
                   "; if (_it==_map.end()) return 0; size_t _start=0,_end; "+assign+"return 1; }()";
        }
        auto args = lst(call, "Tf_call_args");
        Node* arg = args.size() == 1 ? args[0] : nullptr;
        Sig* key = arg && arg->object_type() == OT::RefObj ? resolve_ref(arg).sig : nullptr;
        // String inputs are emitted as const references. They cannot be
        // used as writable cursors until input-copy lowering is available.
        bool readonly_input = false;
        if (key && array->assoc_str_key && cur_fn_) {
            for (size_t i = 0; i < cur_fn_->params.size(); ++i)
                if (cur_fn_->params[i] == key && cur_fn_->param_dirs[i] == 1) readonly_input = true;
        }
        if (array->wildcard_key) {
            unsupported(call,"WILDCARD_CURSOR: associative traversal requires a declared key type");
            return "0ULL";
        }
        if (!key || array->key_cls || readonly_input || key->parr || key->vkind != (array->assoc_str_key ? 2 : 0) ||
            (array->key_width > 64 ? key->w != array->key_width : (!array->assoc_str_key && key->w > 64)) || ref1(call, "With")) {
            unsupported(call, "associative " + call->name() + " requires one writable matching key variable");
            return "0ULL";
        }
        if (cur_rw_) cur_rw_->reads.insert(array->id);
        const auto method = call->name();
        std::string code = "[&]() -> uint64_t { const auto& _map = " + map + "; ";
        if (method == "first") code += "auto _it = _map.begin(); ";
        else if (method == "last") code += "auto _it = _map.end(); ";
        else {
            const auto value = array->assoc_str_key ? rd_raw(key) : array_key(array, arg);
            code += std::string("auto _it = _map.") + (method == "next" ? "upper_bound(" : "lower_bound(") + value + "); ";
        }
        if (method == "last" || method == "prev")
            code += "if (_it == _map.begin()) return 0; --_it; ";
        else
            code += "if (_it == _map.end()) return 0; ";
        if (array->assoc_str_key) {
            if (!key->local) note_write(key->id);
            code += rd_raw(key) + " = _it->first; return 1; }()";
        } else if (array->key_width > 64) {
            // A matching packed cursor can receive the entire stored key.
            emit_store(parse_lv(arg), "_it->first", false, false, code, 0);
            code += "return 1ULL; }()";
        } else {
            const auto lv = parse_lv(arg);
            const auto bits = and_mask("static_cast<uint64_t>(_it->first)", key->w);
            emit_store(lv, bits, false, false, code, 0);
            // An undersized cursor receives the low bits and status -1.
            const auto restored = key->sgn ? "vsim_sext(" + bits + ", " + std::to_string(key->w) + ")"
                                           : "static_cast<int64_t>(" + bits + ")";
            code += "return " + restored + " == _it->first ? 1ULL : 0xffffffffULL; }()";
        }
        return code;
    }

#include "cpp_codegen_random.inc"

    // A selected field or navigation result is a value, not necessarily
    // a signal. Bind the receiver's declaration, never an equal-width enum
    // or an associative container with a similarly named method.
    Node* enum_receiver(Node* call) {
        auto* p=ref1(call,"Prefix");
        if (!p) return nullptr;
        if (p->object_type()==OT::RefObj) {
            p=ref1(p,"Actual_group");
            if (!p || p->object_type()!=OT::EnumVar) return nullptr;
        } else if (p->object_type()!=OT::MethodFuncCall &&
                   !(p->object_type()==OT::PartSelect && p->get_field_bool("VpiStructMember"))) {
            return nullptr;
        }
        auto* ts=unwrap_ts(ref1(p,"Typespec"));
        return ts && ts->object_type()==OT::EnumTypespec ? ts : nullptr;
    }

    std::string enum_call(Node* n,Node* type) {
        const auto method=n->name();
        const bool label=method=="name", move=method=="next" || method=="prev";
        auto args=lst(n,"Tf_call_args");
        auto members=lst(type,"Enum_consts");
        auto width=ts_width(type);
        auto fail=[&](const std::string& reason) {
            unsupported(n,"enum "+method+": "+reason);
            return label ? std::string("std::string{}") : std::string("0ULL");
        };
        if (opts_.four_state || width<1 || width>64 || members.empty())
            return fail("expected a nonempty two-state simulation table of at most 64 bits");
        if ((!move && !label && method!="num" && method!="first" && method!="last") ||
            args.size()>(move ? 1U : 0U) || ref1(n,"With"))
            return fail("invalid method or arguments");
        // Capture the receiver before the step. Evaluate both exactly once,
        // even on invalid encodings and value-independent endpoint calls.
        auto* receiver=ref1(n,"Prefix");
        std::string out=label ? "[&]() -> std::string { " : "[&]() -> uint64_t { ";
        out+="[[maybe_unused]] const uint64_t _cur = "+gen(receiver,static_cast<uint32_t>(width),false)+"; ";
        std::string count=std::to_string(members.size())+"ULL";
        if (method=="num") return out+"return "+count+"; }()";
        if (move) {
            auto step=args.empty() ? std::string("1U") : "static_cast<uint32_t>("+as_i64(args[0])+")";
            out+="const uint64_t _step = "+step+" % "+count+"; ";
        }
        out+=label ? "switch (_cur) { " : "static constexpr uint64_t _ev[] = {";
        for (auto* member:members) {
            auto cv=parse_const(member);
            if (!cv.ok || cv.w>64) return fail("unresolved enum literal");
            if (label) out+="case "+lit(cv.v())+": return \""+cstr(member->name())+"\"; ";
            else out+=lit(cv.v())+", ";
        }
        if (label) return out+"default: return {}; } }()";
        out+="}; ";
        if (!move) return out+"return _ev["+(method=="first" ? "0" : count+"-1")+"]; }()";
        // A nonmember yields the base type's default in two-state mode.
        // Do not promote it to the first (possibly nonzero) enumerator.
        out+="for (uint64_t _i=0; _i<"+count+"; ++_i) if (_ev[_i]==_cur) return _ev[(_i+";
        return out+(method=="next" ? "_step" : count+"-_step")+")%"+count+"]; return 0ULL; }()";
    }

    std::string gen_method_call_expr(Node* n) {
        // Scope draws carry the writable target in Prefix. Classify
        // the call before inspecting that target's type, as in self().
        if (is_scope_draw(n)) return scope_random_call(n);
        if (auto* type=enum_receiver(n)) {
            auto value=enum_call(n,type);
            return n->name()=="name" ? "vsim_rt::sv_str_to_u64("+value+")" : value;
        }
        Node* pfx = ref1(n, "Prefix");
        std::string mname = n->name();
        auto args = lst(n, "Tf_call_args");
        // Never route an inline constraint to an unrelated method or
        // container fallback that would ignore its With field.
        if (mname == "randomize" && ref1(n, "With")) {
            auto* type = infer_cls(pfx);
            if (!type || type->find_method(mname) || args.size()>1) {
                unsupported(n, "inline randomization requires a built-in object randomize call");
                return "0ULL";
            }
        }
        if (mname=="constraint_mode" && pfx && !infer_cls(pfx)) {
            const bool task=n->object_type()==OT::MethodTaskCall;
            if ((task && args.size()==1) || (!task && args.empty()))
                if (auto value=named_mode(n,pfx,false,task ? args.front() : nullptr)) return *value;
            unsupported(n,"RAND_CONSTRAINT_MODE: expected one named scalar constraint and task setter or function getter");
            return "0ULL";
        }
        // A rand handle's activation belongs to its containing object.
        // A non-rand class receiver still selects the whole-object setter.
        if (mname == "rand_mode" && pfx) {
            auto bit=field_mode(n,pfx,false);
            if (bit) {
                if (args.empty()) return "static_cast<uint64_t>(" + *bit + ")";
                if (args.size()!=1 || n->object_type()!=OT::MethodTaskCall) {
                    unsupported(n,"rand_mode setter used as a value or invalid arity");
                    return "0ULL";
                }
                return "(" + *bit + " = ((" + gen(args[0],32,false) + ") & 1ULL) != 0)";
            }
            if (!infer_cls(pfx)) {
                unsupported(n,"rand_mode needs a rand field");
                return "0ULL";
            }
        }
        // 1. Class handle method call
        if (Cls* pc = infer_cls(pfx)) {
            bool is_super = (pfx && pfx->object_type() == OT::RefObj && pfx->name() == "super");
            Fn* m = (mname == "new") ? pc->ctor : pc->find_method(mname);
            if (!m && random_builtin(mname)) {
                // A null target fails the built-in draw without entering the
                // solver or invoking hooks. Bind once so an indexed receiver
                // or a function returning a handle is evaluated only once.
                // Keep the ordinary dereference diagnostic for other methods.
                if (mname == "randomize" && !is_super && pfx && pfx->name() != "this") {
                    const auto handle = tmp();
                    const auto source = gen_cls_expr(pfx);
                    const auto draw = random_call(n, pc, handle + "->");
                    return "[&]() -> uint64_t { const auto " + handle + " = (" + source +
                           "); if (!" + handle + ") return 0ULL; return " + draw + "; }()";
                }
                const auto receiver = is_super || (pfx && pfx->name() == "this")
                    ? "this->" : checked_instance(n, gen_cls_expr(pfx)) + "->";
                return random_call(n, pc, receiver);
            }
            if (!m && mname == "constraint_mode") {
                if (n->object_type()==OT::MethodTaskCall && args.size()==1 && family_mode(pc,n))
                    return checked_instance(n,gen_cls_expr(pfx))+"->_set_family_rule(15u,(("+gen(args[0],32,false)+")&1ULL)!=0)";
                unsupported(n, "class randomization method " + mname);
                return "0ULL";
            }
            std::string call;
            if (is_super) call = pc->cpp + "::" + (m ? m->cpp : ("m_" + sanitize(mname))) + "(";
            else if (m && m->is_static) call = pc->cpp + "::" + m->cpp + "(";
            else call = checked_instance(n, gen_cls_expr(pfx)) + "->" + (m ? m->cpp : ("m_" + sanitize(mname))) + "(";
            if (m) {
                bool m_out = false;
                for (int d : m->param_dirs) if (d != 1) m_out = true;
                if (std::any_of(m->params.begin(),m->params.end(),[](auto* s){ return s->string_record!=nullptr; }) &&
                    (m_out || args.size()!=m->params.size())) {
                    unsupported(n,"string record method requires complete input arguments");
                    return "0ULL";
                }
                const bool untyped_mb = pc->is_mailbox && pc->mb_elem_vkind == -1 && mname != "new" && mname != "num";
                if (m_out) {
                    // output/inout/ref formals bind to non-const references: go through temporaries and write back.
                    std::string lam = "[&]() { ";
                    std::string post;
                    for (size_t i = 0; i < m->params.size(); ++i) {
                        if (i) call += ", ";
                        const int dir = i < m->param_dirs.size() ? m->param_dirs[i] : 1;
                        if (sequence_input(m,i)) {
                            call += sequence_argument(n,m->params[i],i<args.size() ? args[i] : nullptr);
                            continue;
                        }
                        if (m->params[i]->parr && i < args.size()) { call += arr_expr_cpp(args[i]); continue; }
                        if (dir == 1) {
                            if (untyped_mb && i < args.size()) call += marshal_to_any(args[i]);
                            else if (m->params[i]->parr) call += "";
                            else call += gen_input_arg(m->params[i], i < args.size() ? args[i] : nullptr);
                            continue;
                        }
                        const std::string tv = tmp();
                        if (untyped_mb) {
                            lam += "vsim_rt::VAnyVal " + tv + "{}; ";
                            if (i < args.size()) unmarshal_from_any(args[i], tv, post, 0, false);
                            call += tv;
                            continue;
                        }
                        const std::string pt = sig_cpp_type(m->params[i], false);
                        if (m->params[i]->vkind == 3 || m->params[i]->vkind == 2 || m->params[i]->vkind == 5) {
                            if (dir == 3 && i < args.size())
                                lam += pt + " " + tv + " = " + gen_input_arg(m->params[i], args[i]) + "; ";
                            else
                                lam += pt + " " + tv + "{}; ";
                            if (i < args.size()) post += copy_object_output(args[i], m->params[i], tv);
                        } else {
                            if (dir == 3 && i < args.size())
                                lam += pt + " " + tv + " = " + gen_input_arg(m->params[i], args[i]) + "; ";
                            else
                                lam += pt + " " + tv + " = " + zeroc(m->params[i]->w) + "; ";
                            if (i < args.size()) {
                                std::string wb = tv;
                                if (m->params[i]->vkind == 1 && is_real_expr(args[i]) &&
                                    m->params[i]->is_shortreal != is_shortreal_expr(args[i])) {
                                    const std::string dv = m->params[i]->is_shortreal
                                        ? ("vsim_rt::sv_bits_to_shortreal(static_cast<uint32_t>(" + tv + "))")
                                        : ("std::bit_cast<double>(static_cast<uint64_t>(" + tv + "))");
                                    wb = real_store_expr(is_shortreal_expr(args[i]), dv);
                                }
                                bool done = false;
                                if (args[i]->object_type() == OT::HierPath) {
                                    ClsAccess ca = resolve_cls_hier(args[i]);
                                    if (ca.ok && ca.field_sig) {
                                        post += ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" +
                                                fit(wb, m->params[i]->w, m->params[i]->sgn, ca.field_sig->w) + "); ";
                                        done = true;
                                    }
                                }
                                if (!done) {
                                    LV lv = parse_lv(args[i]);
                                    emit_store(lv, fit(wb, m->params[i]->w, m->params[i]->sgn, lv.w), false, false, post, 0);
                                }
                            }
                        }
                        call += tv;
                    }
                    // Both tasks and functions copy outputs back after the
                    // call. A task has no return object to materialize.
                    if (m->is_task) return lam + call + "); " + post + "}()";
                    if (pc->is_mailbox && (mname == "try_get" || mname == "try_peek") && !post.empty())
                        lam += "auto _fr = " + call + "); if (_fr) { " + post + "} return _fr; }()";
                    else
                        lam += "auto _fr = " + call + "); " + post + "return _fr; }()";
                    return lam;
                }
                for (size_t i = 0; i < m->params.size(); ++i) {
                    if (i) call += ", ";
                    if (sequence_input(m,i)) {
                        call += sequence_argument(n,m->params[i],i<args.size() ? args[i] : nullptr);
                        continue;
                    }
                    if (untyped_mb && i < args.size()) call += marshal_to_any(args[i]);
                    else if (m->params[i]->parr) call += (i < args.size() ? arr_expr_cpp(args[i]) : "");
                    else if (m->params[i]->string_record && i < args.size()) call += string_record_value(m->params[i]->string_record,args[i]);
                    else call += gen_input_arg(m->params[i], i < args.size() ? args[i] : nullptr);
                }
            }
            return call + ")";
        }
        if (auto* a = sequence_row(pfx); a && !ref1(n,"With")) {
            const auto access = bind_row(a,pfx);
            if (mname=="size" && args.empty() && a->axes[1].kind!=V::VpiStaticArray)
                return "[&]() -> uint64_t { auto* _row="+access.pointer(false)+"; return _row ? _row->size() : 0; }()";
            if (mname=="delete" && args.empty() && a->axes[1].kind!=V::VpiStaticArray) {
                if (cur_rw_) cur_rw_->writes.insert(a->id);
                return "[&]() -> uint64_t { if (auto* _row="+access.pointer(false)+") _row->clear(); return 0; }()";
            }
            if (mname=="sum" && args.empty()) {
                // Unsigned wrap followed by truncation implements modular
                // addition even for signed elements and negative sums.
                return "[&]() -> uint64_t { auto* _row="+access.pointer(false)+
                    "; return _row ? "+and_mask("vsim_seq_sum(*_row)",a->ew)+" : 0; }()";
            }
            const bool push = mname=="push_back" || mname=="push_front";
            const bool pop = mname=="pop_back" || mname=="pop_front";
            if (!a->bounded_queue && a->axes[1].kind==V::VpiQueueArray &&
                ((push && args.size()==1) || (pop && args.empty()))) {
                if (cur_rw_) cur_rw_->writes.insert(a->id);
                std::string code = "[&]() -> uint64_t { ";
                if (push) {
                    const auto sw = self(args[0]);
                    const auto width = std::max(a->ew,sw.w);
                    code += "const auto _value="+fit(gen(args[0],width,sw.s),width,false,a->ew)+"; ";
                }
                code += "auto* _row="+access.pointer(push)+"; ";
                if (push) return code+"if (_row) _row->"+mname+"(_value); return 0; }()";
                return code+"return _row ? vsim_q_"+mname+"(*_row) : 0; }()";
            }
        }
        // 2. Fixed, dynamic, queue and associative array methods
        if (Arr* a = resolve_arr_expr(pfx)) {
            any_container_ = true;
            std::string ac = arr_expr_cpp(pfx);
            if (mname.starts_with("vfe.sparse.1.")) {
                // The C# producer flattens a single uint-indexed member of
                // each uint-indexed record into one ordered 64-bit map.
                const bool owners = mname == "vfe.sparse.1.owners.count";
                const bool present = mname == "vfe.sparse.1.owners.exists";
                const bool cells = mname == "vfe.sparse.1.cells.count";
                const bool selected = mname == "vfe.sparse.1.cells.exists";
                const bool outer = mname.starts_with("vfe.sparse.1.owners.");
                const auto op = mname.substr(mname.rfind('.')+1);
                const bool step = (mname=="vfe.sparse.1.owners."+op || mname=="vfe.sparse.1.cells."+op) &&
                    (op=="first" || op=="last" || op=="prev" || op=="next");
                if (!(owners || present || cells || selected || step) || ref1(n,"With") ||
                    a->akind != 3 || !a->sparse_rows || !a->integral_key ||
                    a->key_width != 64 || a->key_signed || !a->axes.empty() ||
                    args.size() != (owners ? 0u : (selected || (step && !outer)) ? 2u : 1u) ||
                    std::any_of(args.begin(),args.end(),[&](Node* x) { return !x || self(x).w != 32; })) {
                    unsupported(n,"invalid typed sparse record query");
                    return "0ULL";
                }
                if (cur_rw_) cur_rw_->reads.insert(a->id);
                if (step) return gen_sparse_step(n,ac,outer,op);
                if (owners) return "vsim_owner_count(" + ac + ")";
                auto owner = "static_cast<uint32_t>(" + gen(args[0],32,false) + ")";
                if (selected) {
                    auto key = "static_cast<uint32_t>(" + gen(args[1],32,false) + ")";
                    return "static_cast<uint64_t>(" + ac + ".count((static_cast<uint64_t>(" +
                           owner + ") << 32) | " + key + "))";
                }
                return std::string("vsim_cell_count<") + (present ? "true" : "false") + ">(" + ac + ", " + owner + ")";
            }
            if (a->string_record) {
                if ((mname=="push_front" || mname=="push_back") && args.size()==1 && !ref1(n,"With")) {
                    if (cur_rw_) cur_rw_->writes.insert(a->id);
                    return "("+ac+"."+mname+"("+string_record_value(a->string_record,args[0])+"), 0ULL)";
                }
                if (mname!="size" || !args.empty() || ref1(n,"With")) {
                    unsupported(n,"unsupported string record queue method "+mname);
                    return "0ULL";
                }
            }
            if (a->axes.size()==2 && a->akind==2 && !a->bounded_queue &&
                (mname=="push_front" || mname=="push_back") && args.size()==1 && !ref1(n,"With")) {
                if (cur_rw_) cur_rw_->writes.insert(a->id);
                return "("+ac+"."+mname+"("+sequence_value(a,args[0],1)+"), 0ULL)";
            }
            if (!a->axes.empty() && a->akind!=0 && mname=="delete" && args.empty() && !ref1(n,"With")) {
                if (cur_rw_) cur_rw_->writes.insert(a->id);
                return "("+ac+".clear(), 0ULL)";
            }
            if (!a->axes.empty() && mname != "size" &&
                !(a->akind==3 && (mname=="exists" || mname=="num"))) {
                unsupported(n, "nested sequence method " + mname);
                return "0ULL";
            }
            if (a->akind == 3 && (mname == "first" || mname == "last" || mname == "next" || mname == "prev"))
                return gen_assoc_step(n, a, ac);
            // `with` forms (IEEE 1800 7.12): sort/rsort by key, reductions over the key
            const bool text_fold = a->elem_is_str && a->akind != 3 &&
                (mname == "sum" || mname == "product" || mname == "and" || mname == "or" || mname == "xor");
            if (ref1(n, "With") && (!a->elem_is_str || text_fold) && !a->elem_cls) {
                std::string kx; uint32_t kw = 64; bool ks = false;
                bool indexed = false;
                if (with_iter_expr(n, kx, kw, ks, &indexed)) {
                    // The frontend currently describes item.index as an int.
                    // Never substitute a position for a nonintegral map key.
                    if (indexed && (mname == "sort" || mname == "rsort" || a->akind == 0 ||
                                    (a->akind == 3 && (a->assoc_str_key || a->key_cls || !a->key_width || a->key_width > 32)))) {
                        unsupported(n, "unsupported index domain for array method with clause");
                        return "0ULL";
                    }
                    const std::string key = ks && kw < 64 ? "vsim_sext(static_cast<uint64_t>(" + kx + "), " + std::to_string(kw) + ")"
                                          : ks ? "static_cast<int64_t>(" + kx + ")" : "static_cast<uint64_t>(" + kx + ")";
                    const std::string kt = ks ? "int64_t" : "uint64_t";
                    const std::string params = std::string(text_fold ? "const std::string& _wi" : "uint64_t _wi") +
                                               (indexed ? ", uint64_t _wp" : "");
                    auto keyfn = "[&](" + params + ") -> " + kt + " { (void)_wi; return " + key + "; }";
                    if (n->object_type() == OT::MethodTaskCall && a->akind != 3 &&
                        (mname == "find" || mname == "find_first" || mname == "find_last")) {
                        // Preserve predicate evaluations without allocating
                        // a queue the statement cannot observe.
                        if (cur_rw_) cur_rw_->reads.insert(a->id);
                        const std::string index = indexed ? ", _pos++" : "";
                        const std::string stop = mname == "find_first" ? "break;" : "";
                        return "[&]{ auto _kf = " + keyfn + "; " + (indexed ? "uint64_t _pos = 0; " : "") +
                               "for (const auto& _x : " + ac + ") { if (_kf(vsim_seq_val(_x)" + index +
                               ")) { " + stop + " } } return 0ULL; }()";
                    }
                    if (mname == "sort" || mname == "rsort") {
                        const std::string cmp = mname == "sort" ? "<" : ">";
                        return "[&]{ auto _kf = " + keyfn + "; std::stable_sort(" + ac + ".begin(), " + ac +
                               ".end(), [&](const auto& _a, const auto& _b) { return _kf(vsim_seq_val(_a)) " + cmp + " _kf(vsim_seq_val(_b)); }); return 0ULL; }()";
                    }
                    const uint64_t m = kw >= 64 ? ~0ULL : ((1ULL << kw) - 1ULL);
                    const std::string ms = std::to_string(m) + "ULL";
                    auto red = [&](const std::string& init, const std::string& op) {
                        const std::string counter = indexed && a->akind != 3 ? "uint64_t _pos = 0; " : "";
                        const std::string index = !indexed ? "" : a->akind == 3
                            ? ", static_cast<uint32_t>(_x.first)" : ", _pos++";
                        // Length and equality must observe the full string.
                        const std::string item = text_fold ? "_x" : "vsim_seq_val(_x)";
                        return "[&]{ auto _kf = " + keyfn + "; uint64_t _r = " + init + "; " + counter + "for (const auto& _x : " + ac +
                               ") { const uint64_t _k = static_cast<uint64_t>(_kf(" + item + index + ")); _r = " + op + "; } return _r & " + ms + "; }()";
                    };
                    if (mname == "sum") return red("0ULL", "_r + _k");
                    if (mname == "product") return "(" + ac + ".empty() ? 0ULL : " + red("1ULL", "_r * _k") + ")";
                    if (mname == "or") return red("0ULL", "_r | _k");
                    if (mname == "and") return "(" + ac + ".empty() ? 0ULL : " + red("~0ULL", "_r & _k") + ")";
                    if (mname == "xor") return red("0ULL", "_r ^ _k");
                }
            }
            if (mname == "size" || mname == "num") {
                if (a->akind == 0) return std::to_string(a->depth) + "ULL";
                return "static_cast<uint64_t>(" + ac + ".size())";
            }
            if (mname == "pop_back") return a->elem_is_str ? ("vsim_rt::sv_str_to_u64(vsim_q_pop_back(" + ac + "))") : ("vsim_q_pop_back(" + ac + ")");
            if (mname == "pop_front") return a->elem_is_str ? ("vsim_rt::sv_str_to_u64(vsim_q_pop_front(" + ac + "))") : ("vsim_q_pop_front(" + ac + ")");
            if (mname == "exists" && !args.empty()) return "static_cast<uint64_t>(" + ac + ".count(" + array_key(a, args[0]) + ") > 0)";
            if (mname == "push_back" && !args.empty()) {
                if (a->elem_cls) return "(" + ac + ".push_back(" + gen_cls_expr(args[0], a->elem_cls) + "), 0ULL)";
                if (a->elem_is_str) return "(" + ac + ".push_back(" + gen_str_expr(args[0]) + "), 0ULL)";
                SW av = self(args[0]);
                uint32_t W = std::max(av.w, a->ew);
                return "(" + ac + ".push_back(static_cast<" + arr_elem_cpp_type(a) + ">(" + fit(gen(args[0], W, av.s), W, false, a->ew) + ")), 0ULL)";
            }
            if (mname == "push_front" && !args.empty()) {
                if (a->elem_cls) return "(" + ac + ".push_front(" + gen_cls_expr(args[0], a->elem_cls) + "), 0ULL)";
                if (a->elem_is_str) return "(" + ac + ".push_front(" + gen_str_expr(args[0]) + "), 0ULL)";
                SW av = self(args[0]);
                uint32_t W = std::max(av.w, a->ew);
                return "(" + ac + ".push_front(static_cast<" + arr_elem_cpp_type(a) + ">(" + fit(gen(args[0], W, av.s), W, false, a->ew) + ")), 0ULL)";
            }
            if (mname == "delete") {
                if (args.empty()) return "(" + ac + ".clear(), 0ULL)";
                if (a->akind == 3) return "(" + ac + ".erase(" + array_key(a, args[0]) + "), 0ULL)";
                return "(vsim_seq_erase(" + ac + ", " + as_i64(args[0]) + "), 0ULL)";
            }
            if (mname == "insert" && args.size() >= 2) {
                if (a->elem_cls) return "(vsim_seq_insert(" + ac + ", " + as_i64(args[0]) + ", " + gen_cls_expr(args[1], a->elem_cls) + "), 0ULL)";
                if (a->elem_is_str) return "(vsim_seq_insert(" + ac + ", " + as_i64(args[0]) + ", " + gen_str_expr(args[1]) + "), 0ULL)";
                SW av = self(args[1]);
                uint32_t W = std::max(av.w, a->ew);
                return "(vsim_seq_insert(" + ac + ", " + as_i64(args[0]) + ", static_cast<" + arr_elem_cpp_type(a) + ">(" + fit(gen(args[1], W, av.s), W, false, a->ew) + ")), 0ULL)";
            }
            if (mname == "reverse") return "(std::reverse(" + ac + ".begin(), " + ac + ".end()), 0ULL)";
            if (mname == "sort") return "(std::sort(" + ac + ".begin(), " + ac + ".end()), 0ULL)";
            if (mname == "rsort") return "(std::sort(" + ac + ".begin(), " + ac + ".end(), std::greater<>{}), 0ULL)";
            if (mname == "shuffle") return "(std::shuffle(" + ac + ".begin(), " + ac + ".end(), vsim_rt::sv_rng()), 0ULL)";
            if (mname == "unique") return "(vsim_seq_unique(" + ac + "), 0ULL)";
            if (auto reduction=wide_map_reduction(a,ac,mname); !reduction.empty()) return reduction;
            if (mname == "sum") return "vsim_seq_sum(" + ac + ")";
            if (mname == "product") return "vsim_seq_product(" + ac + ")";
            if (mname == "min") return "vsim_seq_min(" + ac + ")";
            if (mname == "max") return "vsim_seq_max(" + ac + ")";
            if (mname == "or") return "vsim_seq_or(" + ac + ")";
            if (mname == "and") return "vsim_seq_and(" + ac + ")";
            if (mname == "xor") return "vsim_seq_xor(" + ac + ")";
        }
        // 3. String methods (real std::string + <charconv>/<algorithm>/<format>)
        if (pfx && pfx->object_type() == OT::RefObj) {
            Ref r = resolve_ref(pfx);
            if (r.sig && r.sig->vkind == 2) {
                std::string sr = rd_raw(r.sig);
                if (mname == "len") return "static_cast<uint64_t>(" + sr + ".size())";
                if (mname == "getc" && !args.empty()) return "vsim_rt::sv_str_getc_s(" + sr + ", " + as_i64(args[0]) + ")";
                if (mname == "putc" && args.size() >= 2) {
                    SW csw = self(args[1]);
                    return "([&]() -> uint64_t { vsim_rt::sv_str_putc_s(" + sr + ", " + as_i64(args[0]) + ", " + to64(gen(args[1], std::max<uint32_t>(csw.w, 1), false), std::max<uint32_t>(csw.w, 1)) + "); return 0ULL; }())";
                }
                if (mname == "itoa" && !args.empty()) return "([&]() -> uint64_t { vsim_rt::sv_str_itoa_s(" + sr + ", " + as_i64(args[0]) + "); return 0ULL; }())";
                if (mname == "hextoa" && !args.empty()) {
                    SW vsw = self(args[0]);
                    return "([&]() -> uint64_t { vsim_rt::sv_str_hextoa_s(" + sr + ", " + to64(gen(args[0], std::max<uint32_t>(vsw.w, 1), false), std::max<uint32_t>(vsw.w, 1)) + "); return 0ULL; }())";
                }
                if (mname == "octtoa" && !args.empty()) {
                    SW vsw = self(args[0]);
                    return "([&]() -> uint64_t { vsim_rt::sv_str_octtoa_s(" + sr + ", " + to64(gen(args[0], std::max<uint32_t>(vsw.w, 1), false), std::max<uint32_t>(vsw.w, 1)) + "); return 0ULL; }())";
                }
                if (mname == "bintoa" && !args.empty()) {
                    SW vsw = self(args[0]);
                    return "([&]() -> uint64_t { vsim_rt::sv_str_bintoa_s(" + sr + ", " + to64(gen(args[0], std::max<uint32_t>(vsw.w, 1), false), std::max<uint32_t>(vsw.w, 1)) + "); return 0ULL; }())";
                }
                if (mname == "realtoa" && !args.empty()) {
                    SW vsw = self(args[0]);
                    return "([&]() -> uint64_t { vsim_rt::sv_str_realtoa_s(" + sr + ", " + to64(gen(args[0], std::max<uint32_t>(vsw.w, 1), false), std::max<uint32_t>(vsw.w, 1)) + "); return 0ULL; }())";
                }
                if (mname == "atoi") return "static_cast<uint64_t>(vsim_rt::sv_str_atoi(" + sr + "))";
                if (mname == "atohex") return "static_cast<uint64_t>(vsim_rt::sv_str_atohex(" + sr + "))";
                if (mname == "atobin") return "static_cast<uint64_t>(vsim_rt::sv_str_atobin(" + sr + "))";
                if (mname == "atooct") return "static_cast<uint64_t>(vsim_rt::sv_str_atooct(" + sr + "))";
                if (mname == "atoreal") return "vsim_rt::sv_str_atoreal(" + sr + ")";
                if (mname == "toupper") return "vsim_rt::sv_str_to_u64(vsim_rt::sv_str_toupper_s(" + sr + "))";
                if (mname == "tolower") return "vsim_rt::sv_str_to_u64(vsim_rt::sv_str_tolower_s(" + sr + "))";
                if (mname == "substr" && args.size() >= 2) return "vsim_rt::sv_str_to_u64(vsim_rt::sv_str_substr_s(" + sr + ", " + as_i64(args[0]) + ", " + as_i64(args[1]) + "))";
                if (mname == "compare" && !args.empty()) return "static_cast<uint64_t>(vsim_rt::sv_str_compare(" + sr + ", " + gen_str_expr(args[0]) + "))";
                if (mname == "icompare" && !args.empty()) return "static_cast<uint64_t>(vsim_rt::sv_str_icompare(" + sr + ", " + gen_str_expr(args[0]) + "))";
            }
            if (r.sig && !r.sig->enum_vals.empty()) {
                const auto& ev = r.sig->enum_vals;
                if (mname == "num") return std::to_string(ev.size()) + "ULL";
                if (mname == "first") return lit(ev.front().first);
                if (mname == "last") return lit(ev.back().first);
                if (mname == "next" || mname == "prev") {
                    std::string step = args.empty() ? "1LL" : as_i64(args[0]);
                    std::string out = "[&]() -> uint64_t { static constexpr uint64_t _ev[] = {";
                    for (size_t k = 0; k < ev.size(); ++k) { if (k) out += ", "; out += lit(ev[k].first); }
                    out += "}; const uint64_t _cur = " + rd(r.sig) + "; for (size_t _i = 0; _i < " + std::to_string(ev.size()) + "; ++_i) if (_ev[_i] == _cur) { int64_t _j = (static_cast<int64_t>(_i) " + (mname == "next" ? "+ (" : "- (") + step + ")) % " + std::to_string(ev.size()) + "; if (_j < 0) _j += " + std::to_string(ev.size()) + "; return _ev[_j]; } return _ev[0]; }()";
                    return out;
                }
                if (mname == "name" && compat()) {
                    std::string out = "[&]() -> uint64_t { switch (" + rd(r.sig) + ") { ";
                    for (const auto& [val, nm] : ev) out += "case " + lit(val) + ": return vsim_rt::sv_str_to_u64(\"" + cstr(nm) + "\"); ";
                    out += "default: return 0ULL; } }()";
                    return out;
                }
            }
        }
        unsupported(n, "unresolved method " + mname);
        return "0ULL";
    }

    SW self_impl(Node* n) {
        switch (n->object_type()) {
            case OT::Constant: {
                if (is_null_node(n)) return {64, false};
                ConstVal cv = parse_const(n);
                if (!cv.ok) {
                    err("unsupported constant '" + n->get_field_string("VpiValue") + "'");
                    return {1, false};
                }
                if (cv.fill) return {1, false};
                return {cv.w, cv.sgn};
            }
            case OT::RefObj: {
                if (n->name() == "this" || n->name() == "super") return {64, false};
                Ref r = resolve_ref(n);
                if (r.sig) return {r.sig->w, r.sig->sgn};
                if (r.param) {
                    ConstVal cv = parse_const(r.param);
                    if (cv.ok) return {cv.w, cv.sgn};
                }
                if (r.arr) return {r.arr->ew, r.arr->esgn};
                err("unresolved reference '" + n->name() + "'");
                return {1, false};
            }
            case OT::HierPath: {
                if (string_member(n)) return {64,false};
                Resolved rp = resolve_path(n);
                if (rp.kind == RK::None) return {1, false};
                return rp.sw();
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                if (b.expr) if (auto m=fixed_member(n)) return {m->array->ew,m->array->esgn};
                if (auto* a = sequence_row(b.expr)) return {a->ew,a->esgn};
                if (b.arr) return {b.arr->ew, b.arr->esgn};
                if (b.sig && b.sig->vkind == 2) return {8, false};
                return {1, false};
            }
            case OT::PartSelect: {
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                if (!l.ok || !r.ok) {
                    err("non-constant part-select bounds");
                    return {1, false};
                }
                int64_t a = static_cast<int64_t>(l.v()), b = static_cast<int64_t>(r.v());
                // Only a lowered member access inherits the declared sign.
                // An explicit part-select of the same bits is unsigned.
                const bool member_signed = n->get_field_bool("VpiStructMember") && ts_signed(n);
                return {static_cast<uint32_t>(std::max(a, b) - std::min(a, b) + 1), member_signed};
            }
            case OT::IndexedPartSelect: {
                ConstVal w = parse_const(ref1(n, "Width_expr"));
                if (!w.ok) {
                    err("non-constant indexed part-select width");
                    return {1, false};
                }
                return {static_cast<uint32_t>(w.v()), false};
            }
            case OT::FuncCall: {
                if (checked_index(n)) return {64, true};
                if (n->name() == "new" || n->name() == "__copy_new__" || n->name() == "__new_array__" || n->name() == "__empty_queue__")
                    return {64, false};
                if (implicit_random(n)) return {32, true};
                Fn* f = resolve_fn(n);
                if (!f) return {1, false};
                return {f->rw, f->rsgn};
            }
            case OT::MethodFuncCall: {
                if (is_scope_draw(n)) return {32,true};
                if (auto* type=enum_receiver(n)) {
                    if (n->name()=="num") return {32,true};
                    if (n->name()=="name") return {64,false};
                    auto* base=unwrap_ts(ref1(type,"Base_typespec"));
                    return {static_cast<uint32_t>(ts_width(type)),base && base->get_field_bool("VpiSigned")};
                }
                Node* pfx = ref1(n, "Prefix");
                if (Fn* sf = resolve_scope_fn(n)) return {sf->rw, sf->rsgn};
                if (Cls* pc = infer_cls(pfx)) {
                    if (Fn* m = pc->find_method(n->name())) return {m->rw, m->rsgn};
                }
                // The reduction result has the element type, even when
                // its receiver is a selected row of a nested container.
                if (auto* rows=sequence_row(pfx); rows && !ref1(n,"With") &&
                    (n->name()=="sum" || n->name()=="pop_front" || n->name()=="pop_back"))
                    return {rows->ew,rows->esgn};
                if (Arr* a = resolve_arr_expr(pfx)) {
                    std::string m = n->name();
                    if (a->akind == 3 && (m == "first" || m == "last" || m == "next" || m == "prev"))
                        return {32, true}; // signed int status includes -1 for a truncated key
                    if (a->akind == 3 && m.starts_with("vfe.sparse.1.")) return {32, true};
                    if (a->akind == 2 && m == "size") return {32, true};
                    if (m == "pop_back" || m == "pop_front") return {a->ew, a->esgn};
                    if (m=="sum" || m=="product" || m=="and" || m=="or" || m=="xor") {
                        if (auto* projection=ref1(n,"With")) {
                            bind_iterators(n,projection,nullptr);
                            return self(projection);
                        }
                        return {a->ew, a->esgn};
                    }
                    return {32, false};
                }
                return {32, false};
            }
            case OT::SysFuncCall: {
                std::string nm = n->name();
                auto args = lst(n, "Tf_call_args");
                if ((nm == "$signed" || nm == "$unsigned") && args.size() == 1) {
                    SW a = self(args[0]);
                    return {a.w, nm == "$signed"};
                }
                if (nm == "$time" || nm == "$stime" || nm == "$realtime") return {64, false};
                if (nm == "$test$plusargs" || nm == "$value$plusargs") return {32, false};
                if (nm == "$rising_gclk" || nm == "$falling_gclk" || nm == "$changing_gclk" || nm == "$steady_gclk" || nm == "$stable_gclk" || nm == "$changed_gclk" || nm == "$rose_gclk" || nm == "$fell_gclk" || nm == "$inferred_disable") return {1, false};
                if (nm == "$past_gclk" && !args.empty()) { SW a = self(args[0]); return {a.w, false}; }
                if (nm == "$onehot" || nm == "$onehot0" || nm == "$isunknown" || nm == "$rose" || nm == "$fell" || nm == "$stable" || nm == "$changed") return {1, false};
                if (nm == "$countones" || nm == "$clog2" || nm == "$bits" || nm == "$cast") return {32, false};
                if (nm == "$random" || nm == "$rtoi") return {32, true};
                if (nm == "$urandom" || nm == "$urandom_range") return {32, false};
                if (nm == "$itor") return {64, true};
                if (nm == "$left" || nm == "$right" || nm == "$low" || nm == "$high" || nm == "$size" || nm == "$dimensions" || nm == "$unpacked_dimensions" || nm == "$increment") return {32, true};
                if (nm == "$sampled" && !args.empty()) return self(args[0]);
                if (nm == "$realtobits" || nm == "$bitstoreal" || nm == "$sformatf" || nm == "$psprintf" || nm == "$typename") return {64, false};
                if (nm == "$c" || nm == "$cpure") return {32, false};
                if (nm == "$isunbounded") return {1, false};
                if (nm.size() > 2 && nm[1] == 'c' && std::all_of(nm.begin() + 2, nm.end(), [](char ch) { return std::isdigit(static_cast<unsigned char>(ch)); }))
                    return {static_cast<uint32_t>(std::min(64, std::stoi(nm.substr(2)))), false};
                if (nm == "$fopen" || nm == "$fclose" || nm == "$fflush" || nm == "$feof" || nm == "$fgetc" || nm == "$ungetc" || nm == "$ftell" || nm == "$rewind" ||
                    nm == "$frewind" || nm == "$fseek" || nm == "$ferror" || nm == "$fgets" || nm == "$fscanf" || nm == "$sscanf" || nm == "$fread" || nm == "$system" ||
                    nm == "$timeunit" || nm == "$timeprecision" || nm == "$get_initial_random_seed") return {32, true};
                if (nm == "$bitstoshortreal") return {32, true};
                if (nm == "$shortrealtobits" || nm == "$countbits" ||
                    nm == "$dist_uniform" || nm == "$dist_normal" || nm == "$dist_poisson" || nm == "$dist_exponential" || nm == "$dist_chi_square" || nm == "$dist_t" || nm == "$dist_erlang") return {32, true};
                if (nm == "$ceil" || nm == "$floor" || nm == "$sqrt" || nm == "$ln" || nm == "$log10" || nm == "$exp" || nm == "$pow" ||
                    nm == "$sin" || nm == "$cos" || nm == "$tan" || nm == "$asin" || nm == "$acos" || nm == "$atan" || nm == "$atan2" ||
                    nm == "$sinh" || nm == "$cosh" || nm == "$tanh" || nm == "$asinh" || nm == "$acosh" || nm == "$atanh" || nm == "$hypot") return {64, true};
                if (nm == "$past" && !args.empty()) { SW a = self(args[0]); return {a.w, false}; }
                if (nm == "vfe.event.wait_order") return {1, false};
                if (nm == "vfe.process.self") return {64, false};
                if (nm == "vfe.stream.with_range") {
                    const uint64_t w = stream_item_w(n);
                    return {static_cast<uint32_t>(std::clamp<uint64_t>(w ? w : 64ULL, 1ULL, kMaxWidth)), false};
                }
                err("unsupported system function '" + nm + "'");
                return {1, false};
            }
            case OT::Operation:
                return self_op(n);
            default:
                err(std::string("unsupported expression node ") + std::string(n->class_name()));
                return {1, false};
        }
    }

    SW self_op(Node* n) {
        auto ops = lst(n, "Operands");
        int64_t t = n->get_field_int("VpiOpType");
        auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
        switch (t) {
            case V::VpiPlusOp:
            case V::VpiMinusOp:
            case V::VpiBitNegOp:
                return self(op(0));
            case V::VpiTriggeredOp:
            case V::VpiNotOp:
            case V::VpiUnaryAndOp:
            case V::VpiUnaryNandOp:
            case V::VpiUnaryOrOp:
            case V::VpiUnaryNorOp:
            case V::VpiUnaryXorOp:
            case V::VpiUnaryXNorOp:
            case V::VpiEqOp:
            case V::VpiNeqOp:
            case V::VpiCaseEqOp:
            case V::VpiCaseNeqOp:
            case V::VpiInsideOp:
            case V::VpiWildEqOp:
            case V::VpiWildNeqOp:
            case V::VpiGtOp:
            case V::VpiGeOp:
            case V::VpiLtOp:
            case V::VpiLeOp:
            case V::VpiLogAndOp:
            case V::VpiLogOrOp:
            case V::VpiImplyOp:
            case V::VpiIffOp:
                return {1, false};
            case V::VpiSubOp:
            case V::VpiDivOp:
            case V::VpiModOp:
            case V::VpiAddOp:
            case V::VpiMultOp:
            case V::VpiBitAndOp:
            case V::VpiBitOrOp:
            case V::VpiBitXorOp:
            case V::VpiBitXNorOp: {
                SW a = self(op(0)), b = self(op(1));
                return {std::max(a.w, b.w), a.s && b.s};
            }
            case V::VpiLShiftOp:
            case V::VpiRShiftOp:
            case V::VpiArithLShiftOp:
            case V::VpiArithRShiftOp:
                return self(op(0));
            case V::VpiAssignmentOp:
            case V::VpiPostIncOp:
            case V::VpiPostDecOp:
                return self(op(0));
            case V::VpiConditionOp: {
                SW a = self(op(1)), b = self(op(2));
                return {std::max(a.w, b.w), a.s && b.s};
            }
            case V::VpiStreamRLOp:
            case V::VpiStreamLROp:
                if (has_attr(n, "vfe.stream_unpacked.1")) {
                    uint64_t tot = 0;
                    bool any_dyn = false;
                    for (Node* o : ops) {
                        const uint64_t w = stream_item_w(o);
                        if (w == 0) any_dyn = true;
                        else tot += w;
                    }
                    if (tot == 0) return {any_dyn ? 64u : 1u, false};
                    return {static_cast<uint32_t>(std::min<uint64_t>(tot, kMaxWidth + 1)), false};
                }
                [[fallthrough]];
            case V::VpiConcatOp: {
                uint64_t tot = 0;
                for (Node* o : ops) tot += self_concat_w(o);
                return {tot == 0 ? 1u : static_cast<uint32_t>(std::min<uint64_t>(tot, kMaxWidth + 1)), false};
            }
            case V::VpiMultiConcatOp: {
                ConstVal c = parse_const(op(0));
                if (!c.ok) {
                    err("non-constant replication count");
                    return {1, false};
                }
                uint32_t bw = self_concat_w(op(1));
                uint64_t tot = c.v() * bw;
                return {tot == 0 ? 1u : static_cast<uint32_t>(std::min<uint64_t>(tot, kMaxWidth + 1)), false};
            }
            case V::VpiPowerOp: {
                if (is_real_expr(n)) return {64, true};
                SW a = self(op(0));
                return {a.w, a.s};
            }
            case V::VpiCastOp: {
                if (Node* ts = unwrap_ts(ref1(n, "Typespec")); ts && ts->object_type() == OT::ShortRealTypespec)
                    return {32, true};
                if (is_real_expr(n)) return {64, true};
                int64_t sz = n->get_field_int("VpiSize");
                SW a = self(op(0));
                // A size cast keeps operand signedness, while a typed
                // integral cast uses the declared destination sign.
                if (sz > 0) {
                    auto* type = unwrap_ts(ref1(n, "Typespec"));
                    if (type && type->object_type() == OT::EnumTypespec)
                        type = unwrap_ts(ref1(type, "Base_typespec"));
                    return {static_cast<uint32_t>(sz), type ? type->get_field_bool("VpiSigned") : a.s};
                }
                return {a.w, ts_signed(n)};
            }
            default:
                err("unsupported operator (VpiOpType=" + std::to_string(t) + ")");
                return {1, false};
        }
    }

    uint32_t self_concat_w(Node* o) {
        if (o && o->object_type() == OT::Constant) {
            ConstVal c = parse_const(o);
            if (c.ok && c.w == 0) return 0;
        }
        return self(o).w;
    }

    // ---------------- expression code ----------------
    static std::string and_mask(const std::string& c, uint32_t W) {
        if (W >= 64) return c;
        return "(" + c + " & " + lit(maskv(W)) + ")";
    }

    static std::string nz(const std::string& c, uint32_t w) { return w <= 64 ? "(" + c + " != 0)" : "(" + c + ").any()"; }

    static std::string to64(const std::string& c, uint32_t w) { return w <= 64 ? c : "(" + c + ").low64()"; }

    // Converts a value of type ty(w) into ty(W): zero- or sign-extending (sign iff S) or truncating.
    static std::string fit(const std::string& c, uint32_t w, bool S, uint32_t W) {
        if (w <= 64 && W <= 64) {
            if (w == W) return c;
            if (w > W) return and_mask(c, W);
            if (S) {
                std::string sx = "static_cast<uint64_t>(vsim_sext(" + c + ", " + std::to_string(w) + "))";
                return W >= 64 ? sx : "(" + sx + " & " + lit(maskv(W)) + ")";
            }
            return c;
        }
        if (w <= 64) return ty(W) + (S ? "::from_sext(" + c + ", " + std::to_string(w) + ")" : "::from_u64(" + c + ")");
        if (W <= 64) return and_mask("(" + c + ").low64()", W);
        if (w == W) return c;
        return "(" + c + ").resize<" + std::to_string(W) + ">(" + (S ? "true" : "false") + ")";
    }

    std::string rd_raw(Sig* s) {
        if (!s->local && cur_rw_) cur_rw_->reads.insert(s->id);
        return (cur_cls_ && !s->local) ? ("_g_top->" + s->cpp) : s->cpp;
    }

    std::string rd(Sig* s) {
        std::string nm = rd_raw(s);
        if (s->vkind == 2) return compat() ? ("vsim_rt::sv_str_to_u64(" + nm + ")") : "0ULL";
        if (s->vkind == 5) return "((" + nm + ").is_null() ? 0ULL : 1ULL)";
        if (s->w > 64) return nm;
        return "static_cast<uint64_t>(" + nm + ")";
    }

    static std::string real_store_expr(bool is_shortreal, const std::string& dbl_expr) {
        return is_shortreal
            ? ("static_cast<uint64_t>(vsim_rt::sv_shortreal_to_bits(" + dbl_expr + "))")
            : ("std::bit_cast<uint64_t>(static_cast<double>(" + dbl_expr + "))");
    }

    bool is_shortreal_expr(Node* n) {
        if (!n) return false;
        switch (n->object_type()) {
            case OT::ShortRealVar: return true;
            case OT::BitSelect: {
                const auto base = base_of(n);
                return base.arr && base.arr->elem_is_shortreal;
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                return r.sig && r.sig->is_shortreal;
            }
            case OT::HierPath: {
                const size_t nerr = res_.errors.size();
                Resolved rp = resolve_path(n);
                while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                if (rp.kind == RK::ClsField && rp.ca.field_sig && rp.ca.field_sig->is_shortreal) return true;
                if (rp.kind == RK::SigSlice && rp.sl.sig && rp.sl.sig->is_shortreal) return true;
                return false;
            }
            case OT::FuncCall:
            case OT::MethodFuncCall: {
                const size_t nerr = res_.errors.size();
                Fn* f = nullptr;
                if (n->object_type() == OT::MethodFuncCall) {
                    f = resolve_scope_fn(n);
                    if (!f) {
                        if (Cls* pc = infer_cls(ref1(n, "Prefix"))) f = pc->find_method(n->name());
                    }
                } else {
                    f = resolve_fn(n);
                }
                while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                return f && f->ret && f->ret->is_shortreal;
            }
            case OT::SysFuncCall:
                return n->name() == "$bitstoshortreal";
            case OT::Operation: {
                const int64_t t = n->get_field_int("VpiOpType");
                auto ops = lst(n, "Operands");
                if (t == V::VpiCastOp) {
                    Node* ts = unwrap_ts(ref1(n, "Typespec"));
                    return ts && ts->object_type() == OT::ShortRealTypespec;
                }
                if (t == V::VpiAssignmentOp || t == V::VpiPostIncOp || t == V::VpiPostDecOp ||
                    t == V::VpiPlusOp || t == V::VpiMinusOp)
                    return !ops.empty() && is_shortreal_expr(ops[0]);
                return false;
            }
            default:
                return false;
        }
    }

    bool is_event_expr(Node* n) {
        if (!n) return false;
        switch (n->object_type()) {
            case OT::NamedEvent:
                return true;
            case OT::BitSelect: {
                const auto b = base_of(n);
                return b.arr && b.arr->elem_is_event;
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig && r.sig->vkind == 5) return true;
                Node* ag = ref1(n, "Actual_group");
                return ag && ag->object_type() == OT::NamedEvent;
            }
            case OT::HierPath: {
                const size_t nerr = res_.errors.size();
                ClsAccess ca = resolve_cls_hier(n);
                bool ok = ca.ok && ca.field_sig && ca.field_sig->vkind == 5;
                if (!ok) {
                    Slice sl = resolve_hier(n);
                    ok = sl.ok && sl.sig && sl.sig->vkind == 5;
                }
                while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                return ok;
            }
            case OT::FuncCall:
            case OT::MethodFuncCall: {
                const size_t nerr = res_.errors.size();
                Fn* f = nullptr;
                if (n->object_type() == OT::MethodFuncCall) {
                    f = resolve_scope_fn(n);
                    if (!f) {
                        if (Cls* pc = infer_cls(ref1(n, "Prefix"))) f = pc->find_method(n->name());
                    }
                } else {
                    f = resolve_fn(n);
                }
                while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                return f && f->ret && f->ret->vkind == 5;
            }
            case OT::Operation: {
                auto ops = lst(n, "Operands");
                return n->get_field_int("VpiOpType") == V::VpiConditionOp && ops.size() == 3 &&
                       (is_event_expr(ops[1]) || is_event_expr(ops[2]));
            }
            default:
                return false;
        }
    }

    std::string gen_event_expr(Node* n) {
        if (!n || is_null_node(n)) return "vsim_rt::VEvent::null_event()";
        if (n->object_type() == OT::NamedEvent) {
            if (auto it = sig_by_node_.find(n); it != sig_by_node_.end()) return rd_raw(it->second);
            Ref r = lookup_name(n->name(), cur_scope_);
            if (r.sig && r.sig->vkind == 5) return rd_raw(r.sig);
            return "vsim_rt::VEvent::null_event()";
        }
        if (n->object_type() == OT::RefObj) {
            Ref r = resolve_ref(n);
            if (r.sig && r.sig->vkind == 5) return rd_raw(r.sig);
            if (Node* ag = ref1(n, "Actual_group")) {
                if (auto it = sig_by_node_.find(ag); it != sig_by_node_.end() && it->second->vkind == 5)
                    return rd_raw(it->second);
            }
            return "vsim_rt::VEvent::null_event()";
        }
        if (n->object_type() == OT::BitSelect) {
            Ref b = base_of(n);
            Node* idx = ref1(n, "VpiIndex");
            if (b.arr && b.arr->elem_is_event) {
                if (cur_rw_) cur_rw_->reads.insert(b.arr->id);
                if (b.arr->akind == 1 || b.arr->akind == 2)
                    return "vsim_seq_rd(" + acc_arr(b.arr) + ", " + array_key(b.arr, idx) + ")";
                if (b.arr->akind == 3)
                    return "vsim_map_rd(" + acc_arr(b.arr) + ", " + array_key(b.arr, idx) + ")";
                return "([&]() -> vsim_rt::VEvent { const int64_t _ix = (" + as_i64(idx) + ") - " +
                       std::to_string(b.arr->lo) + "; return (_ix >= 0 && _ix < " + std::to_string(b.arr->depth) +
                       ") ? " + acc_arr(b.arr) + "[static_cast<size_t>(_ix)] : vsim_rt::VEvent::null_event(); }())";
            }
        }
        if (n->object_type() == OT::HierPath) {
            ClsAccess ca = resolve_cls_hier(n);
            if (ca.ok && ca.field_sig && ca.field_sig->vkind == 5) return ca.expr;
            Slice sl = resolve_hier(n);
            if (sl.ok && sl.sig && sl.sig->vkind == 5) return rd_raw(sl.sig);
            return "vsim_rt::VEvent::null_event()";
        }
        if (n->object_type() == OT::FuncCall || n->object_type() == OT::MethodFuncCall)
            return gen_self(n, self(n));
        if (n->object_type() == OT::Operation && n->get_field_int("VpiOpType") == V::VpiConditionOp) {
            auto ops = lst(n, "Operands");
            if (ops.size() == 3) {
                SW sc = self(ops[0]);
                return "(" + nz(gen(ops[0], sc.w, false), sc.w) + " ? (" +
                       gen_event_expr(ops[1]) + ") : (" + gen_event_expr(ops[2]) + "))";
            }
        }
        return "vsim_rt::VEvent::null_event()";
    }

    uint64_t stream_item_w(Node* o) {
        if (!o) return 0;
        if (o->object_type() == OT::SysFuncCall && o->name() == "vfe.stream.with_range") {
            auto args = lst(o, "Tf_call_args");
            if (args.empty()) return 0;
            Arr* a = resolve_arr_expr(args[0]);
            if (!a || a->elem_is_str || a->elem_cls || !a->axes.empty()) return 0;
            const uint64_t ew = a->ew;
            if (args.size() == 2) return ew;
            if (args.size() >= 4) {
                ConstVal kc = parse_const(args[1]);
                ConstVal lc = parse_const(args[2]);
                ConstVal rc = parse_const(args[3]);
                if (kc.ok && kc.v() == 0 && lc.ok && rc.ok) {
                    const int64_t l = array_bound(lc), r = array_bound(rc);
                    const uint64_t cnt = static_cast<uint64_t>(std::max(l, r) - std::min(l, r)) + 1ULL;
                    return cnt * ew;
                }
                if (kc.ok && (kc.v() == 1 || kc.v() == 2) && rc.ok) {
                    const int64_t w = array_bound(rc);
                    return (w > 0 ? static_cast<uint64_t>(w) : 0ULL) * ew;
                }
            }
            return 0;
        }
        if (Arr* a = resolve_arr_expr(o)) {
            if (a->akind == 0 && a->axes.empty() && !a->elem_is_str && !a->elem_cls && a->depth > 0)
                return static_cast<uint64_t>(a->depth) * a->ew;
            return 0;
        }
        if (is_str_expr(o)) return 0;
        return self_concat_w(o);
    }

    // ---- real (IEEE 754 double) expressions, IEEE 1800 6.12 / 11.3.1 ----
    // Real values are carried as their 64-bit IEEE bit pattern (32-bit binary32 for shortreal); arithmetic on them goes through C++ double.
    bool is_real_expr(Node* n) {
        if (!n) return false;
        switch (n->object_type()) {
            case OT::BitSelect: {
                const auto base = base_of(n);
                return base.arr && base.arr->elem_is_real;
            }
            case OT::Constant: return n->get_field_int("VpiConstType") == V::VpiRealConst || n->get_field_string("VpiValue").rfind("REAL:", 0) == 0;
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig) return r.sig->vkind == 1;
                if (r.param) {
                    if (r.param->get_field_string("VpiValue").rfind("REAL:", 0) == 0) return true;
                    if (auto pr = param_rhs_.find(r.param); pr != param_rhs_.end() && pr->second)
                        return pr->second->get_field_string("VpiValue").rfind("REAL:", 0) == 0;
                }
                return false;
            }
            case OT::HierPath: {
                // `inst.HZ` (real parameter or real variable of another instance); probe without leaving errors
                const size_t nerr = res_.errors.size();
                Resolved rp = resolve_path(n);
                while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                if (rp.kind == RK::Param && rp.sl.param) {
                    if (rp.sl.param->get_field_string("VpiValue").rfind("REAL:", 0) == 0) return true;
                    if (auto pr = param_rhs_.find(rp.sl.param); pr != param_rhs_.end() && pr->second)
                        return pr->second->get_field_string("VpiValue").rfind("REAL:", 0) == 0;
                }
                // A direct class member carries the same binary64/binary32 storage
                // as a scalar variable. Relational operators compare its value.
                if (rp.kind == RK::ClsField && rp.ca.field_sig->vkind == 1) return true;
                if (rp.kind == RK::SigSlice && rp.sl.sig && rp.sl.sig->vkind == 1 &&
                    (rp.sl.w == 64 || rp.sl.sig->is_shortreal)) return true;
                return false;
            }
            case OT::FuncCall:
            case OT::MethodFuncCall: {
                // probe only: an unresolved call (e.g. built-in `randomize()`) must not leave an error behind
                const size_t nerr = res_.errors.size();
                Fn* f = nullptr;
                if (n->object_type() == OT::MethodFuncCall) {
                    f = resolve_scope_fn(n);
                    if (!f) {
                        if (Cls* pc = infer_cls(ref1(n, "Prefix"))) f = pc->find_method(n->name());
                    }
                } else {
                    f = resolve_fn(n);
                }
                while (res_.errors.size() > nerr) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
                return f && f->ret && f->ret->vkind == 1;
            }
            case OT::SysFuncCall: {
                const std::string nm = n->name();
                return nm == "$itor" || nm == "$bitstoreal" || nm == "$bitstoshortreal" || nm == "$realtime" || nm == "$ceil" || nm == "$floor" || nm == "$sqrt" ||
                       nm == "$ln" || nm == "$log10" || nm == "$exp" || nm == "$pow" || nm == "$sin" || nm == "$cos" || nm == "$tan" ||
                       nm == "$asin" || nm == "$acos" || nm == "$atan" || nm == "$atan2" || nm == "$hypot" || nm == "$sinh" ||
                       nm == "$cosh" || nm == "$tanh" || nm == "$asinh" || nm == "$acosh" || nm == "$atanh";
            }
            case OT::Operation: {
                const int64_t t = n->get_field_int("VpiOpType");
                auto ops = lst(n, "Operands");
                switch (t) {
                    case V::VpiPlusOp: case V::VpiMinusOp: case V::VpiAddOp: case V::VpiSubOp: case V::VpiMultOp:
                    case V::VpiDivOp: case V::VpiPowerOp:
                        for (Node* o : ops) if (is_real_expr(o)) return true;
                        return false;
                    case V::VpiConditionOp:
                        return ops.size() == 3 && (is_real_expr(ops[1]) || is_real_expr(ops[2]));
                    case V::VpiAssignmentOp: case V::VpiPostIncOp: case V::VpiPostDecOp:
                        return !ops.empty() && is_real_expr(ops[0]);
                    case V::VpiCastOp: {
                        Node* ts = unwrap_ts(ref1(n, "Typespec"));
                        return ts && (ts->object_type() == OT::RealTypespec || ts->object_type() == OT::ShortRealTypespec);
                    }
                    default: return false;
                }
            }
            default: return false;
        }
    }
    // `n` as a C++ double expression (integral operands convert by value, signed-aware).
    std::string gen_real(Node* n) {
        if (!n) return "0.0";
        if (is_real_expr(n)) {
            if (n->object_type() == OT::Operation) {
                const int64_t t = n->get_field_int("VpiOpType");
                auto ops = lst(n, "Operands");
                auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
                switch (t) {
                    case V::VpiPlusOp: return gen_real(op(0));
                    case V::VpiMinusOp: return "(-" + gen_real(op(0)) + ")";
                    case V::VpiAddOp: return "(" + gen_real(op(0)) + " + " + gen_real(op(1)) + ")";
                    case V::VpiSubOp: return "(" + gen_real(op(0)) + " - " + gen_real(op(1)) + ")";
                    case V::VpiMultOp: return "(" + gen_real(op(0)) + " * " + gen_real(op(1)) + ")";
                    case V::VpiDivOp: return "(" + gen_real(op(0)) + " / " + gen_real(op(1)) + ")";
                    case V::VpiPowerOp: return "std::pow(" + gen_real(op(0)) + ", " + gen_real(op(1)) + ")";
                    case V::VpiConditionOp: {
                        SW sc = self(op(0));
                        return "(" + nz(gen(op(0), sc.w, false), sc.w) + " ? " + gen_real(op(1)) + " : " + gen_real(op(2)) + ")";
                    }
                    case V::VpiCastOp: {
                        Node* ts = unwrap_ts(ref1(n, "Typespec"));
                        if (ts && ts->object_type() == OT::ShortRealTypespec)
                            return "static_cast<double>(static_cast<float>(" + gen_real(op(0)) + "))";
                        return gen_real(op(0)); // real'(x): convert x by value (its own signedness)
                    }
                    case V::VpiAssignmentOp:
                    case V::VpiPostIncOp:
                    case V::VpiPostDecOp: {
                        // real `r++` / `r = v` used as an expression: run the store, yield the old/new value
                        const bool post = (t == V::VpiPostIncOp || t == V::VpiPostDecOp);
                        std::string body;
                        IndexBinding binding(*this, op(0), body, 0);
                        if (post) body += "const double _old = " + gen_real(op(0)) + ";\n";
                        gen_assign(op(0), op(1), true, false, body, 0, cur_scope_, cur_scope_);
                        body += std::string("return ") + (post ? std::string("_old") : gen_real(op(0))) + ";\n";
                        return "([&]() -> double {\n" + body + "}())";
                    }
                    default: break;
                }
            }
            if (is_shortreal_expr(n))
                return "vsim_rt::sv_bits_to_shortreal(static_cast<uint32_t>(" + gen(n, 32, false) + "))";
            SW s = self(n);
            return "std::bit_cast<double>(static_cast<uint64_t>(" + gen(n, std::max<uint32_t>(s.w, 1), s.s) + "))";
        }
        SW s = self(n);
        const uint32_t w = std::max<uint32_t>(s.w, 1);
        std::string v = gen(n, w, s.s);
        if (w > 64) return "(" + v + ").to_double(" + (s.s ? "true" : "false") + ")";
        if (s.s) return "static_cast<double>(vsim_sext(static_cast<uint64_t>(" + v + "), " + std::to_string(std::min<uint32_t>(w, 64)) + "))";
        return "static_cast<double>(static_cast<uint64_t>(" + v + "))";
    }
    // Operators with a real operand (arithmetic yields real/shortreal bits; relational/equality/logical yield 0/1); empty if none.
    std::string gen_real_op(Node* n) {
        if (!n || n->object_type() != OT::Operation) return {};
        const int64_t t = n->get_field_int("VpiOpType");
        auto ops = lst(n, "Operands");
        bool any = false;
        for (Node* o : ops) any = any || is_real_expr(o);
        if (!any) return {};
        auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
        const char* cmp = nullptr;
        switch (t) {
            case V::VpiEqOp: case V::VpiCaseEqOp: cmp = "=="; break;
            case V::VpiNeqOp: case V::VpiCaseNeqOp: cmp = "!="; break;
            case V::VpiGtOp: cmp = ">"; break;
            case V::VpiGeOp: cmp = ">="; break;
            case V::VpiLtOp: cmp = "<"; break;
            case V::VpiLeOp: cmp = "<="; break;
            case V::VpiNotOp: return "static_cast<uint64_t>(" + gen_real(op(0)) + " == 0.0)";
            case V::VpiImplyOp: return "static_cast<uint64_t>(!(" + gen_real(op(0)) + " != 0.0) || (" + gen_real(op(1)) + " != 0.0))";
            case V::VpiIffOp: return "static_cast<uint64_t>((" + gen_real(op(0)) + " != 0.0) == (" + gen_real(op(1)) + " != 0.0))";
            case V::VpiLogAndOp: return "static_cast<uint64_t>((" + gen_real(op(0)) + " != 0.0) && (" + gen_real(op(1)) + " != 0.0))";
            case V::VpiLogOrOp: return "static_cast<uint64_t>((" + gen_real(op(0)) + " != 0.0) || (" + gen_real(op(1)) + " != 0.0))";
            default: break;
        }
        if (cmp) return "static_cast<uint64_t>(" + gen_real(op(0)) + " " + cmp + " " + gen_real(op(1)) + ")";
        if (t == V::VpiCastOp && !is_real_expr(n)) {
            // integral cast of a real operand rounds (IEEE 1800 6.24.1); then truncate/sign-extend to the cast width
            SW cw = self(n);
            std::string v = "vsim_rt::sv_real_to_u64(" + gen_real(op(0)) + ")";
            return cw.w < 64 ? and_mask(v, cw.w) : v;
        }
        if (is_real_expr(n)) return real_store_expr(is_shortreal_expr(n), gen_real(n));
        return {};
    }
    // `real'(x)` with an integral operand (gen_real_op only fires for real operands).
    std::string gen_real_cast(Node* n) {
        if (!n || n->object_type() != OT::Operation || n->get_field_int("VpiOpType") != V::VpiCastOp || !is_real_expr(n)) return {};
        return real_store_expr(is_shortreal_expr(n), gen_real(n));
    }

    bool is_str_expr(Node* n) {
        if (!n) return false;
        switch (n->object_type()) {
            case OT::Constant: {
                // A string parameter element remains a string in a conditional
                // lookup. Ordinary quoted literals can still be packed bits.
                Node* type = unwrap_ts(ref1(n, "Typespec"));
                return type && type->object_type() == OT::StringTypespec &&
                       n->get_field_string("VpiValue").starts_with("STRING:");
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                return r.sig && r.sig->vkind == 2;
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                if (auto* rows=sequence_row(b.expr)) return rows->elem_is_str;
                return b.arr && b.arr->axes.empty() && b.arr->elem_is_str;
            }
            case OT::HierPath: {
                if (string_member(n)) return true;
                ClsAccess ca = resolve_cls_hier(n);
                if (ca.ok && ca.field_sig && ca.field_sig->vkind == 2) return true;
                auto elems = lst(n, "Path_elems");
                if (elems.size() == 2 && elems[0]->object_type() == OT::RefObj && elems[1]->name() == "name") {
                    Ref r = resolve_ref(elems[0]);
                    if (r.sig && !r.sig->enum_vals.empty()) return true;
                }
                return false;
            }
            case OT::FuncCall: {
                if (implicit_random(n)) return n->name()=="get_randstate";
                Fn* f = resolve_fn(n);
                return f && f->ret_str;
            }
            case OT::SysFuncCall: {
                std::string nm = n->name();
                return nm == "$sformatf" || nm == "$psprintf" || nm == "$typename";
            }
            case OT::MethodFuncCall: {
                Node* pfx = ref1(n, "Prefix");
                std::string mn = n->name();
                if (mn=="name" && enum_receiver(n)) return true;
                if (Fn* sf = resolve_scope_fn(n)) return sf->ret_str;
                if (Cls* pc = infer_cls(pfx)) {
                    Fn* m = pc->find_method(mn);
                    if ((!m && mn == "get_randstate") || (m && m->ret_str)) return true;
                }
                if (pfx && pfx->object_type() == OT::RefObj) {
                    Ref r = resolve_ref(pfx);
                    if (r.sig && r.sig->vkind == 2 && (mn == "toupper" || mn == "tolower" || mn == "substr")) return true;
                    if (r.sig && !r.sig->enum_vals.empty() && mn == "name") return true;
                }
                return false;
            }
            case OT::Operation: {
                int64_t t = n->get_field_int("VpiOpType");
                auto ops = lst(n, "Operands");
                if (t == V::VpiCastOp) {
                    Node* type = unwrap_ts(ref1(n, "Typespec"));
                    return type && type->object_type() == OT::StringTypespec;
                }
                if (t == V::VpiConcatOp) {
                    for (Node* o : ops) if (is_str_expr(o)) return true;
                } else if (t == V::VpiMultiConcatOp && ops.size() >= 2) {
                    return is_str_expr(ops[1]);
                } else if (t == V::VpiConditionOp && ops.size() >= 3) {
                    return is_str_expr(ops[1]) || is_str_expr(ops[2]);
                }
                return false;
            }
            default:
                return false;
        }
    }

    // Both backends embed the literal first and expand SV escapes at runtime.
    static std::string clit(const std::string& sv) {
            std::string r;
            for (char c : sv) {
                if (c == '\\' || c == '"') { r += '\\'; r += c; }
                else if (c == '\n') r += "\\n";
                else if (c == '\t') r += "\\t";
                else if (c == '\r') r += "\\r";
                else if (c == '\0') r += "\\000"; // Do not consume a following digit.
                else r += c;
            }
            return r;
    }

    // %m denotes the definition's elaborated hierarchy, not the caller's
    // stack. Keep the immutable path with the format so deferred output and
    // concurrent model evaluations do not depend on global scope changes.
    std::string format_scope() const {
        std::string suffix;
        bool rooted = false;
        for (Node* p = cur_scope_; p; p = p->parent) {
            const auto type = p->object_type();
            if (type == OT::Design) break;
            if (type == OT::ModuleInst || type == OT::Package) rooted = true;
            else if (type != OT::Function && type != OT::Task && type != OT::ClassDefn && type != OT::GenScope) continue;
            auto name = tail_name(p->name());
            if (const auto sep = name.rfind("::"); sep != std::string::npos) name = name.substr(sep + 2);
            if (!name.empty()) suffix = "." + name + suffix;
        }
        if (!rooted && suffix.empty()) return "top." + top_def_name_;
        return (rooted ? "top" : "top.$unit") + suffix;
    }

    // An unprojected locator produces zero or one element. Compute it
    // before replacing any destination, including the receiver itself.
    // Formatting and assignment share value selection and signed order.
    std::string extremum_scan(Node* prefix, const Arr* a, bool minimum) {
        if (a->elem_is_real || a->elem_is_str || a->elem_cls || !a->axes.empty() || a->fixed_axes.size()>1) {
            unsupported(prefix, "extremum requires a flat integral collection");
            return {};
        }
        if (cur_rw_) cur_rw_->reads.insert(a->id);
        const std::string item = a->akind == 3 ? "_entry.second" : "_entry";
        const std::string left = minimum ? "_value" : "_best";
        const std::string right = minimum ? "_best" : "_value";
        const auto key = [&](const std::string& value) {
            return a->esgn ? "vsim_sext(" + value + ", " + std::to_string(a->ew) + ")" : value;
        };
        const auto less = a->ew > 64
            ? left + (a->esgn ? ".slt(" : ".ult(") + right + ")"
            : key(left) + " < " + key(right);
        return "bool _found = false; " + arr_elem_cpp_type(a) +
            " _best{}; for (const auto& _entry : " + arr_expr_cpp(prefix) +
            ") { const auto& _value = " + item + "; if (!_found || " + less +
            ") { _best = _value; _found = true; } } ";
    }

    // Use the actual result typespec. An index type or the width of a
    // scalar expression cannot distinguish byte from bit [7:0].
    std::string type_name_expr(Node* call) {
        auto args = lst(call, "Tf_call_args");
        Node* type = args.size() == 1 ? unwrap_ts(ref1(args[0], "Typespec")) : nullptr;
        std::string suffix;
        if (type && type->object_type() == OT::ArrayTypespec &&
            type->get_field_int("VpiArrayType") == V::VpiQueueArray && lst(type,"Ranges").empty()) {
            suffix = "$[$]";
            type = unwrap_ts(ref1(type, "Elem_typespec"));
        }
        std::string name;
        if (type) switch (type->object_type()) {
            case OT::ByteTypespec: name = "byte"; break;
            case OT::ShortIntTypespec: name = "shortint"; break;
            case OT::IntTypespec: name = "int"; break;
            case OT::LongIntTypespec: name = "longint"; break;
            case OT::IntegerTypespec: name = "integer"; break;
            case OT::StringTypespec: name = "string"; break;
            case OT::BitTypespec: case OT::LogicTypespec:
                name = type->object_type() == OT::BitTypespec ? "bit" : "logic";
                if (!lst(type, "Ranges").empty()) {
                    int32_t left, right;
                    std::vector<std::pair<int32_t, int32_t>> ranges;
                    if (!extract_range(type, left, right, &ranges) || ranges.size() != lst(type, "Ranges").size())
                        name.clear();
                    else for (const auto& [l, r] : ranges)
                        name += "[" + std::to_string(l) + ":" + std::to_string(r) + "]";
                }
                break;
            default: break;
        }
        if (name.empty()) unsupported(call, "unresolved $typename operand type");
        return "std::string(\"" + name + suffix + "\")";
    }

    // Materialize the numeric expression once. Member lookup must neither
    // repeat a map index side effect nor change the value for radix formats.
    std::string enum_value_format(const std::string& bits, SW sw,
                                  const std::vector<std::pair<uint64_t,std::string>>& labels) {
        std::string arg = "[&]() { auto _enum = vsim_rt::FmtArg::u64(" + bits + ", " +
            std::to_string(sw.w) + ", " + (sw.s ? "true" : "false") + "); switch (_enum.u) { ";
        for (const auto& [value,name] : labels)
            arg += "case " + lit(value & maskv(sw.w)) + ": _enum.enum_name = \"" + cstr(name) + "\"; break; ";
        return arg + "default: _enum.enum_name = \"\"; } return _enum; }()";
    }

    // A format argument can carry both its ordinary numeric value and an
    // assignment pattern. Use the declared enum and keep the numeric view
    // intact for %d, %x, etc. No reverse lookup across unrelated types.
    std::string enum_literal_format(Node* value) {
        auto* type=unwrap_ts(ref1(value,"Typespec"));
        if (!type || type->object_type()!=OT::EnumTypespec) return {};
        auto bits=parse_const(value);
        if (!bits.ok || bits.w>64) return {};
        for (auto* item:lst(type,"Enum_consts")) {
            auto entry=parse_const(item);
            if (!entry.ok || entry.w!=bits.w || entry.v()!=bits.v()) continue;
            return "[&]{ auto _arg=vsim_rt::FmtArg::u64("+lit(bits.v())+", "+std::to_string(bits.w)+
                (bits.sgn ? ", true" : ", false")+"); _arg.enum_name=\""+cstr(item->name())+"\"; return _arg; }()";
        }
        return {};
    }

    // Flattened records occupy one signal. Walk in declaration order, taking
    // the most significant member first. Only format a fully known layout.
    std::string enum_record_format(Sig* sig) {
        if (!sig || sig->w>64 || !sig->node) return {};
        auto* type=unwrap_ts(ref1(sig->node,"Typespec"));
        if (!type || type->object_type()!=OT::StructTypespec || type->get_field_bool("VpiPacked")) return {};
        auto bits=sig->w;
        std::string fields;
        for (auto* member:lst(type,"Members")) {
            auto* field=unwrap_ts(ref1(member,"Typespec"));
            if (!field || field->object_type()!=OT::EnumTypespec) return {};
            auto width=ts_width(field);
            if (width<1 || width>bits) return {};
            bits-=static_cast<uint32_t>(width);
            fields+="_arg.r+=\""+std::string(fields.empty() ? "" : ", ")+cstr(member->name())+
                ":\"+vsim_rt::pattern_hex(vsim_rt::FmtArg::u64((_arg.u>>"+std::to_string(bits)+")&"+
                lit(maskv(static_cast<uint32_t>(width)))+","+std::to_string(width)+",false)); ";
        }
        if (bits || fields.empty()) return {};
        return "[&]{ auto _arg=vsim_rt::FmtArg::u64("+rd(sig)+","+std::to_string(sig->w)+
            (sig->sgn ? ",true" : ",false")+"); _arg.r=\"'{\"; "+fields+"_arg.r+=\"}\"; return _arg; }()";
    }

    // %p visits the dynamic class first, then its bases. Generate a virtual
    // writer only for referenced families whose complete layout is known.
    // Keep the handle value for ordinary numeric conversions.
    std::unordered_set<Cls*> pattern_roots_;
    std::string integral_object_format(Node* value,Cls* cls) {
        if (cls->is_interface) return {};
        auto* root=cls;
        while (root->base) root=root->base;
        std::vector<Sig*> reads;
        for (const auto& candidate:classes_) {
            auto* family=candidate.get();
            while (family->base) family=family->base;
            if (family!=root) continue;
            if (!candidate->arr_fields.empty()) return {};
            for (auto* field:candidate->fields) {
                auto* type=unwrap_ts(ref1(field->node,"Typespec"));
                if (field->static_prop || field->vkind || !type) return {};
                switch (type->object_type()) {
                    case OT::EnumTypespec: case OT::BitTypespec: case OT::LogicTypespec:
                    case OT::ByteTypespec: case OT::ShortIntTypespec: case OT::LongIntTypespec:
                    case OT::IntegerTypespec: case OT::IntTypespec: break;
                    default: return {};
                }
                reads.push_back(field);
            }
        }
        if (cur_rw_) for (auto* f:reads) cur_rw_->reads.insert(f->id);
        pattern_roots_.insert(root);
        return "[&]{ const auto _obj="+gen_cls_expr(value,cls)+
            "; auto _arg=vsim_rt::FmtArg::u64(reinterpret_cast<uintptr_t>(_obj.get()),64,false); "
            "if (!_obj) { _arg.r=\"null\"; return _arg; } _arg.r=\"'{\"; "
            "_obj->__sv_pattern(_arg.r); _arg.r+=\"}\"; return _arg; }()";
    }

    std::string integral_pattern_writer(Cls* cls) {
        std::string code="    virtual void __sv_pattern(std::string& _out) const";
        if (cls->base) code+=" override";
        code+=" {\n";
        for (auto* field:cls->fields) {
            auto access="this->"+field->cpp;
            auto payload=field->w>64 ? "wide("+access+".w" : "u64("+access;
            code+="      if (_out.size()>2) _out+=\", \";\n";
            code+="      _out+=\""+cstr(field->sv_name)+
                ":\"+vsim_rt::pattern_hex(vsim_rt::FmtArg::"+payload+","+std::to_string(field->w)+",false));\n";
        }
        // Qualified dispatch also preserves shadowed base fields.
        if (cls->base) code+="      "+cls->base->cpp+"::__sv_pattern(_out);\n";
        return code+"    }\n";
    }

    std::string gen_fmt_list(std::span<Node* const> args, size_t first, std::string* pre_out = nullptr, const std::string& I = "") {
        std::string list;
        int k = 0;
        for (size_t i = first; i < args.size(); ++i) {
            Node* a = args[i];
            if (!list.empty()) list += ", ";
            if (a->object_type()==OT::Operation || a->object_type()==OT::BitSelect) {
                auto* domain=unwrap_ts(ref1(a,"Typespec"));
                if (domain && domain->object_type()==OT::EnumTypespec && ts_width(domain)<=64) {
                    auto sw=self(a);
                    if (sw.w!=ts_width(domain)) unsupported(a,"inconsistent enum format width");
                    std::vector<std::pair<uint64_t,std::string>> labels;
                    for (auto* member:lst(domain,"Enum_consts")) {
                        auto value=parse_const(member);
                        if (!value.ok) unsupported(member,"unresolved enum format label");
                        else labels.emplace_back(value.v(),member->name());
                    }
                    list+=enum_value_format(gen(a,sw.w,sw.s),sw,labels);
                    continue;
                }
            }
            if (a->object_type() == OT::Constant) {
                if (auto literal=enum_literal_format(a); !literal.empty()) {
                    list+=literal;
                    continue;
                }
                std::string v = a->get_field_string("VpiValue");
                if (v.rfind("STRING:", 0) == 0) {
                    if (i != first) {
                        // Quoted data has a packed extent. A typed parameter
                        // retains dynamic string semantics after folding.
                        if (is_str_expr(a))
                            list += "vsim_rt::FmtArg::string_value(" + gen_str_expr(a) + ")";
                        else
                            list += "vsim_rt::FmtArg::literal(\"" + clit(v.substr(7)) + "\")";
                        continue;
                    }
                    list += "vsim_rt::FmtArg::str(\"" + clit(v.substr(7)) + "\"";
                    if (i == first && v.find('%') != std::string::npos && v.find_first_of("mM") != std::string::npos)
                        list += ", \"" + cstr(format_scope()) + "\"";
                    list += ")";
                    continue;
                }
            }
            if (a->object_type() == OT::MethodFuncCall && (a->name()=="min" || a->name()=="max") &&
                !ref1(a, "With") && lst(a,"Tf_call_args").empty()) {
                Node* source = ref1(a, "Prefix");
                if (Arr* array = resolve_arr_expr(source)) {
                    const auto value = array->ew > 64 ? "wide(_best.w, " : "u64(_best, ";
                    list += "vsim_rt::FmtArg::raw_str([&]() { " + extremum_scan(source, array, a->name()=="min") +
                        "if (!_found) return std::string(\"'{}\"); return \"'{\" + vsim_rt::pattern_hex(vsim_rt::FmtArg::" +
                        value + std::to_string(array->ew) + ", false)) + \"}\"; }())";
                    continue;
                }
            }
            if (auto* outer = sequence_row(a)) {
                list += "vsim_rt::FmtArg::raw_str([&]() { auto* _row="+bind_row(outer,a).pointer(false)+
                        "; return _row ? vsim_rt::sequence_pattern(*_row,"+std::to_string(outer->ew)+
                        ") : std::string(\"'{}\"); }())";
                continue;
            }
            auto* slice = queue_slice(a);
            if (slice || a->object_type() == OT::RefObj || a->object_type() == OT::HierPath) {
                // Keep the receiver attached when formatting a whole class
                // array. A bare field name cannot identify the instance.
                Ref ar;
                std::string array_access;
                if (slice) {
                    ar.arr = slice;
                    array_access = read_slice(a, slice);
                } else if (a->object_type() == OT::RefObj) {
                    ar = resolve_ref(a);
                    if (ar.arr) array_access = acc_arr(ar.arr);
                } else {
                    const auto member = resolve_cls_hier(a);
                    if (member.ok && member.field_arr) {
                        ar.arr = member.field_arr;
                        array_access = member.expr;
                    }
                }
                // Preserve the numeric value for radix conversions. Only
                // string and pattern formats request the member name.
                if (auto record=enum_record_format(ar.sig); !record.empty()) {
                    list+=record;
                    continue;
                }
                if (ar.sig && ar.sig->w <= 64 && !ar.sig->enum_vals.empty()) {
                    list += enum_value_format(rd(ar.sig),{ar.sig->w,ar.sig->sgn},ar.sig->enum_vals);
                    continue;
                }
                if (ar.arr && ar.arr->akind == 3) {
                    // Keep the two types independent. A string key says nothing
                    // about the value and must not trigger scalar lowering.
                    const Arr* map = ar.arr;
                    if (map->key_cls || map->elem_cls) {
                        unsupported(a, "associative pattern with class handles");
                        return {};
                    }
                    const auto width = std::to_string(map->ew);
                    const std::string value = !map->axes.empty()
                        ? "vsim_rt::sequence_pattern(_e.second, " + width + ")"
                        : map->elem_is_str
                        ? "vsim_rt::pattern_string(_e.second)"
                        : map->ew > 64
                            ? "vsim_rt::pattern_hex(vsim_rt::FmtArg::wide(_e.second.w, " + width + ", false))"
                            : "vsim_rt::pattern_hex(vsim_rt::FmtArg::u64(_e.second, " + width + ", false))";
                    const std::string key = map->assoc_str_key
                        ? "vsim_rt::pattern_string(_e.first)"
                        : map->wildcard_key && compat()
                            ? "vsim_rt::pattern_string(vsim_rt::sv_u64_to_str(static_cast<uint64_t>(_e.first)))"
                        : map->key_width > 64
                            ? "vsim_rt::pattern_hex(vsim_rt::FmtArg::wide(_e.first.w, " + std::to_string(map->key_width) + ", false))"
                            : "vsim_rt::pattern_hex(vsim_rt::FmtArg::u64(static_cast<uint64_t>(_e.first), " +
                              std::to_string(map->key_width ? map->key_width : 64) + ", false))";
                    list += "vsim_rt::FmtArg::raw_str([&]() { std::string _s = \"'{\"; bool _f = true; for (const auto& _e : " + array_access +
                            ") { if (!_f) _s += \", \"; _f = false; _s += " + key + " + \":\" + " + value + "; } return _s + \"}\"; }())";
                    continue;
                }
                if (ar.arr && !ar.arr->axes.empty()) {
                    if (cur_rw_) cur_rw_->reads.insert(ar.arr->id);
                    list += "vsim_rt::FmtArg::raw_str(vsim_rt::sequence_pattern(" + array_access +
                            ", " + std::to_string(ar.arr->ew) + "))";
                    continue;
                }
                if (ar.arr && ar.arr->akind<=2 && ar.arr->elem_is_str) {
                    if (cur_rw_) cur_rw_->reads.insert(ar.arr->id);
                    list += "vsim_rt::FmtArg::raw_str([&]() { std::string _s = \"'{\"; bool _f = true; for (const auto& _e : " + array_access +
                            ") { if (!_f) _s += \", \"; _f = false; _s += vsim_rt::pattern_string(_e); } return _s + \"}\"; }())";
                    continue;
                }
                if (ar.arr && ar.arr->akind <= 2 && !ar.arr->elem_is_str) {
                    const std::string el = ar.arr->ew > 64
                        ? "vsim_rt::fmt_digits(vsim_rt::FmtArg::wide(_e.w, " + std::to_string(ar.arr->ew) + ", false), 'h', true, 0)"
                        : "vsim_rt::fmt_digits(vsim_rt::FmtArg::u64(static_cast<uint64_t>(_e), " + std::to_string(ar.arr->ew) + ", false), 'h', true, 0)";
                    list += "vsim_rt::FmtArg::raw_str([&]() { std::string _s = \"'{\"; bool _f = true; for (const auto& _e : " + array_access +
                            ") { if (!_f) _s += \", \"; _f = false; _s += \"'h\" + " + el + "; } return _s + \"}\"; }())";
                    continue;
                }
            }
            if (is_str_expr(a)) {
                list += "vsim_rt::FmtArg::string_value(" + gen_str_expr(a) + ")";
                continue;
            }
            if (i == first && a->object_type() == OT::Operation && a->get_field_int("VpiOpType") == V::VpiConcatOp) {
                // A concatenation whose pieces are string literals / strings is a (format) string.
                bool all_str = true;
                for (Node* o : lst(a, "Operands"))
                    if (!(o->object_type() == OT::Constant && o->get_field_string("VpiValue").rfind("STRING:", 0) == 0) && !is_str_expr(o)) all_str = false;
                if (all_str) { list += "vsim_rt::FmtArg::raw_str(" + gen_str_expr(a) + ")"; continue; }
            }
            if (Cls* ac = infer_cls(a)) {
                if (auto pattern=integral_object_format(a,ac); !pattern.empty()) {
                    list+=pattern;
                    continue;
                }
                if (auto record=string_record_object(a,ac); !record.empty()) {
                    list+=record;
                    continue;
                }
                // Remaining handles still use the legacy numeric presentation.
                list += "vsim_rt::FmtArg::u64(static_cast<uint64_t>(reinterpret_cast<uintptr_t>((" + gen_cls_expr(a, ac) + ").get())), 64, false)";
                continue;
            }
            if (is_real_expr(a)) {
                list += "vsim_rt::FmtArg::real_bits(std::bit_cast<uint64_t>(static_cast<double>(" + gen_real(a) + ")))";
                continue;
            }
            SW sw = self(a);
            const uint32_t W = std::max<uint32_t>(sw.w, 1);
            std::string e = gen(a, W, sw.s);
            const std::string sg = sw.s ? "true" : "false";
            if (W > 64 && pre_out) {
                const std::string t = "_pa" + std::to_string(k++);
                *pre_out += I + "  const auto " + t + " = " + e + ";\n";
                list += "vsim_rt::FmtArg::wide(" + t + ".w, " + std::to_string(W) + ", " + sg + ")";
            } else if (W > 64) {
                list += "vsim_rt::FmtArg::wide_own((" + e + ").w, " + std::to_string(W) + ", " + sg + ")";
            } else {
                list += "vsim_rt::FmtArg::u64(static_cast<uint64_t>(" + e + "), " + std::to_string(W) + ", " + sg + ")";
            }
            if (compat() && a->object_type() != OT::Constant) list += ".live_number()";
        }
        return list;
    }

    std::string gen_str_expr(Node* n) {
        if (!n) return "std::string()";
        if (n->object_type() == OT::Constant) {
            std::string v = n->get_field_string("VpiValue");
            if (v.rfind("STRING:", 0) == 0) {
                std::string esc;
                for (char ch : v.substr(7)) {
                    if (ch == '\\' || ch == '"') { esc += '\\'; esc += ch; }
                    else if (ch == '\n') esc += "\\n";
                    else if (ch == '\t') esc += "\\t";
                    else if (ch == '\r') esc += "\\r";
                    else esc += ch;
                }
                return "vsim_rt::fmt_unescape(\"" + esc + "\")";
            }
        }
        if (n->object_type() == OT::RefObj) {
            Ref r = resolve_ref(n);
            if (r.sig && r.sig->vkind == 2) return rd_raw(r.sig);
        }
        if (n->object_type() == OT::BitSelect) {
            Ref b = base_of(n);
            Node* idx = ref1(n, "VpiIndex");
            if (auto* rows=sequence_row(b.expr); rows && rows->elem_is_str) {
                const auto access=bind_row(rows,b.expr);
                return "vsim_seq_rd(vsim_seq_rd("+access.storage+", "+access.index+"), "+row_offset(rows,idx)+")";
            }
            if (b.arr && b.arr->axes.empty() && b.arr->elem_is_str) {
                std::string k = array_key(b.arr, idx);
                if (b.arr->akind == 1 || b.arr->akind == 2) return "vsim_seq_rd(" + acc_arr(b.arr) + ", " + k + ")";
                if (b.arr->akind == 3) return "vsim_map_rd(" + acc_arr(b.arr) + ", " + k + ")";
                return "vsim_ard_w(" + acc_arr(b.arr) + ", " + as_i64(idx) + ", " + std::to_string(b.arr->lo) + ")";
            }
        }
        if (n->object_type() == OT::HierPath) {
            if (auto member=string_member(n)) return read_string_member(*member);
            ClsAccess ca = resolve_cls_hier(n);
            if (ca.ok && ca.field_sig && ca.field_sig->vkind == 2) return ca.expr;
            auto elems = lst(n, "Path_elems");
            if (elems.size() == 2 && elems[0]->object_type() == OT::RefObj && elems[1]->name() == "name") {
                Ref r = resolve_ref(elems[0]);
                if (r.sig && !r.sig->enum_vals.empty()) {
                    std::string out = "[&]() -> std::string { switch (" + rd(r.sig) + ") { ";
                    for (const auto& [val, nm] : r.sig->enum_vals) out += "case " + lit(val) + ": return \"" + cstr(nm) + "\"; ";
                    out += "default: return {}; } }()";
                    return out;
                }
            }
        }
        if (n->object_type() == OT::SysFuncCall && n->name() == "$typename") return type_name_expr(n);
        if (n->object_type() == OT::SysFuncCall && compat()) {
            std::string fnm = n->name();
            if (fnm == "$sformatf" || fnm == "$psprintf") {
                auto args = lst(n, "Tf_call_args");
                const std::string ctx_t = cur_cls_ ? "(Verilated::defaultContextp() ? Verilated::defaultContextp()->time() : 0ULL)" : "(_ctx ? _ctx->time() : 0ULL)";
                return "vsim_rt::sv_format_str({" + gen_fmt_list(args, 0) + "}, " + ctx_t + ")";
            }
        }
        if (n->object_type() == OT::MethodFuncCall) {
            Node* pfx = ref1(n, "Prefix");
            std::string mn = n->name();
            if (mn=="name") if (auto* type=enum_receiver(n)) return enum_call(n,type);
            auto args = lst(n, "Tf_call_args");
            if (Cls* pc = infer_cls(pfx)) {
                Fn* m = pc->find_method(mn);
                if ((!m && mn == "get_randstate") || (m && m->ret_str)) return gen_method_call_expr(n);
            }
            if (pfx && pfx->object_type() == OT::RefObj) {
                Ref r = resolve_ref(pfx);
                if (r.sig && r.sig->vkind == 2) {
                    std::string sr = rd_raw(r.sig);
                    if (mn == "toupper") return "vsim_rt::sv_str_toupper_s(" + sr + ")";
                    if (mn == "tolower") return "vsim_rt::sv_str_tolower_s(" + sr + ")";
                    if (mn == "substr" && args.size() >= 2) return "vsim_rt::sv_str_substr_s(" + sr + ", " + as_i64(args[0]) + ", " + as_i64(args[1]) + ")";
                }
                if (r.sig && !r.sig->enum_vals.empty() && mn == "name") {
                    std::string out = "[&]() -> std::string { switch (" + rd(r.sig) + ") { ";
                    for (const auto& [val, nm] : r.sig->enum_vals) out += "case " + lit(val) + ": return \"" + cstr(nm) + "\"; ";
                    out += "default: return {}; } }()";
                    return out;
                }
            }
        }
        if (n->object_type() == OT::FuncCall && cur_cls_ && n->name() == "get_randstate" &&
            !ref1(n, "Function") && !cur_cls_->find_method(n->name()))
            return random_call(n, cur_cls_, "this->");
        // Hierarchical functions use MethodFuncCall too. Preserve the
        // string result instead of packing it into a single 64-bit word.
        if (n->object_type() == OT::FuncCall ||
            (n->object_type() == OT::MethodFuncCall && resolve_scope_fn(n))) {
            Fn* f = resolve_fn(n);
            if (f && f->ret_str) {
                bool prev = str_ret_raw_;
                str_ret_raw_ = true;
                std::string r = gen_self(n, {64, false});
                str_ret_raw_ = prev;
                return r;
            }
        }
        if (n->object_type() == OT::Operation) {
            int64_t t = n->get_field_int("VpiOpType");
            auto ops = lst(n, "Operands");
            if (t == V::VpiCastOp && ops.size() == 1 && is_str_expr(n)) {
                // Convert the operand at its own packed width. Widening it
                // to a string slot first would insert sign bytes or lose
                // high words. Capture wide operands once, most significant
                // byte first, using the same zero-byte policy as scalars.
                Node* src = ops.front();
                if (is_str_expr(src)) return gen_str_expr(src);
                const auto width = self(src).w;
                const auto packed = gen(src, width, false);
                if (width <= 64)
                    return "vsim_rt::sv_u64_to_str(" + to64(packed, width) + " & " + lit(maskv(width)) + ")";
                return "([&](){ const auto _packed = " + packed +
                    "; std::string _s; for (unsigned _i = decltype(_packed)::Words; _i-- > 0;)"
                    " _s += vsim_rt::sv_u64_to_str(_packed.w[_i]); return _s; }())";
            }
            if (t == V::VpiConcatOp && !ops.empty()) {
                std::string out = "(";
                for (size_t i = 0; i < ops.size(); ++i) {
                    if (i) out += " + ";
                    out += gen_str_expr(ops[i]);
                }
                return out + ")";
            }
            if (t == V::VpiMultiConcatOp && ops.size() >= 2) {
                SW cs = self(ops[0]);
                return "vsim_rt::sv_str_rep_s(" + gen_str_expr(ops[1]) + ", " + to64(gen(ops[0], std::max<uint32_t>(cs.w, 1), false), std::max<uint32_t>(cs.w, 1)) + ")";
            }
            if (t == V::VpiConditionOp && ops.size() >= 3) {
                SW sc = self(ops[0]);
                return "(" + nz(gen(ops[0], sc.w, false), sc.w) + " ? " + gen_str_expr(ops[1]) + " : " + gen_str_expr(ops[2]) + ")";
            }
        }
        SW sw = self(n);
        uint32_t W = std::max<uint32_t>(sw.w, 1);
        return "vsim_rt::sv_u64_to_str(" + to64(gen(n, W, false), W) + ")";
    }

    static bool checked_index(Node* n) {
        return n && n->object_type() == OT::FuncCall && n->name() == "$vfe$checked_index" &&
               !ref1(n, "Function");
    }

    // The frontend supplies (selector, low, length) triples in declaration
    // order. Evaluate each selector once even if an earlier one is invalid.
    // Unsigned differences avoid overflow at negative lower bounds.
    template<class EmitAxis>
    std::string flat_index(Node* n, bool four, EmitAxis emit_axis) {
        auto args = lst(n, "Tf_call_args");
        const std::string invalid = four ? "vsim_rt::Idx{0,true}" : "int64_t{-1}";
        if (args.size() < 6 || args.size() % 3 != 0) {
            unsupported(n, "malformed multidimensional index");
            return invalid;
        }
        std::string code = "([&]{ uint64_t _flat = 0; bool _valid = true; ";
        uint64_t depth = 1, folded = 0;
        bool literal = true, in_range = true;
        for (size_t i = 0; i < args.size(); i += 3) {
            Node* selector = args[i];
            ConstVal low = parse_const(args[i + 1]), len = parse_const(args[i + 2]);
            if (!low.ok || !len.ok || !len.v() || len.v() > INT64_MAX / depth) {
                unsupported(n, "invalid multidimensional index domain");
                return invalid;
            }
            depth *= len.v();
            SW sw = self(selector);
            if (!four && sw.w > 64) {
                unsupported(selector, "wide multidimensional index");
                return invalid;
            }
            // A literal coordinate can be checked once at generation time.
            // Apply unary minus in the operand width before sign extension.
            // Leave X/Z to the selected mode and preserve all dynamic effects.
            Node* atom = selector;
            const bool negate = atom && atom->object_type() == OT::Operation &&
                                atom->get_field_int("VpiOpType") == V::VpiMinusOp &&
                                lst(atom, "Operands").size() == 1;
            if (negate) atom = lst(atom, "Operands").front();
            if (atom && atom->object_type() == OT::Constant && sw.w && sw.w <= 64) {
                const auto cv = parse_const(atom);
                if (cv.ok && !cv.fill && cv.w == sw.w &&
                    std::all_of(cv.b4.begin(), cv.b4.end(), [](uint64_t word) { return !word; })) {
                    uint64_t bits = (negate ? 0ULL - cv.v() : cv.v()) & maskv(sw.w);
                    if (sw.s && (bits >> (sw.w - 1))) bits |= ~maskv(sw.w);
                    const uint64_t pos = bits - low.v();
                    if (pos >= len.v() || (!sw.s && bits > INT64_MAX)) {
                        in_range = false;
                        code += "_valid = false; ";
                    } else {
                        folded = folded * len.v() + pos;
                        code += "_flat = _flat * " + lit(len.v()) + " + " + lit(pos) + "; ";
                    }
                    continue;
                }
            }
            literal = false;
            code += "{ const auto _axis = " + emit_axis(selector) + "; ";
            if (four) code += "_valid &= !_axis.x; ";
            if (!sw.s && sw.w >= 64) code += four ? "_valid &= _axis.v >= 0; " : "_valid &= _axis >= 0; ";
            code += "const uint64_t _pos = static_cast<uint64_t>(" +
                    std::string(four ? "_axis.v" : "_axis") + ") - " + lit(low.v()) + "; ";
            code += "_valid &= _pos < " + lit(len.v()) + "; _flat = _flat * " + lit(len.v()) + " + _pos; } ";
        }
        if (literal) {
            if (!in_range) return invalid;
            const auto index = std::to_string(folded) + "LL";
            return four ? "vsim_rt::lv_idx_const(" + index + ")" : index;
        }
        const std::string value = four ? "vsim_rt::lv_idx_const(static_cast<int64_t>(_flat))"
                                       : "static_cast<int64_t>(_flat)";
        return code + "return _valid ? " + value + " : " + invalid + "; }())";
    }

    // A lowered update shares one LHS node between the implicit read and
    // write. Keep its evaluated coordinate alive through expression result
    // generation too. Distinct syntax nodes must still execute independently.
    std::unordered_map<Node*, std::string> bound_indices_;
    struct IndexBinding {
        Gen& g;
        Node* key = nullptr;
        IndexBinding(Gen& gen, Node* lhs, std::string& out, int indent) : g(gen) {
            if (!lhs || lhs->object_type() != OT::BitSelect) return;
            Node* index = ref1(lhs, "VpiIndex");
            if (!index || index->object_type() == OT::Constant || g.bound_indices_.contains(index)) return;
            Ref base = g.base_of(lhs);
            if (!base.arr && !base.sig) return;
            const auto value = base.arr ? g.array_key(base.arr, index) : g.as_i64(index);
            const auto name = g.tmp();
            out += ind_s(indent) + "const auto " + name + " = " + value + ";\n";
            g.bound_indices_.emplace(index, name);
            key = index;
        }
        IndexBinding(const IndexBinding&) = delete;
        ~IndexBinding() { if (key) g.bound_indices_.erase(key); }
    };

    std::string as_i64(Node* n) {
        if (auto it = bound_indices_.find(n); it != bound_indices_.end()) return it->second;
        if (checked_index(n)) return flat_index(n, false, [&](Node* axis) { return as_i64(axis); });
        SW s = self(n);
        std::string c = gen(n, s.w, s.s);
        if (s.w > 64) return "static_cast<int64_t>((" + c + ").low64())";
        if (s.s) return "vsim_sext(" + c + ", " + std::to_string(s.w) + ")";
        return "static_cast<int64_t>(" + c + ")";
    }

    // `inst.fn(...)` / `ifc[i].task(...)` / `a.b.fn(...)`: a MethodFuncCall/MethodTaskCall whose prefix names a module,
    // interface or generate scope; returns the Fn registered in that scope (Phase 1d hierarchical calls).
    Fn* resolve_scope_fn(Node* call) {
        // A hierarchical user function must not swallow a constrained call.
        if (is_scope_draw(call) || (call->name() == "randomize" && ref1(call, "With"))) return nullptr;
        Node* pfx = ref1(call, "Prefix");
        if (!pfx) return nullptr;
        std::vector<std::string> names;
        // one path element: `name`, or `name[const]` for an instance/interface/generate array element
        auto elem_name = [&](Node* e) -> std::string {
            if (!e || (e->object_type() != OT::RefObj && e->object_type() != OT::BitSelect)) return {};
            if (e->object_type() == OT::BitSelect && (!ref1(e, "VpiIndex") || ref1(e, "VpiIndex")->object_type() != OT::Constant)) return {};
            return scope_elem_name(e);
        };
        if (pfx->object_type() == OT::RefObj || pfx->object_type() == OT::BitSelect) names.push_back(elem_name(pfx));
        else if (pfx->object_type() == OT::HierPath) { for (Node* e : path_elems(pfx)) names.push_back(elem_name(e)); }
        else return nullptr;
        for (const auto& nm : names) if (nm.empty()) return nullptr;
        if (names.empty() || names[0].empty()) return nullptr;
        // a variable/class handle prefix is not a scope
        if (pfx->object_type() == OT::RefObj) { Ref r = resolve_ref(pfx); if (r.found()) return nullptr; }
        auto walk = [&](Node* sc, size_t i) -> Fn* {
            for (; sc && i < names.size(); ++i) {
                auto cit = child_scopes_.find(sc);
                if (cit == child_scopes_.end()) return nullptr;
                auto jt = cit->second.find(names[i]);
                if (jt == cit->second.end()) return nullptr;
                sc = jt->second;
            }
            if (!sc) return nullptr;
            auto nit = scope_names_.find(sc);
            if (nit == scope_names_.end()) return nullptr;
            auto kt = nit->second.find(call->name());
            return kt != nit->second.end() ? kt->second.fn : nullptr;
        };
        for (Node* p = cur_scope_; p; p = p->parent)
            if (Fn* f = walk(p, 0)) return f;
        if (top_node_) {
            if (Fn* f = walk(top_node_, 0)) return f;
            if (names[0] == tail_name(top_node_->name()))
                if (Fn* f = walk(top_node_, 1)) return f;
        }
        return nullptr;
    }

    // Bind immutable input handles at the call site. Each distinct tuple
    // gets its own body and read/write set, reused in both emission passes.
    // The actual member remains the instance's original storage slot.
    Fn* bind_interface_inputs(Fn* fn, Node* call) {
        if (!fn->interface_inputs) return fn;
        auto args = lst(call, "Tf_call_args");
        auto reject = [&](const std::string& why) -> Fn* {
            unsupported(call, "virtual interface input " + why);
            return nullptr;
        };
        if (opts_.four_state || fn->owner_cls || fn->ret_cls || fn->ret_akind ||
            args.size() != fn->params.size()) return reject("requires a plain two-state subroutine and full argument list");
        std::unordered_map<Sig*, Node*> bindings;
        for (size_t i = 0; i < args.size(); ++i) {
            if (fn->param_dirs[i] != 1) return reject("requires input-only formals");
            auto* formal = fn->params[i];
            auto* ts = unwrap_ts(ref1(formal->node, "Typespec"));
            if (!ts || ts->object_type() != OT::InterfaceTypespec) continue;
            auto* arg = args[i];
            if (!arg || (arg->object_type() != OT::RefObj && arg->object_type() != OT::BitSelect))
                return reject("requires a concrete instance");
            if (arg->object_type() == OT::BitSelect) {
                auto* index = ref1(arg, "VpiIndex");
                if (!index || index->object_type() != OT::Constant || !parse_const(index).ok)
                    return reject("requires a constant index");
            }
            const auto name = scope_elem_name(arg);
            Node* target = nullptr;
            for (Node* scope = cur_scope_; scope; scope = scope->parent) {
                auto it = child_scopes_.find(scope);
                if (it != child_scopes_.end() && it->second.contains(name)) {
                    target = it->second.at(name);
                    break;
                }
                if (scope->object_type() == OT::ModuleInst) break;
            }
            if (ts->get_field_bool("VpiIsModPort") || ts->def_name().empty())
                return reject("requires an unrestricted nonparameterized definition");
            if (!target || target->def_name() != ts->def_name())
                return reject(name + " expected " + ts->name());
            bindings.emplace(formal, target);
        }
        auto& variants = interface_variants_[fn];
        for (auto* prior : variants)
            if (prior->bindings == bindings) return prior;
        auto variant = std::make_unique<Fn>(*fn);
        variant->bindings = std::move(bindings);
        variant->cpp += "_vif" + std::to_string(variants.size());
        variants.push_back(variant.get());
        fns_.push_back(std::move(variant));
        return variants.back();
    }

    // Implicit random built-ins have no user declaration. Class, real
    // and string probes must make the same shadowing decision as emission.
    bool implicit_random(Node* call) {
        return cur_cls_ && call &&
               (call->object_type()==OT::FuncCall || call->object_type()==OT::TaskCall) &&
               random_builtin(call->name()) && !ref1(call,"Function") &&
               !ref1(call,"Task") && !cur_cls_->find_method(call->name());
    }

    Fn* resolve_fn(Node* call) {
        if (implicit_random(call)) return nullptr;
        if (call && (call->object_type() == OT::MethodFuncCall || call->object_type() == OT::MethodTaskCall))
            if (Fn* sf = resolve_scope_fn(call)) return sf;
        Node* f = ref1(call, "Function");
        if (!f) f = ref1(call, "Task");
        Ref r = resolve_actual(f, call->name(), call);
        if (!r.fn) {
            std::string nm = call->name();
            if (auto pos = nm.rfind("::"); pos != std::string::npos) {
                std::string cn = nm.substr(0, pos), mn = nm.substr(pos + 2);
                // The same simple class name may occur in several modules,
                // packages and the compilation unit. Prefer lexical ownership
                // over the declaration order of the global fallback table.
                if (auto pos2 = cn.rfind("::"); pos2 != std::string::npos) {
                    // Qualifiers can be nested classes as well as a package.
                    // Match the entire path, including its lexical root.
                    const auto prefix = cn.substr(0, pos2);
                    cn = cn.substr(pos2 + 2);
                    Fn* unit = nullptr;
                    for (const auto& cls : classes_) {
                        if (cls->sv_name != cn) continue;
                        Fn* method = cls->find_method(mn);
                        if (!method) continue;
                        Node* owner = cls->node->parent;
                        std::string path;
                        while (owner && owner->object_type() == OT::ClassDefn) {
                            path = owner->name() + (path.empty() ? "" : "::" + path);
                            owner = owner->parent;
                        }
                        if (!owner) continue;
                        if (owner->object_type() == OT::Package) {
                            if (tail_name(owner->name()) + (path.empty() ? "" : "::" + path) == prefix)
                                return method;
                        }
                        if (path != prefix) continue;
                        if (owner->object_type() == OT::Design) unit = method;
                        for (Node* scope = cur_scope_; scope; scope = scope->parent) {
                            if (scope == owner) return method;
                            if (scope->object_type() == OT::ModuleInst) break;
                        }
                    }
                    if (unit) return unit;
                    unsupported(call, "unresolved qualified static method " + nm);
                    return nullptr;
                } else {
                    for (Node* scope = cur_scope_; scope; scope = scope->parent) {
                        for (const auto& cls : classes_)
                            if (cls->sv_name == cn && cls->node->parent == scope)
                                if (Fn* m = cls->find_method(mn)) return m;
                        // A parent instance is not a lexical enclosing module.
                        if (scope->object_type() == OT::ModuleInst || scope->object_type() == OT::Package) {
                            for (const auto& cls : classes_)
                                if (cls->sv_name == cn && cls->node->parent && cls->node->parent->object_type() == OT::Design)
                                    if (Fn* m = cls->find_method(mn)) return m;
                            break;
                        }
                    }
                }
                if (auto cit = cls_by_name_.find(cn); cit != cls_by_name_.end()) {
                    if (Fn* m = cit->second->find_method(mn)) return m;
                }
            }
            // unqualified call inside a class method to a method inherited from a base class (IEEE 1800 8.13)
            if (cur_cls_ && nm.find("::") == std::string::npos)
                if (Fn* m = cur_cls_->find_method(nm)) return m;
            err("unresolved function call '" + call->name() + "'");
            return nullptr;
        }
        return bind_interface_inputs(r.fn, call);
    }

    // The exponent is self-determined. The enclosing context sizes the
    // base and the result. Keep the full exponent even for a narrow result.
    std::string gen_power(Node* base, Node* exponent, uint32_t width, bool sign) {
        const auto ew = self(exponent);
        if (width > 64 || ew.w > 64) any_wide_ = true;
        auto x = gen(base, width, sign);
        if (width <= 64) x = "static_cast<uint64_t>(" + x + ")";
        const auto y = gen(exponent, ew.w, ew.s);
        const auto value = "vsim_pow<" + std::to_string(width) + ", " + std::to_string(ew.w) +
            ">(" + x + ", " + y + ", " + (self(base).s ? "true" : "false") + ", " + (ew.s ? "true" : "false") + ")";
        return width > 64 ? value : and_mask(value, width);
    }
    // Used by both expression and statement calls. Discarding a return
    // value must consume the same stream entries as storing that value.
    std::string system_random(Node* n) {
        auto args=lst(n,"Tf_call_args");
        const std::string draw="(vsim_rt::sv_rand() & 0xffffffffULL)";
        if (args.empty()) return draw;
        if (args.size()!=1) {
            unsupported(n,"RANDOM_SEED: expected a single seed");
            return "0ULL";
        }
        if (n->name()=="$urandom")
            return "(vsim_rt::sv_srandom(static_cast<uint32_t>("+gen(args[0],32,false)+")), "+draw+")";
        // Verilator compatibility uses two successive draws. The first
        // updates the seed variable and the second supplies the result.
        auto* arg=args[0];
        if (arg && arg->object_type()==OT::RefObj) {
            auto* seed=resolve_ref(arg).sig;
            if (seed && !seed->vkind && seed->w==32 && seed->node &&
                !seed->node->get_field_bool("VpiConstantVariable")) {
                auto lv=parse_lv(arg);
                if (lv.sig==seed && !lv.slice) {
                    std::string body="[&]() -> uint64_t { vsim_rt::sv_srandom(static_cast<uint32_t>("+
                        rd(seed)+"));\n";
                    emit_store(lv,draw,false,false,body,1);
                    return body+"  return "+draw+"; }()";
                }
            }
        }
        unsupported(n,"RANDOM_SEED: $random requires a writable 32-bit variable");
        return "0ULL";
    }

    // Value of the expression evaluated in a W-bit context with signedness S; type is ty(W).
    // Fold only homogeneous, unseeded calls. A seeded operand can update
    // an lvalue, and a mixed selection can observe a different evaluation
    // order. Preserve the existing least-significant-word-first stream.
    std::string random_concat(Node* cat, uint32_t width) {
        const auto parts=lst(cat,"Operands");
        if (parts.size()<2 || parts.size()>kMaxWidth) return {};
        unsigned step=0,bit=0;
        for (auto* part:parts) {
            auto unwrap=[](Node* x) {
                while (x && x->object_type()==OT::Operation && x->get_field_int("VpiOpType")==V::VpiConcatOp) {
                    const auto inner=lst(x,"Operands");
                    if (inner.size()!=1) return static_cast<Node*>(nullptr);
                    x=inner.front();
                }
                return x;
            };
            auto* draw=unwrap(part);
            unsigned piece=32,offset=0;
            if (draw && draw->object_type()==OT::BitSelect) {
                auto* idx=ref1(draw,"VpiIndex");
                if (!idx || idx->object_type()!=OT::Constant) return {};
                auto value=parse_const(idx);
                if (!value.ok || value.fill || value.v()>=32) return {};
                offset=static_cast<unsigned>(value.v());
                piece=1;
                draw=unwrap(base_of(draw).expr);
            }
            if (!draw || draw->object_type()!=OT::SysFuncCall || draw->name()!="$random" ||
                !lst(draw,"Tf_call_args").empty() || (step && (step!=piece || bit!=offset))) return {};
            step=piece;
            bit=offset;
        }
        if (parts.size()>kMaxWidth/step) return {};
        return "vsim_draw_cat<"+(width<=64 ? std::string("uint64_t") : ty(width))+", "+
            std::to_string(width)+", "+std::to_string(parts.size())+", "+std::to_string(step)+
            ", "+std::to_string(bit)+">()";
    }

    std::string gen(Node* n, uint32_t W, bool S) {
        if (!n) return zeroc(W == 0 ? 1 : W);
        if (W == 0) W = 1;
        if (W > kMaxWidth) W = kMaxWidth;
        if (n->object_type() == OT::Constant) {
            ConstVal cv = parse_const(n);
            if (cv.ok && cv.fill) return const_expr(cv, W, false);
        }
        if (n->object_type() == OT::Operation) {
            if (W <= 64) {
                if (std::string ro = gen_real_op(n); !ro.empty()) return ro;
                if (std::string rc = gen_real_cast(n); !rc.empty()) return rc;
            }
            auto ops = lst(n, "Operands");
            int64_t t = n->get_field_int("VpiOpType");
            auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
            const bool wide = W > 64;
            switch (t) {
                case V::VpiPlusOp:
                    return gen(op(0), W, S);
                case V::VpiMinusOp:
                    return wide ? "(-" + gen(op(0), W, S) + ")" : and_mask("(0ULL - " + gen(op(0), W, S) + ")", W);
                case V::VpiBitNegOp:
                    return wide ? "(~" + gen(op(0), W, S) + ")" : and_mask("(~" + gen(op(0), W, S) + ")", W);
                case V::VpiAddOp:
                    return wide ? "(" + gen(op(0), W, S) + " + " + gen(op(1), W, S) + ")" : and_mask("(" + gen(op(0), W, S) + " + " + gen(op(1), W, S) + ")", W);
                case V::VpiSubOp:
                    return wide ? "(" + gen(op(0), W, S) + " - " + gen(op(1), W, S) + ")" : and_mask("(" + gen(op(0), W, S) + " - " + gen(op(1), W, S) + ")", W);
                case V::VpiMultOp:
                    return wide ? "(" + gen(op(0), W, S) + " * " + gen(op(1), W, S) + ")" : and_mask("(" + gen(op(0), W, S) + " * " + gen(op(1), W, S) + ")", W);
                case V::VpiBitAndOp:
                    return "(" + gen(op(0), W, S) + " & " + gen(op(1), W, S) + ")";
                case V::VpiBitOrOp:
                    return "(" + gen(op(0), W, S) + " | " + gen(op(1), W, S) + ")";
                case V::VpiBitXorOp:
                    return "(" + gen(op(0), W, S) + " ^ " + gen(op(1), W, S) + ")";
                case V::VpiBitXNorOp:
                    return wide ? "(~(" + gen(op(0), W, S) + " ^ " + gen(op(1), W, S) + "))"
                                : and_mask("(~(" + gen(op(0), W, S) + " ^ " + gen(op(1), W, S) + "))", W);
                case V::VpiDivOp:
                case V::VpiModOp: {
                    const bool div = t == V::VpiDivOp;
                    std::string a = gen(op(0), W, S), b = gen(op(1), W, S);
                    if (wide) return "(" + a + ")." + (S ? "s" : "u") + (div ? "div(" : "mod(") + b + ")";
                    if (S) {
                        return and_mask(std::string("static_cast<uint64_t>(vsim_s") + (div ? "div(" : "mod(") + "vsim_sext(" + a + ", " +
                                            std::to_string(W) + "), vsim_sext(" + b + ", " + std::to_string(W) + ")))",
                                        W);
                    }
                    return std::string("vsim_u") + (div ? "div(" : "mod(") + a + ", " + b + ")";
                }
                case V::VpiPowerOp:
                    if (!is_real_expr(n)) return gen_power(op(0), op(1), W, S && self(op(0)).s);
                    break;
                case V::VpiLShiftOp:
                case V::VpiArithLShiftOp: {
                    SW sb = self(op(1));
                    std::string sh = gen(op(1), sb.w, false);
                    if (sb.w > 64) sh = "(" + sh + ").shift_amount()";
                    if (wide) return "(" + gen(op(0), W, S) + ").shl(" + sh + ")";
                    return and_mask("vsim_shl(" + gen(op(0), W, S) + ", " + sh + ")", W);
                }
                case V::VpiRShiftOp: {
                    SW sb = self(op(1));
                    std::string sh = gen(op(1), sb.w, false);
                    if (sb.w > 64) sh = "(" + sh + ").shift_amount()";
                    if (wide) return "(" + gen(op(0), W, S) + ").shr(" + sh + ")";
                    return "vsim_shr(" + gen(op(0), W, S) + ", " + sh + ")";
                }
                case V::VpiArithRShiftOp: {
                    SW sb = self(op(1));
                    std::string sh = gen(op(1), sb.w, false);
                    if (sb.w > 64) sh = "(" + sh + ").shift_amount()";
                    if (wide) return S ? "(" + gen(op(0), W, S) + ").sar(" + sh + ")" : "(" + gen(op(0), W, S) + ").shr(" + sh + ")";
                    if (S) {
                        return and_mask("static_cast<uint64_t>(vsim_sar(vsim_sext(" + gen(op(0), W, S) + ", " + std::to_string(W) + "), " + sh + "))", W);
                    }
                    return "vsim_shr(" + gen(op(0), W, S) + ", " + sh + ")";
                }
                case V::VpiAssignmentOp:
                case V::VpiPostIncOp:
                case V::VpiPostDecOp: {
                    // assignment used as an expression: run the store, yield the new (or, for post-inc/dec, old) value
                    SW lw = self(op(0));
                    const uint32_t rw = lw.w == 0 ? 1u : lw.w;
                    const bool post = (t == V::VpiPostIncOp || t == V::VpiPostDecOp);
                    if (rw > 64 || W > 64) any_wide_ = true;
                    const std::string rty = W > 64 ? ty(W) : std::string("uint64_t");
                    std::string body;
                    IndexBinding binding(*this, op(0), body, 0);
                    if (post) body += "const auto _old = " + gen(op(0), rw, lw.s) + ";\n";
                    gen_assign(op(0), op(1), true, false, body, 0, cur_scope_, cur_scope_);
                    const std::string res = post ? std::string("_old") : gen(op(0), rw, lw.s);
                    body += "return " + fit(res, rw, S && lw.s, W) + ";\n";
                    return "[&]() -> " + rty + " {\n" + body + "}()";
                }
                case V::VpiConditionOp: {
                    auto is_cond = [](Node* e) {
                        return e && e->object_type() == OT::Operation &&
                               e->get_field_int("VpiOpType") == V::VpiConditionOp;
                    };
                    size_t depth = 0;
                    for (Node* cur = n; is_cond(cur) && depth < 16; ++depth) {
                        auto c_ops = lst(cur, "Operands");
                        cur = c_ops.size() == 3 ? c_ops[2] : nullptr;
                    }
                    if (depth >= 16) {
                        if (W > 64) any_wide_ = true;
                        const std::string rty = (W > 64) ? ty(W) : (S ? std::string("int64_t") : std::string("uint64_t"));
                        std::string body = "[&]() -> " + rty + " {\n";
                        Node* cur = n;
                        while (is_cond(cur)) {
                            auto c_ops = lst(cur, "Operands");
                            if (c_ops.size() != 3) break;
                            SW sc = self(c_ops[0]);
                            const std::string arm_v = gen(c_ops[1], W, S);
                            body += "if (" + nz(gen(c_ops[0], sc.w, false), sc.w) + ") return " +
                                    (W > 64 ? arm_v : ("static_cast<" + rty + ">(" + arm_v + ")")) + ";\n";
                            cur = c_ops[2];
                        }
                        const std::string tail_v = cur ? gen(cur, W, S) : zeroc(W);
                        body += "return " + (W > 64 ? tail_v : ("static_cast<" + rty + ">(" + tail_v + ")")) + ";\n}()";
                        return body;
                    }
                    SW sc = self(op(0));
                    return "(" + nz(gen(op(0), sc.w, false), sc.w) + " ? " + gen(op(1), W, S) + " : " + gen(op(2), W, S) + ")";
                }
                default:
                    break;
            }
        }
        SW sw = self(n);
        if (sw.w > 64) any_wide_ = true;
        std::string c = gen_self(n, sw);
        if (W > 64) any_wide_ = true;
        return fit(c, sw.w, S && sw.s, W);
    }

    std::string gen_self(Node* n, SW sw) {
        switch (n->object_type()) {
            case OT::Constant: {
                ConstVal cv = parse_const(n);
                if (!cv.ok) return zeroc(sw.w);
                return const_expr(cv, sw.w, false);
            }
            case OT::RefObj: {
                if (n->name() == "this" || n->name() == "super") return "static_cast<uint64_t>(reinterpret_cast<uintptr_t>(this))";
                Ref r = resolve_ref(n);
                if (r.sig) {
                    if (cur_fn_ && cur_fn_->bindings.contains(r.sig)) unsupported(n, "virtual interface used as a value");
                    if (r.sig->vkind == 3) return "static_cast<uint64_t>(reinterpret_cast<uintptr_t>(" + r.sig->cpp + ".get()))";
                    return rd(r.sig);
                }
                if (r.param) {
                    ConstVal cv = parse_const(r.param);
                    if (cv.ok) return const_expr(cv, sw.w, false);
                }
                return zeroc(sw.w);
            }
            case OT::HierPath: {
                Resolved rp = resolve_path(n);
                const ClsAccess& ca = rp.ca;
                switch (rp.kind) {
                    case RK::ClsSlice:
                        if (ca.field_sig->w > 64) return slice_read("(" + ca.expr + ")", ca.field_sig->w, std::to_string(ca.slice_lo), ca.slice_w);
                        return and_mask("(static_cast<uint64_t>(" + ca.expr + ") >> " + std::to_string(ca.slice_lo) + ")", ca.slice_w);
                    case RK::ClsField:
                        if (ca.field_sig->vkind == 2) return compat() ? ("vsim_rt::sv_str_to_u64(" + ca.expr + ")") : "0ULL";
                        if (ca.field_sig->vkind == 5) return "((" + ca.expr + ").is_null() ? 0ULL : 1ULL)";
                        return ca.field_sig->w > 64 ? ca.expr : ("static_cast<uint64_t>(" + ca.expr + ")");
                    case RK::ClsZeroMethod:
                    case RK::ClsQuery:
                        return ca.expr;
                    case RK::Param:
                        return const_expr(parse_const(rp.sl.param), sw.w, false);
                    case RK::SigSlice:
                        return slice_read(rd(rp.sl.sig), rp.sl.sig->w, std::to_string(rp.sl.lo), rp.sl.w);
                    case RK::ArrElemSlice:
                        return slice_read(gen(rp.sel, rp.arr->ew, false), rp.arr->ew, std::to_string(rp.sl.lo), rp.sl.w);
                    default:
                        return zeroc(sw.w);
                }
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                Node* idx = ref1(n, "VpiIndex");
                if (b.expr) if (auto m=fixed_member(n)) {
                    if (cur_rw_) cur_rw_->reads.insert(m->array->id);
                    return "vsim_ard("+m->storage+", "+fixed_offset(m->array,m->indices,n)+", 0)";
                }
                if (auto* a = sequence_row(b.expr)) {
                    const auto access = bind_row(a,b.expr);
                    if (a->elem_is_str || a->ew>64) {
                        auto text="vsim_seq_rd(vsim_seq_rd("+access.storage+", "+access.index+"), "+row_offset(a,idx)+")";
                        return a->elem_is_str ? "vsim_rt::sv_str_to_u64("+text+")" : text;
                    }
                    return "[&]() -> uint64_t { auto* _row="+access.pointer(false)+
                        "; const auto _j="+row_offset(a,idx)+"; return _row ? vsim_seq_rd(*_row,_j) : 0; }()";
                }
                if (b.arr) {
                    if (cur_rw_) cur_rw_->reads.insert(b.arr->id);
                    if (!b.arr->axes.empty()) {
                        unsupported(n, "nested sequence indexed read");
                        return "0ULL";
                    }
                    if (b.arr->elem_is_event)
                        return "((" + gen_event_expr(n) + ").is_null() ? 0ULL : 1ULL)";
                    std::string k = array_key(b.arr, idx);
                    if (b.arr->elem_is_str) {
                        std::string sr = (b.arr->akind == 1 || b.arr->akind == 2) ? ("vsim_seq_rd(" + acc_arr(b.arr) + ", " + k + ")")
                                       : (b.arr->akind == 3) ? ("vsim_map_rd(" + acc_arr(b.arr) + ", " + k + ")")
                                       : ("vsim_ard_w(" + acc_arr(b.arr) + ", " + as_i64(idx) + ", " + std::to_string(b.arr->lo) + ")");
                        return compat() ? ("vsim_rt::sv_str_to_u64(" + sr + ")") : "0ULL";
                    }
                    if (b.arr->akind == 1 || b.arr->akind == 2)
                        return b.arr->ew > 64 ? ("vsim_seq_rd(" + acc_arr(b.arr) + ", " + k + ")") : ("static_cast<uint64_t>(vsim_seq_rd(" + acc_arr(b.arr) + ", " + k + "))");
                    // Sparse record maps have no user default. A missing value
                    // warns at the source selection, unlike a membership query.
                    if (b.arr->sparse_rows)
                        return "static_cast<uint64_t>(vsim_sparse_rd(" + acc_arr(b.arr) + ", " + k + ", \"" +
                               cstr(n->file) + "\", " + std::to_string(n->line_no) + "))";
                    if (b.arr->akind == 3)
                        return b.arr->ew > 64 ? ("vsim_map_rd(" + acc_arr(b.arr) + ", " + k + ")") : ("static_cast<uint64_t>(vsim_map_rd(" + acc_arr(b.arr) + ", " + k + "))");
                    return (b.arr->ew > 64 ? "vsim_ard_w(" : "vsim_ard(") + acc_arr(b.arr) + ", " + as_i64(idx) + ", " + std::to_string(b.arr->lo) + ")";
                }
                if (b.sig && b.sig->vkind == 2)  // s[i] on a string: byte at index i
                    return "static_cast<uint64_t>(vsim_rt::sv_str_getc_s(" + rd_raw(b.sig) + ", " + as_i64(idx) + "))";
                SW bw;
                std::string base = gen_base_value(b, n, bw);
                const std::string ixm = map_idx(b, as_i64(idx));
                if (bw.w > 64) return "(" + base + ").bit(" + ixm + ")";
                if (!range_remap(b) && idx && idx->object_type() == OT::Constant) {
                    ConstVal ci = parse_const(idx);
                    if (ci.ok && !ci.fill) return ci.v() < 64 ? "((" + base + " >> " + std::to_string(ci.v()) + ") & 1ULL)" : std::string("0ULL");
                }
                return "vsim_bit(" + base + ", " + ixm + ")";
            }
            case OT::PartSelect: {
                Ref b = base_of(n);
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                int64_t lo = map_part_lo(b, static_cast<int64_t>(l.v()), static_cast<int64_t>(r.v()));
                SW bw;
                std::string base = gen_base_value(b, n, bw);
                return slice_read(base, bw.w, std::to_string(lo), sw.w);
            }
            case OT::IndexedPartSelect: {
                Ref b = base_of(n);
                SW bw;
                std::string base = gen_base_value(b, n, bw);
                int64_t type = n->get_field_int("VpiIndexedPartSelectType");
                std::string bx = as_i64(ref1(n, "Base_expr"));
                const bool neg = (type == V::VpiNegIndexed);
                std::string lo;
                if (b.sig && b.sig->has_range && b.sig->left_range < b.sig->right_range) {
                    lo = neg ? ("(static_cast<int64_t>(" + std::to_string(b.sig->right_range) + ") - (" + bx + "))")
                             : ("(static_cast<int64_t>(" + std::to_string(b.sig->right_range) + ") - ((" + bx + ") + " + std::to_string(sw.w - 1) + "))");
                } else if (b.sig && b.sig->has_range && b.sig->left_range > b.sig->right_range && b.sig->right_range != 0) {
                    std::string r0 = "static_cast<int64_t>(" + std::to_string(b.sig->right_range) + ")";
                    lo = neg ? ("((" + bx + " - " + std::to_string(sw.w - 1) + ") - " + r0 + ")") : ("((" + bx + ") - " + r0 + ")");
                } else {
                    lo = neg ? "(" + bx + " - " + std::to_string(sw.w - 1) + ")" : bx;
                }
                return slice_read(base, bw.w, lo, sw.w);
            }
            case OT::MethodFuncCall:
            case OT::FuncCall: {
                if (n->object_type() == OT::MethodFuncCall && !resolve_scope_fn(n)) return gen_method_call_expr(n);
                if (implicit_random(n))
                    return random_call(n, cur_cls_, "this->");
                Fn* f = resolve_fn(n);
                if (!f) return zeroc(sw.w);
                gen_fn(f);
                if (cur_rw_) {
                    cur_rw_->reads.insert(f->rwset.reads.begin(), f->rwset.reads.end());
                    cur_rw_->writes.insert(f->rwset.writes.begin(), f->rwset.writes.end());
                }
                auto args = lst(n, "Tf_call_args");
                bool any_out = false;
                for (int d : f->param_dirs) if (d != 1) any_out = true;
                std::string fcpp = f->owner_cls
                    ? (f->is_static && cur_cls_ != f->owner_cls ? (f->owner_cls->cpp + "::" + f->cpp) : f->cpp)
                    : (cur_cls_ ? ("_g_top->" + f->cpp) : f->cpp);
                if (any_out) {
                    std::string lam = "[&]() { ";
                    std::string call = fcpp + "(";
                    std::string post;
                    for (size_t i = 0; i < f->params.size(); ++i) {
                        if (i) call += ", ";
                        const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
                        const std::string pt = sig_cpp_type(f->params[i], false);
                        if (sequence_input(f,i)) {
                            call += sequence_argument(n,f->params[i],i<args.size() ? args[i] : nullptr);
                            continue;
                        }
                        if (f->params[i]->parr && i < args.size()) call += arr_expr_cpp(args[i]);
                        else if (dir == 1) {
                            if (f->params[i]->parr) call += (i < args.size() ? arr_expr_cpp(args[i]) : "");
                            else call += gen_input_arg(f->params[i], i < args.size() ? args[i] : nullptr);
                        } else {
                            const std::string tv = tmp();
                            if (f->params[i]->vkind == 3 || f->params[i]->vkind == 2 || f->params[i]->vkind == 5) {
                                if (dir == 3 && i < args.size())
                                    lam += pt + " " + tv + " = " + gen_input_arg(f->params[i], args[i]) + "; ";
                                else
                                    lam += pt + " " + tv + "{}; ";
                                if (i < args.size()) post += copy_object_output(args[i], f->params[i], tv);
                            } else {
                                if (dir == 3 && i < args.size())
                                    lam += pt + " " + tv + " = " + gen_input_arg(f->params[i], args[i]) + "; ";
                                else
                                    lam += pt + " " + tv + " = " + zeroc(f->params[i]->w) + "; ";
                                if (i < args.size()) {
                                    std::string wb = tv;
                                    if (f->params[i]->vkind == 1 && is_real_expr(args[i]) &&
                                        f->params[i]->is_shortreal != is_shortreal_expr(args[i])) {
                                        const std::string dv = f->params[i]->is_shortreal
                                            ? ("vsim_rt::sv_bits_to_shortreal(static_cast<uint32_t>(" + tv + "))")
                                            : ("std::bit_cast<double>(static_cast<uint64_t>(" + tv + "))");
                                        wb = real_store_expr(is_shortreal_expr(args[i]), dv);
                                    }
                                    if (args[i]->object_type() == OT::HierPath) {
                                        ClsAccess ca = resolve_cls_hier(args[i]);
                                        if (ca.ok && ca.field_sig) {
                                            post += ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" +
                                                    fit(wb, f->params[i]->w, f->params[i]->sgn, ca.field_sig->w) + "); ";
                                            goto done_wb_fn;
                                        }
                                    }
                                    {
                                        LV lv = parse_lv(args[i]);
                                        emit_store(lv, fit(wb, f->params[i]->w, f->params[i]->sgn, lv.w), false, false, post, 0);
                                    }
                                    done_wb_fn:;
                                }
                            }
                            call += tv;
                        }
                    }
                    lam += "auto _fr = " + call + "); " + post + "return _fr; }()";
                    return (f->ret_str && !str_ret_raw_) ? ("vsim_rt::sv_str_to_u64(" + lam + ")") : lam;
                }
                std::string call = fcpp + "(";
                for (size_t i = 0, emitted = 0; i < f->params.size(); ++i) {
                    if (f->bindings.contains(f->params[i])) continue;
                    if (emitted++) call += ", ";
                    if (sequence_input(f,i)) {
                        call += sequence_argument(n,f->params[i],i<args.size() ? args[i] : nullptr);
                        continue;
                    }
                    if (f->params[i]->parr) {
                        call += (i < args.size() ? arr_expr_cpp(args[i]) : "");
                        continue;
                    }
                    call += gen_input_arg(f->params[i], i < args.size() ? args[i] : nullptr);
                }
                call += ")";
                return (f->ret_str && !str_ret_raw_) ? ("vsim_rt::sv_str_to_u64(" + call + ")") : call;
            }
            case OT::SysFuncCall: {
                auto args = lst(n, "Tf_call_args");
                {
                    std::string fnm = n->name();
                    {
                        static const std::unordered_map<std::string, std::string> kGclk = {{"$rising_gclk", "$rose"}, {"$falling_gclk", "$fell"}, {"$changing_gclk", "$changed"},
                            {"$steady_gclk", "$stable"}, {"$stable_gclk", "$stable"}, {"$changed_gclk", "$changed"}, {"$rose_gclk", "$rose"}, {"$fell_gclk", "$fell"}, {"$past_gclk", "$past"}};
                        if (auto g = kGclk.find(fnm); g != kGclk.end()) fnm = g->second;
                        if (fnm == "$inferred_disable") return "0ULL";
                    }
                    if (fnm == "$time" || fnm == "$stime" || fnm == "$realtime") {
                        if (!compat()) return std::string("0ULL");
                        const std::string ctx = cur_cls_ ? "_g_top->_ctx" : "_ctx";
                        const std::string ticks = "(" + ctx + " ? " + ctx + "->time() : 0ULL)";
                        const std::string scale = std::to_string(ticks_per_unit()) + "ULL";
                        if (fnm == "$realtime")
                            return "std::bit_cast<uint64_t>(static_cast<double>(" + ticks + ") / " + scale + ")";
                        return "vsim_rt::sv_time_units(" + ticks + ", " + scale + ")";
                    }
                    if (fnm == "$onehot" || fnm == "$onehot0" || fnm == "$countones" || fnm == "$isunknown" || fnm == "$clog2" || fnm == "$bits" ||
                        fnm == "$past" || fnm == "$rose" || fnm == "$fell" || fnm == "$stable" || fnm == "$changed") {
                        if (args.empty()) return zeroc(sw.w);
                        SW a = self(args[0]);
                        if (fnm == "$bits") return std::to_string(a.w) + "ULL";
                        if (a.w > 64) {
                            const std::string wx = gen(args[0], a.w, a.s);
                            if (fnm == "$isunknown") return "0ULL";
                            if (fnm == "$countones") return "static_cast<uint64_t>((" + wx + ").popcnt())";
                            if (fnm == "$onehot") return "((" + wx + ").popcnt() == 1u ? 1ULL : 0ULL)";
                            if (fnm == "$onehot0") return "((" + wx + ").popcnt() <= 1u ? 1ULL : 0ULL)";
                            err("unsupported system function \x27" + fnm + "\x27 on a value wider than 64 bits");
                            return zeroc(sw.w);
                        }
                        const std::string x = "static_cast<uint64_t>(" + gen(args[0], std::max<uint32_t>(a.w, 1), a.s) + ")";
                        if (fnm == "$isunknown") return "0ULL";
                        if (fnm == "$countones") return "vsim_rt::sv_popcnt(" + x + ")";
                        if (fnm == "$onehot") return "(vsim_rt::sv_popcnt(" + x + ") == 1ULL ? 1ULL : 0ULL)";
                        if (fnm == "$onehot0") return "(vsim_rt::sv_popcnt(" + x + ") <= 1ULL ? 1ULL : 0ULL)";
                        if (fnm == "$clog2") return "vsim_rt::sv_clog2(" + x + ")";
                        if (!sva_ctx_) { err("sampled-value function \x27" + fnm + "\x27 is only supported inside assertions"); return zeroc(sw.w); }
                        int depth = 1;
                        if (fnm == "$past" && args.size() > 1) { ConstVal nc = parse_const(args[1]); if (nc.ok) depth = std::max<int>(1, static_cast<int>(nc.v())); }
                        const size_t k = sva_ctx_->hist.size();
                        sva_ctx_->hist.push_back({depth, x});
                        const std::string h = "_svh" + std::to_string(sva_ctx_->idx) + "_" + std::to_string(k);
                        if (fnm == "$past") return h + "[" + std::to_string(depth - 1) + "]";
                        if (fnm == "$rose") return "(((" + x + " & 1ULL) && !(" + h + "[0] & 1ULL)) ? 1ULL : 0ULL)";
                        if (fnm == "$fell") return "((!(" + x + " & 1ULL) && (" + h + "[0] & 1ULL)) ? 1ULL : 0ULL)";
                        if (fnm == "$stable") return "((" + x + " == " + h + "[0]) ? 1ULL : 0ULL)";
                        return "((" + x + " != " + h + "[0]) ? 1ULL : 0ULL)";
                    }
                    if (fnm == "$cast") {
                        if (args.size() == 2) {
                            if (auto check = checked_cast(args[0], args[1], false); !check.empty()) return check;
                            std::string st;
                            gen_assign(args[0], args[1], true, false, st, 0, cur_scope_, cur_scope_);
                            return "[&]() -> uint64_t { " + st + " return 1ULL; }()";
                        }
                        unsupported(n, "$cast requires a destination and a source");
                        return "0ULL";
                    }
                    if (fnm=="$random" || fnm=="$urandom") return system_random(n);
                    if (fnm == "$urandom_range") {
                        if (args.empty()) return "(vsim_rt::sv_rand() & 0xffffffffULL)";
                        SW a0 = self(args[0]);
                        std::string hi = "static_cast<uint64_t>(" + gen(args[0], std::max<uint32_t>(a0.w, 1), false) + ")";
                        if (args.size() >= 2) {
                            SW a1 = self(args[1]);
                            std::string lo = "static_cast<uint64_t>(" + gen(args[1], std::max<uint32_t>(a1.w, 1), false) + ")";
                            return "vsim_rt::sv_urandom_range(" + hi + ", " + lo + ")";
                        }
                        return "vsim_rt::sv_urandom_range(" + hi + ", 0ULL)";
                    }
                    if ((fnm == "$dist_uniform" || fnm == "$dist_normal" || fnm == "$dist_poisson" || fnm == "$dist_exponential" || fnm == "$dist_chi_square" ||
                         fnm == "$dist_t" || fnm == "$dist_erlang") && args.size() >= 2) {
                        // Seed (arg 0) is an in/out variable updated by the generator.
                        const size_t need = (fnm == "$dist_uniform" || fnm == "$dist_normal" || fnm == "$dist_erlang") ? 3 : 2;
                        if (args.size() < need) return "0ULL";
                        TgtInfo ti = tgt_info(args[0]);
                        std::string call = "vsim_rt::" + fnm.substr(1) + "(_sd";
                        for (size_t i = 1; i < need; ++i) call += ", static_cast<int32_t>(" + as_i64(args[i]) + ")";
                        std::string b = "[&]() -> uint64_t {\n  uint32_t _sd = static_cast<uint32_t>(" + as_i64(args[0]) + ");\n  const int32_t _r = " + call + ");\n";
                        emit_store(ti.lv, "(static_cast<uint64_t>(_sd) & " + lit(maskv(std::min<uint32_t>(ti.w, 64))) + ")", false, false, b, 1);
                        return b + "  return static_cast<uint64_t>(static_cast<uint32_t>(_r));\n}()";
                    }                    if (fnm == "$rtoi" && !args.empty()) {
                        if (is_real_expr(args[0]))
                            return "vsim_rt::sv_rtoi(std::bit_cast<uint64_t>(static_cast<double>(" + gen_real(args[0]) + ")))";
                        SW a = self(args[0]);
                        return "vsim_rt::sv_rtoi(static_cast<uint64_t>(" + gen(args[0], std::max<uint32_t>(a.w, 1), a.s) + "))";
                    }
                    if (fnm == "$itor" && !args.empty()) {
                        return "std::bit_cast<uint64_t>(static_cast<double>(" + gen_real(args[0]) + "))";
                    }
                    if (fnm == "$sampled" && !args.empty()) { SW a = self(args[0]); return gen(args[0], a.w, a.s); }
                    if (fnm == "$shortrealtobits" && !args.empty())
                        return "static_cast<uint64_t>(vsim_rt::sv_shortreal_to_bits(" + gen_real(args[0]) + "))";
                    if (fnm == "$bitstoshortreal" && !args.empty()) {
                        SW a = self(args[0]);
                        return and_mask(to64(gen(args[0], std::max<uint32_t>(a.w, 1), false), std::max<uint32_t>(a.w, 1)), 32);
                    }
                    if ((fnm == "$realtobits" || fnm == "$bitstoreal") && !args.empty()) {
                        SW a = self(args[0]); return gen(args[0], std::max<uint32_t>(a.w, 1), a.s);
                    }
                    if (fnm == "vfe.process.self")
                        return "static_cast<uint64_t>(reinterpret_cast<uintptr_t>(" + gen_cls_expr(n) + ".get()))";
                    if (fnm == "vfe.event.wait_order") {
                        unsupported(n, "wait_order requires coroutine if-statement control");
                        return "0ULL";
                    }
                    if (fnm == "$countbits") {
                        if (args.size() < 2) {
                            unsupported(n, "$countbits requires an expression and at least one control");
                            return zeroc(sw.w);
                        }
                        SW a = self(args[0]);
                        const auto x = gen(args[0], a.w, a.s);
                        const auto ones = a.w > 64 ? "(" + x + ").popcnt()" :
                            "std::popcount(static_cast<uint64_t>(" + and_mask(x, a.w) + "))";
                        // Each control contributes a membership bit, not a
                        // multiplicity. Literal X/Z cannot match two-state data.
                        // List initialization evaluates every argument once.
                        std::string controls;
                        for (size_t ci = 1; ci < args.size(); ++ci) {
                            if (ci > 1) controls += ", ";
                            const auto kv = parse_const(args[ci]);
                            if (kv.ok && !kv.b4.empty() && (kv.b4.front() & 1)) {
                                controls += "0u";
                                continue;
                            }
                            const auto control = self(args[ci]);
                            controls += "1u << (" + to64(gen(args[ci], control.w, control.s), control.w) + " & 1u)";
                        }
                        return "[](uint64_t ones, std::array<unsigned, " + std::to_string(args.size() - 1) +
                            "> controls) { unsigned mask = 0; for (auto c : controls) mask |= c; "
                            "return ((mask & 1u) ? " + std::to_string(a.w) +
                            "ULL - ones : 0ULL) + ((mask & 2u) ? ones : 0ULL); }(" +
                            ones + ", {" + controls + "})";
                    }
                    if (fnm == "$increment" && !args.empty()) {
                        Ref r = resolve_ref(args[0]);
                        if (r.sig && r.sig->has_range) return (r.sig->left_range >= r.sig->right_range) ? "1ULL" : lit(static_cast<uint64_t>(-1LL));
                        // Queues and dynamic arrays have ascending indices
                        // even when empty or containing only element zero.
                        if (r.arr && (r.arr->akind==1 || r.arr->akind==2)) {
                            if (args.size()!=1) unsupported(n,"explicit sequence dimension query " + fnm);
                            return "0xffffffffULL";
                        }
                        if (r.arr) return (r.arr->left >= r.arr->right) ? "1ULL" : lit(static_cast<uint64_t>(-1LL));
                        return "1ULL";
                    }
                    if ((fnm == "$ceil" || fnm == "$floor" || fnm == "$sqrt" || fnm == "$ln" || fnm == "$log10" || fnm == "$exp" ||
                         fnm == "$sin" || fnm == "$cos" || fnm == "$tan" || fnm == "$asin" || fnm == "$acos" || fnm == "$atan" ||
                         fnm == "$sinh" || fnm == "$cosh" || fnm == "$tanh" || fnm == "$asinh" || fnm == "$acosh" || fnm == "$atanh") && !args.empty()) {
                        SW a = self(args[0]);
                        std::string x = "std::bit_cast<double>(static_cast<uint64_t>(" + gen(args[0], std::max<uint32_t>(a.w, 1), a.s) + "))";
                        std::string fn = (fnm == "$ln") ? "std::log" : ("std::" + fnm.substr(1));
                        return "std::bit_cast<uint64_t>(" + fn + "(" + x + "))";
                    }
                    if ((fnm == "$pow" || fnm == "$atan2" || fnm == "$hypot") && args.size() >= 2) {
                        SW a0 = self(args[0]), a1 = self(args[1]);
                        std::string x = "std::bit_cast<double>(static_cast<uint64_t>(" + gen(args[0], std::max<uint32_t>(a0.w, 1), a0.s) + "))";
                        std::string y = "std::bit_cast<double>(static_cast<uint64_t>(" + gen(args[1], std::max<uint32_t>(a1.w, 1), a1.s) + "))";
                        return "std::bit_cast<uint64_t>(std::" + fnm.substr(1) + "(" + x + ", " + y + "))";
                    }
                    if ((fnm == "$sformatf" || fnm == "$psprintf") && compat()) {
                        const std::string ctx_t = cur_cls_ ? "(Verilated::defaultContextp() ? Verilated::defaultContextp()->time() : 0ULL)" : "(_ctx ? _ctx->time() : 0ULL)";
                        return "vsim_rt::sv_sformatf_u64({" + gen_fmt_list(args, 0) + "}, " + ctx_t + ")";
                    }
                    if (fnm == "$typename") return "vsim_rt::sv_str_to_u64(" + type_name_expr(n) + ")";
                    if (fnm == "$sformatf" || fnm == "$psprintf") {
                        return "0ULL";
                    }
                    { std::string io = gen_io_func(fnm, args); if (!io.empty()) return io; }
                    if ((fnm == "$left" || fnm == "$right" || fnm == "$low" || fnm == "$high" || fnm == "$size" || fnm == "$dimensions" || fnm == "$unpacked_dimensions") && !args.empty()) {
                        Ref r = args[0]->object_type() == OT::RefObj ? resolve_ref(args[0]) : Ref{};
                        if (r.arr) {
                            int64_t v = 0;
                            if (r.arr->akind == 1 || r.arr->akind == 2) {
                                // A dynamic axis has no compile-time depth. Its high
                                // bound is -1 for an empty sequence (32-bit result).
                                if (args.size() != 1) {
                                    unsupported(n, "explicit sequence dimension query " + fnm);
                                    return "0ULL";
                                }
                                if (cur_rw_) cur_rw_->reads.insert(r.arr->id);
                                const auto rank = std::max<size_t>(1, r.arr->axes.size());
                                if (fnm == "$unpacked_dimensions") return lit(rank);
                                if (fnm == "$dimensions") return lit(rank + 1);
                                if (fnm == "$left" || fnm == "$low") return "0ULL";
                                const std::string count = acc_arr(r.arr) + ".size()";
                                return "static_cast<uint32_t>(" + count + (fnm == "$size" ? ")" : " - 1u)");
                            }
                            if (fnm == "$left") v = r.arr->left;
                            else if (fnm == "$right") v = r.arr->right;
                            else if (fnm == "$low") v = r.arr->lo;
                            else if (fnm == "$high") v = r.arr->lo + r.arr->depth - 1;
                            else if (fnm == "$size") v = r.arr->depth;
                            else if (fnm == "$dimensions") v = r.arr->ew > 1 ? 2 : 1;
                            else v = 1;
                            return lit(static_cast<uint64_t>(v) & 0xffffffffULL);
                        }
                        if (r.sig) {
                            int64_t v = 0;
                            if (fnm == "$left") v = r.sig->left_range;
                            else if (fnm == "$right") v = r.sig->right_range;
                            else if (fnm == "$low") v = std::min(r.sig->left_range, r.sig->right_range);
                            else if (fnm == "$high") v = std::max(r.sig->left_range, r.sig->right_range);
                            else if (fnm == "$size") v = r.sig->w;
                            else if (fnm == "$dimensions") v = r.sig->has_range ? 1 : 0;
                            else v = 0;
                            return lit(static_cast<uint64_t>(v) & 0xffffffffULL);
                        }
                        return "0ULL";
                    }
                    if (fnm == "$test$plusargs" || fnm == "$value$plusargs") {
                        if (fnm == "$test$plusargs" && compat() && !args.empty() && args[0]->object_type() == OT::Constant) {
                            std::string v = args[0]->get_field_string("VpiValue");
                            if (v.rfind("STRING:", 0) == 0) return "(_ctx && _ctx->testPlusarg(\"" + cstr(v.substr(7)) + "\") ? 1ULL : 0ULL)";
                        }
                        return "0ULL";
                    }
                    if (args.empty()) return zeroc(sw.w);
                }
                SW a = self(args[0]);
                return gen(args[0], a.w, a.s);
            }
            case OT::Operation:
                return gen_op_self(n, sw);
            default:
                return zeroc(sw.w);
        }
    }

    // Reads `width` bits starting at bit `lo` (C++ int64 expression) of a value of `base_w` bits; result type ty(width).
    static std::string slice_read(const std::string& base, uint32_t base_w, const std::string& lo, uint32_t width) {
        if (base_w > 64) {
            if (width <= 64) return "(" + base + ").extract_u64(" + lo + ", " + std::to_string(width) + ")";
            return "(" + base + ").extract<" + std::to_string(width) + ">(" + lo + ")";
        }
        return and_mask("vsim_shr(" + base + ", static_cast<uint64_t>(" + lo + "))", width);
    }

    std::string gen_base_value(const Ref& b, Node* sel, SW& bw) {
        if (b.sig) {
            bw = {b.sig->w, b.sig->sgn};
            return rd(b.sig);
        }
        if (b.expr) {
            bw = self(b.expr);
            return gen(b.expr, bw.w, false);
        }
        if (b.param) {
            ConstVal cv = parse_const(b.param);
            if (cv.ok) {
                bw = {std::max<uint32_t>(cv.w, 1), cv.sgn};
                return const_expr(cv, bw.w, false);
            }
        }
        err("unresolved select base '" + sel->name() + "'");
        bw = {1, false};
        return "0ULL";
    }

    // `^{c[2],c[4],...}` over constant bit-selects of one narrow signal -> mask + popcount (no per-bit shifting).
    std::string reduce_concat_fast(int64_t t, Node* cat) {
        if (!cat || cat->object_type() != OT::Operation || cat->get_field_int("VpiOpType") != V::VpiConcatOp) return {};
        Sig* sig = nullptr;
        uint64_t mask = 0;
        size_t count = 0;
        for (Node* part : lst(cat, "Operands")) {
            if (!part || part->object_type() != OT::BitSelect) return {};
            Ref b = base_of(part);
            Node* idx = ref1(part, "VpiIndex");
            if (!b.sig || b.sig->w > 64 || !idx || idx->object_type() != OT::Constant) return {};
            if (sig && sig != b.sig) return {};
            sig = b.sig;
            ConstVal ci = parse_const(idx);
            if (!ci.ok || ci.fill || ci.v() >= sig->w) return {};
            const uint64_t bit = uint64_t{1} << ci.v();
            if (mask & bit) return {}; // duplicates change XOR semantics
            mask |= bit;
            ++count;
        }
        if (!sig || count == 0) return {};
        const std::string x = "(" + rd(sig) + " & " + lit(mask) + ")";
        switch (t) {
            case V::VpiUnaryXorOp: return "static_cast<uint64_t>(vsim_par(" + x + "))";
            case V::VpiUnaryXNorOp: return "static_cast<uint64_t>(vsim_par(" + x + ") ^ 1)";
            case V::VpiUnaryOrOp: return "static_cast<uint64_t>(" + x + " != 0)";
            case V::VpiUnaryNorOp: return "static_cast<uint64_t>(" + x + " == 0)";
            case V::VpiUnaryAndOp: return "static_cast<uint64_t>(" + x + " == " + lit(mask) + ")";
            case V::VpiUnaryNandOp: return "static_cast<uint64_t>(" + x + " != " + lit(mask) + ")";
            default: return {};
        }
    }

    std::string emit_wild_const_eq(const std::string& x_expr, Node* rhs_node, uint32_t Wc, bool Sc, bool neq) {
        if (!rhs_node || rhs_node->object_type() != OT::Constant) return "";
        ConstVal k = parse_const(rhs_node);
        if (!k.ok) return "";
        bool any_b4 = false;
        for (uint64_t b : k.b4) if (b != 0ULL) { any_b4 = true; break; }
        if (!any_b4) return "";
        if (k.fill) return neq ? "false" : "true";
        const size_t n = std::max<size_t>((Wc + 63u) / 64u, 1u);
        std::vector<uint64_t> a4 = k.a4;
        std::vector<uint64_t> b4 = k.b4;
        a4.resize(n, 0);
        b4.resize(n, 0);
        if (k.w < Wc && Sc && k.w > 0) {
            const size_t t_wi = (k.w - 1) / 64;
            const unsigned t_bit = (k.w - 1) % 64;
            const bool top_a = ((k.a4.size() > t_wi ? k.a4[t_wi] : 0ULL) >> t_bit) & 1ULL;
            const bool top_b = ((k.b4.size() > t_wi ? k.b4[t_wi] : 0ULL) >> t_bit) & 1ULL;
            auto fill_tail = [&](std::vector<uint64_t>& v, bool bit) {
                if (!bit) return;
                size_t wi = k.w / 64;
                unsigned off = k.w % 64;
                if (off) {
                    v[wi] |= ~uint64_t{0} << off;
                    ++wi;
                }
                for (; wi < n; ++wi) v[wi] = ~uint64_t{0};
            };
            fill_tail(a4, top_a);
            fill_tail(b4, top_b);
        }
        std::vector<uint64_t> care(n, 0), exp(n, 0);
        for (size_t i = 0; i < n; ++i) {
            care[i] = ~b4[i];
            exp[i] = a4[i] & care[i];
        }
        limbs_mask(care, Wc);
        limbs_mask(exp, Wc);
        bool all_zero_care = true;
        for (uint64_t c : care) if (c != 0ULL) { all_zero_care = false; break; }
        if (all_zero_care) return neq ? "false" : "true";
        if (Wc <= 64) {
            return "((" + x_expr + " & " + lit(care[0]) + ") " + (neq ? "!=" : "==") + " " + lit(exp[0]) + ")";
        }
        any_wide_ = true;
        auto fmt_wide = [&](const std::vector<uint64_t>& limbs) {
            std::string s = ty(Wc) + "::fromw(";
            for (size_t i = 0; i < n; ++i) {
                if (i) s += ", ";
                s += lit(limbs[i]);
            }
            return s + ")";
        };
        std::string eq = "((" + x_expr + " & " + fmt_wide(care) + ") == " + fmt_wide(exp) + ")";
        return neq ? ("!" + eq) : eq;
    }

    std::string gen_op_self(Node* n, SW sw) {
        if (sw.w <= 64) {
            if (std::string ro = gen_real_op(n); !ro.empty()) return ro;
            if (std::string rc = gen_real_cast(n); !rc.empty()) return rc;
        }
        auto ops = lst(n, "Operands");
        int64_t t = n->get_field_int("VpiOpType");
        auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
        switch (t) {
            case V::VpiTriggeredOp: {
                if (!compat() || !op(0)) return "0ULL";
                const std::string top = cur_cls_ ? "_g_top->" : "";
                const std::string now = use_coro_ ? (top + "_coro_now()") : ("(" + top + "_ctx ? " + top + "_ctx->time() : 0ULL)");
                return "static_cast<uint64_t>((" + gen_event_expr(op(0)) + ").triggered(" + now + "))";
            }
            case V::VpiInsideOp: {
                if (ops.size() == 2 && op(1) && resolve_arr_expr(op(1)))
                    return sequence_membership(n, op(0), op(1));
                if (ops.empty() || !op(0)) return "0ULL";
                if (is_str_expr(op(0))) {
                    std::string code = "[&]() -> uint64_t {\n  const std::string _sub = " + gen_str_expr(op(0)) + ";\n";
                    for (size_t i = 1; i < ops.size(); ++i) {
                        Node* it = ops[i];
                        if (!it) continue;
                        if (Arr* seq = resolve_arr_expr(it)) {
                            if (seq->elem_is_str && seq->axes.empty() && (seq->akind == 1 || seq->akind == 2)) {
                                if (cur_rw_) cur_rw_->reads.insert(seq->id);
                                code += "  for (const auto& _item : " + arr_expr_cpp(it) + ") if (_item == _sub) return 1ULL;\n";
                                continue;
                            }
                            unsupported(n, "INSIDE_SEQUENCE: expected compatible string operands");
                            return "0ULL";
                        }
                        code += "  if (_sub == (" + gen_str_expr(it) + ")) return 1ULL;\n";
                    }
                    return code + "  return 0ULL;\n}()";
                }
                if (is_real_expr(op(0))) {
                    std::string code = "[&]() -> uint64_t {\n  const double _sub = " + gen_real(op(0)) + ";\n";
                    for (size_t i = 1; i < ops.size(); ++i) {
                        Node* it = ops[i];
                        if (!it) continue;
                        if (it->object_type() == OT::Range) {
                            Node* lo = ref1(it, "Left_expr");
                            Node* hi = ref1(it, "Right_expr");
                            if (!lo && !hi) code += "  return 1ULL;\n";
                            else if (lo && !hi) code += "  if (_sub >= " + gen_real(lo) + ") return 1ULL;\n";
                            else if (!lo && hi) code += "  if (_sub <= " + gen_real(hi) + ") return 1ULL;\n";
                            else code += "  { const double _lo = " + gen_real(lo) + "; const double _hi = " + gen_real(hi) +
                                         "; if (_sub >= _lo && _sub <= _hi) return 1ULL; }\n";
                        } else {
                            code += "  if (_sub == (" + gen_real(it) + ")) return 1ULL;\n";
                        }
                    }
                    return code + "  return 0ULL;\n}()";
                }
                SW sa = self(op(0));
                const uint32_t Wsub = sa.w == 0 ? 1u : sa.w;
                if (Wsub > 64) any_wide_ = true;
                std::string code = "[&]() -> uint64_t {\n  const auto _sub = " + gen(op(0), Wsub, sa.s) + ";\n";
                for (size_t i = 1; i < ops.size(); ++i) {
                    Node* it = ops[i];
                    if (!it) continue;
                    if (it->object_type() == OT::Range) {
                        Node* lo = ref1(it, "Left_expr");
                        Node* hi = ref1(it, "Right_expr");
                        auto emit_bound = [&](Node* bnode, bool is_lo) {
                            SW sb = self(bnode);
                            const uint32_t Wb = std::max(Wsub, sb.w);
                            const bool Sb = sa.s && sb.s;
                            if (Wb > 64) any_wide_ = true;
                            const std::string sx = fit("_sub", Wsub, Sb, Wb);
                            const std::string bx = gen(bnode, Wb, Sb);
                            if (Wb > 64) {
                                return std::string("(") + sx + ")." + (Sb ? "s" : "u") + (is_lo ? "ge(" : "le(") + bx + ")";
                            }
                            if (Sb) {
                                return std::string("(vsim_sext(") + sx + ", " + std::to_string(Wb) + ") " +
                                       (is_lo ? ">=" : "<=") + " vsim_sext(" + bx + ", " + std::to_string(Wb) + "))";
                            }
                            return std::string("(") + sx + (is_lo ? " >= " : " <= ") + bx + ")";
                        };
                        if (!lo && !hi) code += "  return 1ULL;\n";
                        else if (lo && !hi) code += "  if (" + emit_bound(lo, true) + ") return 1ULL;\n";
                        else if (!lo && hi) code += "  if (" + emit_bound(hi, false) + ") return 1ULL;\n";
                        else code += "  if (" + emit_bound(lo, true) + " && " + emit_bound(hi, false) + ") return 1ULL;\n";
                    } else if (Arr* seq = resolve_arr_expr(it)) {
                        if (!membership_source(seq)) {
                            unsupported(n, "INSIDE_SEQUENCE: expected compatible integral or string operands");
                            return "0ULL";
                        }
                        if (cur_rw_) cur_rw_->reads.insert(seq->id);
                        const uint32_t Wc = std::max(Wsub, seq->ew);
                        const bool Sc = sa.s && seq->esgn;
                        if (Wc > 64) any_wide_ = true;
                        const std::string sx = fit("_sub", Wsub, Sc, Wc);
                        const std::string item_bits = fit(and_mask("static_cast<uint64_t>(_item)", seq->ew), seq->ew, Sc, Wc);
                        code += "  for (const auto& _item : " + arr_expr_cpp(it) + ") if (" + sx + " == " + item_bits + ") return 1ULL;\n";
                    } else {
                        SW si = self(it);
                        const uint32_t Wc = std::max(Wsub, si.w);
                        const bool Sc = sa.s && si.s;
                        if (Wc > 64) any_wide_ = true;
                        const std::string sx = fit("_sub", Wsub, Sc, Wc);
                        std::string wild = emit_wild_const_eq(sx, it, Wc, Sc, false);
                        if (!wild.empty()) code += "  if (" + wild + ") return 1ULL;\n";
                        else code += "  if (" + sx + " == (" + gen(it, Wc, Sc) + ")) return 1ULL;\n";
                    }
                }
                return code + "  return 0ULL;\n}()";
            }
            case V::VpiNotOp: {
                SW a = self(op(0));
                return "static_cast<uint64_t>(!" + nz(gen(op(0), a.w, false), a.w) + ")";
            }
            case V::VpiUnaryAndOp:
            case V::VpiUnaryNandOp:
            case V::VpiUnaryOrOp:
            case V::VpiUnaryNorOp:
            case V::VpiUnaryXorOp:
            case V::VpiUnaryXNorOp: {
                SW a = self(op(0));
                std::string x = gen(op(0), a.w, false);
                if (std::string fast = reduce_concat_fast(t, op(0)); !fast.empty()) return fast;
                const bool wide = a.w > 64;
                std::string all = wide ? "(" + x + ").all()" : "(" + x + " == " + lit(maskv(a.w)) + ")";
                std::string any = nz(x, a.w);
                std::string par = wide ? "(" + x + ").parity()" : "vsim_par(" + x + ")";
                switch (t) {
                    case V::VpiUnaryAndOp: return "static_cast<uint64_t>(" + all + ")";
                    case V::VpiUnaryNandOp: return "static_cast<uint64_t>(!" + all + ")";
                    case V::VpiUnaryOrOp: return "static_cast<uint64_t>(" + any + ")";
                    case V::VpiUnaryNorOp: return "static_cast<uint64_t>(!" + any + ")";
                    case V::VpiUnaryXorOp: return "static_cast<uint64_t>(" + par + ")";
                    default: return "static_cast<uint64_t>(" + par + " ^ 1)";
                }
            }
            case V::VpiEqOp:
            case V::VpiNeqOp:
            case V::VpiCaseEqOp:
            case V::VpiCaseNeqOp:
            case V::VpiWildEqOp:
            case V::VpiWildNeqOp:
            case V::VpiGtOp:
            case V::VpiGeOp:
            case V::VpiLtOp:
            case V::VpiLeOp: {
                if (auto comparison = positional_comparison(n, op(0), op(1), false,
                        t == V::VpiEqOp || t == V::VpiNeqOp || t == V::VpiCaseEqOp || t == V::VpiCaseNeqOp,
                        t == V::VpiNeqOp || t == V::VpiCaseNeqOp,
                        t == V::VpiCaseEqOp || t == V::VpiCaseNeqOp); !comparison.empty())
                    return comparison;
                // Compare the whole mapping before scalar, string or class
                // lowering can substitute a scalar for a container operand.
                Arr* left = resolve_arr_expr(op(0));
                Arr* right = resolve_arr_expr(op(1));
                if ((left && left->akind == 3) || (right && right->akind == 3)) {
                    const bool ne = t == V::VpiNeqOp || t == V::VpiCaseNeqOp;
                    if ((!ne && t != V::VpiEqOp && t != V::VpiCaseEqOp) ||
                        !left || !right || left->akind != 3 || right->akind != 3 ||
                        left->key_cls != right->key_cls || left->assoc_str_key != right->assoc_str_key ||
                        left->key_width != right->key_width || left->key_signed != right->key_signed ||
                        left->elem_cls != right->elem_cls || left->elem_is_str != right->elem_is_str ||
                        left->ew != right->ew || left->esgn != right->esgn ||
                        (left->ew > 64 && !left->elem_is_str && !left->elem_cls)) {
                        unsupported(n, "unsupported or incompatible associative array comparison");
                        return "0ULL";
                    }
                    if (cur_rw_) {
                        cur_rw_->reads.insert(left->id);
                        cur_rw_->reads.insert(right->id);
                    }
                    return "static_cast<uint64_t>((" + arr_expr_cpp(op(0)) + ") " +
                           (ne ? "!=" : "==") + " (" + arr_expr_cpp(op(1)) + "))";
                }
                if ((t == V::VpiEqOp || t == V::VpiNeqOp || t == V::VpiCaseEqOp || t == V::VpiCaseNeqOp) &&
                    (is_event_expr(op(0)) || is_event_expr(op(1)))) {
                    const bool neq = t == V::VpiNeqOp || t == V::VpiCaseNeqOp;
                    return "static_cast<uint64_t>((" + gen_event_expr(op(0)) + ") " + (neq ? "!=" : "==") + " (" + gen_event_expr(op(1)) + "))";
                }
                if ((t == V::VpiEqOp || t == V::VpiNeqOp || t == V::VpiCaseEqOp || t == V::VpiCaseNeqOp) &&
                    (is_null_node(op(0)) != is_null_node(op(1))) && !infer_cls(op(0)) && !infer_cls(op(1)) &&
                    !is_str_expr(op(0)) && !is_str_expr(op(1))) {
                    // chandle compared against `null`: chandles are modeled as integers, null is 0.
                    const bool neq = t == V::VpiNeqOp || t == V::VpiCaseNeqOp;
                    Node* v = is_null_node(op(0)) ? op(1) : op(0);
                    SW vs = self(v);
                    return std::string("(static_cast<uint64_t>(") + gen(v, std::max<uint32_t>(vs.w, 1), false) + ") " + (neq ? "!=" : "==") + " 0ULL ? 1ULL : 0ULL)";
                }
                if ((t==V::VpiGeOp || t==V::VpiGtOp || t==V::VpiLeOp || t==V::VpiLtOp) &&
                    (infer_cls(op(0)) || infer_cls(op(1)))) {
                    unsupported(n,"CLASS_HANDLE_ORDER: select an integral member before ordering class handles");
                    return "0ULL";
                }
                if ((t == V::VpiEqOp || t == V::VpiNeqOp || t == V::VpiCaseEqOp || t == V::VpiCaseNeqOp) &&
                    (infer_cls(op(0)) || infer_cls(op(1)) || is_null_node(op(0)) || is_null_node(op(1)))) {
                    const bool neq = t == V::VpiNeqOp || t == V::VpiCaseNeqOp;
                    return "static_cast<uint64_t>((" + gen_cls_expr(op(0)) + ") " + (neq ? "!=" : "==") + " (" + gen_cls_expr(op(1)) + "))";
                }
                if (is_str_expr(op(0)) || is_str_expr(op(1))) {
                    const char* cmp = "==";
                    switch (t) {
                        case V::VpiEqOp: case V::VpiCaseEqOp: case V::VpiWildEqOp: cmp = "=="; break;
                        case V::VpiNeqOp: case V::VpiCaseNeqOp: case V::VpiWildNeqOp: cmp = "!="; break;
                        case V::VpiGtOp: cmp = ">"; break;
                        case V::VpiGeOp: cmp = ">="; break;
                        case V::VpiLtOp: cmp = "<"; break;
                        default: cmp = "<="; break;
                    }
                    return "static_cast<uint64_t>((" + gen_str_expr(op(0)) + ") " + cmp + " (" + gen_str_expr(op(1)) + "))";
                }
                SW a = self(op(0)), b = self(op(1));
                uint32_t Wc = std::max(a.w, b.w);
                bool Sc = a.s && b.s;
                std::string x = gen(op(0), Wc, Sc);
                const bool rel = t == V::VpiGtOp || t == V::VpiGeOp || t == V::VpiLtOp || t == V::VpiLeOp;
                const bool neq = t == V::VpiNeqOp || t == V::VpiCaseNeqOp || t == V::VpiWildNeqOp;
                if (t == V::VpiWildEqOp || t == V::VpiWildNeqOp) {
                    std::string wild = emit_wild_const_eq(x, op(1), Wc, Sc, neq);
                    if (!wild.empty()) return "static_cast<uint64_t>(" + wild + ")";
                }
                std::string y = gen(op(1), Wc, Sc);
                if (Wc > 64) {
                    if (!rel) return std::string("static_cast<uint64_t>(") + (neq ? "!(" : "(") + x + " == " + y + "))";
                    const char* f = t == V::VpiGtOp ? "gt" : t == V::VpiGeOp ? "ge" : t == V::VpiLtOp ? "lt" : "le";
                    return std::string("static_cast<uint64_t>((") + x + ")." + (Sc ? "s" : "u") + f + "(" + y + "))";
                }
                const char* cmp = "==";
                switch (t) {
                    case V::VpiEqOp: case V::VpiCaseEqOp: case V::VpiWildEqOp: cmp = "=="; break;
                    case V::VpiNeqOp: case V::VpiCaseNeqOp: case V::VpiWildNeqOp: cmp = "!="; break;
                    case V::VpiGtOp: cmp = ">"; break;
                    case V::VpiGeOp: cmp = ">="; break;
                    case V::VpiLtOp: cmp = "<"; break;
                    default: cmp = "<="; break;
                }
                if (Sc && rel) {
                    return std::string("static_cast<uint64_t>(vsim_sext(") + x + ", " + std::to_string(Wc) + ") " + cmp + " vsim_sext(" + y + ", " +
                           std::to_string(Wc) + "))";
                }
                return "static_cast<uint64_t>(" + x + " " + cmp + " " + y + ")";
            }
            case V::VpiImplyOp: {
                // Logical implication short-circuits when LHS is false.
                SW a = self(op(0)), b = self(op(1));
                return "static_cast<uint64_t>(!" + nz(gen(op(0), a.w, false), a.w) + " || " +
                       nz(gen(op(1), b.w, false), b.w) + ")";
            }
            case V::VpiIffOp: {
                // Logical equivalence compares truth values, not bit patterns.
                SW a = self(op(0)), b = self(op(1));
                return "static_cast<uint64_t>(static_cast<bool>(" + nz(gen(op(0), a.w, false), a.w) +
                       ") == static_cast<bool>(" + nz(gen(op(1), b.w, false), b.w) + "))";
            }
            case V::VpiLogAndOp:
            case V::VpiLogOrOp: {
                SW a = self(op(0)), b = self(op(1));
                return "static_cast<uint64_t>(" + nz(gen(op(0), a.w, false), a.w) + (t == V::VpiLogAndOp ? " && " : " || ") +
                       nz(gen(op(1), b.w, false), b.w) + ")";
            }
            case V::VpiStreamLROp:
                if (is_unpacked_stream(n)) return gen_unpacked_stream_expr(n, sw, false);
                [[fallthrough]];
            case V::VpiConcatOp: {
                std::vector<std::pair<std::string, uint32_t>> parts;
                uint64_t total = 0;
                for (Node* o : ops) {
                    uint32_t w = self_concat_w(o);
                    if (w == 0) continue;
                    parts.emplace_back(gen(o, w, false), w);
                    total += w;
                }
                if (total == 0) return "0ULL";
                if (total <= 64) {
                    std::string code;
                    uint32_t shift = 0;
                    for (size_t i = parts.size(); i-- > 0;) {
                        std::string term = shift ? "(" + parts[i].first + " << " + std::to_string(shift) + ")" : parts[i].first;
                        code = code.empty() ? term : code + " | " + term;
                        shift += parts[i].second;
                    }
                    return "(" + code + ")";
                }
                std::string code = ty(static_cast<uint32_t>(total)) + "::zero()";
                uint32_t shift = 0;
                for (size_t i = parts.size(); i-- > 0;) {
                    code += parts[i].second <= 64
                                ? ".put_u64(" + std::to_string(shift) + ", " + std::to_string(parts[i].second) + ", " + parts[i].first + ")"
                                : ".put_wide(" + std::to_string(shift) + ", " + parts[i].first + ")";
                    shift += parts[i].second;
                }
                return code;
            }
            case V::VpiMultiConcatOp: {
                ConstVal c = parse_const(op(0));
                uint32_t bw = self_concat_w(op(1));
                if (!c.ok || bw == 0) return zeroc(sw.w);
                std::string body = gen(op(1), bw, false);
                uint64_t total = c.v() * bw;
                if (total <= 64) return "vsim_rep(" + body + ", " + std::to_string(bw) + ", " + std::to_string(c.v()) + ")";
                if (bw <= 64) return "vsim_rt::rep_u64<" + std::to_string(total) + ">(" + body + ", " + std::to_string(bw) + ", " + std::to_string(c.v()) + ")";
                return "vsim_rt::rep_wide<" + std::to_string(total) + ">(" + body + ", " + std::to_string(c.v()) + ")";
            }
            case V::VpiStreamRLOp: {
                if (is_unpacked_stream(n)) return gen_unpacked_stream_expr(n, sw, true);
                std::vector<std::pair<std::string, uint32_t>> parts;
                uint64_t total = 0;
                for (Node* o : ops) {
                    uint32_t w = self_concat_w(o);
                    if (w == 0) continue;
                    parts.emplace_back(gen(o, w, false), w);
                    total += w;
                }
                if (total == 0) return "0ULL";
                if (total > kMaxWidth) {
                    err("streaming concatenation exceeds kMaxWidth");
                    return zeroc(sw.w);
                }
                std::string cat;
                if (total <= 64) {
                    uint32_t shift = 0;
                    for (size_t i = parts.size(); i-- > 0;) {
                        std::string term = shift ? "(" + parts[i].first + " << " + std::to_string(shift) + ")" : parts[i].first;
                        cat = cat.empty() ? term : cat + " | " + term;
                        shift += parts[i].second;
                    }
                    cat = "(" + cat + ")";
                } else {
                    any_wide_ = true;
                    cat = ty(static_cast<uint32_t>(total)) + "::zero()";
                    uint32_t shift = 0;
                    for (size_t i = parts.size(); i-- > 0;) {
                        cat += parts[i].second <= 64
                                   ? ".put_u64(" + std::to_string(shift) + ", " + std::to_string(parts[i].second) + ", " + parts[i].first + ")"
                                   : ".put_wide(" + std::to_string(shift) + ", " + parts[i].first + ")";
                        shift += parts[i].second;
                    }
                }
                const int64_t sw_raw = n->get_field_int("VpiSize");
                const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
                return (total > 64 ? "vsim_rt::vsim_stream_rl<" : "vsim_stream_rl_u64<") +
                       std::to_string(total) + ">(" + cat + ", " + std::to_string(sliceW) + "u)";
            }
            case V::VpiPowerOp:
                return gen_power(op(0), op(1), sw.w, sw.s);
            case V::VpiCastOp: {
                SW a = self(op(0));
                int64_t sz = n->get_field_int("VpiSize");
                if (sz > 0) {
                    // Dynamic strings have no fixed packed width. Convert them
                    // directly to the cast width before fitting to the parent.
                    // Going through the scalar expression path loses high bytes.
                    if (sz > 64 && is_str_expr(op(0)))
                        return "vsim_rt::sv_str_to_wide<" + ty(static_cast<uint32_t>(sz)) + ">(" +
                               gen_str_expr(op(0)) + ", " + std::to_string(sz) + ")";
                    uint32_t cw = std::max<uint32_t>(a.w, static_cast<uint32_t>(sz));
                    return fit(gen(op(0), cw, a.s), cw, a.s, static_cast<uint32_t>(sz));
                }
                return gen(op(0), a.w, a.s);
            }
            default:
                return zeroc(sw.w);
        }
    }

    // ---------------- lvalues ----------------
    LV parse_lv(Node* n) {
        LV lv;
        if (!n) {
            err("missing assignment target");
            return lv;
        }
        switch (n->object_type()) {
            case OT::Operation: {
                if (n->get_field_int("VpiOpType") != V::VpiConcatOp) break;
                lv.concat = true;
                uint32_t tot = 0;
                for (Node* o : lst(n, "Operands")) {
                    LV p = parse_lv(o);
                    tot += p.w;
                    lv.parts.push_back(std::move(p));
                }
                lv.w = std::min<uint32_t>(tot, kMaxWidth);
                return lv;
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig) {
                    if (cur_fn_ && cur_fn_->bindings.contains(r.sig)) {
                        unsupported(n, "rebinding virtual interface input");
                        return lv;
                    }
                    lv.sig = r.sig;
                    lv.w = r.sig->w;
                    return lv;
                }
                err("unresolved assignment target '" + n->name() + "'");
                return lv;
            }
            case OT::HierPath: {
                Resolved rp = resolve_path(n);
                if (rp.kind == RK::ArrElemSlice) {
                    lv.arr = rp.arr;
                    lv.idx = as_i64(ref1(rp.sel, "VpiIndex"));
                    lv.slice = true;
                    lv.lo = std::to_string(rp.sl.lo);
                    lv.w = rp.sl.w;
                    return lv;
                }
                if (rp.kind != RK::SigSlice) return lv;
                const Slice& s = rp.sl;
                lv.sig = s.sig;
                lv.slice = true;
                lv.lo = std::to_string(s.lo);
                lv.w = s.w;
                return lv;
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                Node* idx = ref1(n, "VpiIndex");
                if (b.arr) {
                    lv.arr = b.arr;
                    lv.idx = as_i64(idx);
                    lv.w = b.arr->ew;
                    return lv;
                }
                LV sub = lv_of_base(b, n);
                return compose(sub, map_idx(b, as_i64(idx)), 1);
            }
            case OT::PartSelect: {
                Ref b = base_of(n);
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                int64_t lo = map_part_lo(b, static_cast<int64_t>(l.v()), static_cast<int64_t>(r.v()));
                int64_t wd = std::llabs(static_cast<int64_t>(l.v()) - static_cast<int64_t>(r.v())) + 1;
                return compose(lv_of_base(b, n), std::to_string(lo), static_cast<uint32_t>(wd));
            }
            case OT::IndexedPartSelect: {
                Ref b = base_of(n);
                ConstVal w = parse_const(ref1(n, "Width_expr"));
                std::string bx = as_i64(ref1(n, "Base_expr"));
                const bool neg = (n->get_field_int("VpiIndexedPartSelectType") == V::VpiNegIndexed);
                std::string lo;
                if (b.sig && b.sig->has_range && b.sig->left_range < b.sig->right_range) {
                    lo = neg ? ("(static_cast<int64_t>(" + std::to_string(b.sig->right_range) + ") - (" + bx + "))")
                             : ("(static_cast<int64_t>(" + std::to_string(b.sig->right_range) + ") - ((" + bx + ") + " + std::to_string(w.v() - 1) + "))");
                } else if (b.sig && b.sig->has_range && b.sig->left_range > b.sig->right_range && b.sig->right_range != 0) {
                    std::string r0 = "static_cast<int64_t>(" + std::to_string(b.sig->right_range) + ")";
                    lo = neg ? ("((" + bx + " - " + std::to_string(w.v() - 1) + ") - " + r0 + ")") : ("((" + bx + ") - " + r0 + ")");
                } else {
                    lo = neg ? "(" + bx + " - " + std::to_string(w.v() - 1) + ")" : bx;
                }
                return compose(lv_of_base(b, n), lo, static_cast<uint32_t>(w.v()));
            }
            default: {
                Ref r = resolve_actual(n, std::string(), n);
                if (r.sig) {
                    lv.sig = r.sig;
                    lv.w = r.sig->w;
                    return lv;
                }
            }
        }
        err(std::string("unsupported assignment target ") + std::string(n->class_name()));
        return lv;
    }

    LV lv_of_base(const Ref& b, Node* sel) {
        LV lv;
        if (b.sig) {
            lv.sig = b.sig;
            lv.w = b.sig->w;
            return lv;
        }
        if (b.expr) return parse_lv(b.expr);
        err("unresolved select base '" + sel->name() + "' in assignment target");
        return lv;
    }

    static LV compose(LV sub, const std::string& lo, uint32_t w) {
        sub.lo = sub.slice ? "(" + sub.lo + " + " + lo + ")" : lo;
        sub.slice = true;
        sub.w = w;
        return sub;
    }

    std::string tmp() { return "_t" + std::to_string(next_tmp_++); }
    static std::string ind_s(int n) { return std::string(static_cast<size_t>(n) * 2, ' '); }
    void note_write(int id) {
        if (cur_rw_) cur_rw_->writes.insert(id);
    }

    // Stores `val` (type ty(lv.w), already masked to lv.w) into the target.
    void emit_store(const LV& lv, const std::string& val, bool nba, bool comb, std::string& o, int in) {
        const std::string I = ind_s(in);
        if (lv.concat) {
            const std::string cv = tmp();
            o += I + "{ const auto " + cv + " = " + val + ";\n";
            uint32_t off = 0;
            for (size_t i = lv.parts.size(); i-- > 0;) {
                const LV& p = lv.parts[i];
                std::string v = lv.w > 64 ? slice_read(cv, lv.w, std::to_string(off), p.w)
                                          : and_mask(off ? "(" + cv + " >> " + std::to_string(off) + ")" : cv, p.w);
                emit_store(p, v, nba, comb, o, in + 1);
                off += p.w;
            }
            o += I + "}\n";
            return;
        }
        if (lv.sig) {
            Sig* s = lv.sig;
            if (!s->local) note_write(s->id);
            if (nba && !s->local && !comb) s->nba = true;
            const bool shadow = nba && !s->local && !comb;
            const std::string tgt_raw = shadow ? s->shadow : s->cpp;
            const std::string tgt = (cur_cls_ && !s->local) ? ("_g_top->" + tgt_raw) : tgt_raw;
            const bool swide = s->w > 64;
            const std::string T = s->local ? ty(s->w) : stype(s->w);
            std::string nv;
            std::string pre;
            std::string wl;
            std::string written_mask;
            if (!lv.slice) {
                nv = swide ? val : "static_cast<" + T + ">(" + val + ")";
            } else if (swide) {
                const std::string l = tmp();
                pre = I + "const int64_t " + l + " = " + lv.lo + ";\n";
                wl = l;
                nv = lv.w <= 64 ? tgt + ".put_u64(" + l + ", " + std::to_string(lv.w) + ", " + val + ")" : tgt + ".put_wide(" + l + ", " + val + ")";
            } else {
                const std::string l = tmp(), m = tmp();
                written_mask = m;
                pre = I + "const int64_t " + l + " = " + lv.lo + ";\n" + I + "if (" + l + " >= 0 && " + l + " < " + std::to_string(s->w) + ") {\n";
                pre += I + "  const uint64_t " + m + " = (" + lit(maskv(lv.w)) + " << " + l + ") & " + lit(maskv(s->w)) + ";\n";
                nv = "static_cast<" + T + ">((static_cast<uint64_t>(" + tgt + ") & ~" + m + ") | ((" + val + " << " + l + ") & " + m + "))";
            }
            const bool tr = track_ && comb && !s->local;
            const bool fgd = s->forced && !s->local && !in_force_;
            const std::string fzn = std::string(cur_cls_ ? "_g_top->" : "") + "fz" + std::to_string(s->id);
            std::string fpre;
            if (fgd && (swide || s->vkind != 0)) fpre = I + "if (!" + fzn + ") {\n";
            else if (fgd && !shadow) nv = "static_cast<" + T + ">((static_cast<uint64_t>(" + nv + ") & ~" + fzn + ") | (static_cast<uint64_t>(" + std::string(cur_cls_ ? "_g_top->" : "") + "fv" + std::to_string(s->id) + ") & " + fzn + "))";
            std::string body;
            if (tr) {
                const std::string nt = tmp();
                body = "const auto " + nt + " = " + nv + "; if (!(" + tgt + " == " + nt + ")) { " + tgt + " = " + nt + "; " + chg_ + " = true; }";
            } else {
                if (swide && lv.slice) body = tgt + (lv.w <= 64 ? ".set_u64(" + wl + ", " + std::to_string(lv.w) + ", " + val + ");" : ".set_wide(" + wl + ", " + val + ");");
                else body = tgt + " = " + nv + ";";
            }
            // A blocking write changes the visible value only. At commit, merge
            // scheduled bits over the most recent visible value for this slot.
            if (timed_masks_ && shadow) {
                const std::string pending = std::string(cur_cls_ ? "_g_top->" : "") + "_pending" + std::to_string(s->id);
                body += " " + pending + " |= " + (lv.slice ? written_mask : "~0ULL") + ";";
            } else if (!timed_masks_ && !s->local && s->nba && !nba && !comb)
                body += " " + s->shadow + " = " + s->cpp + ";";
            o += fpre;
            if (lv.slice && !swide) {
                o += pre + I + "  " + body + "\n" + I + "}\n";
            } else if (lv.slice) {
                o += pre + I + body + "\n";
            } else {
                o += I + body + "\n";
            }
            if (!fpre.empty()) o += I + "}\n";
            return;
        }
        if (lv.arr) {
            Arr* a = lv.arr;
            note_write(a->id);
            if (nba) a->nba = true;
            const std::string T = stype(a->ew);
            // Invalid fixed-array coordinates suppress only the storage update.
            // Evaluate calls and increments even when no element is selected.
            const std::string staged = tmp();
            const std::string i = tmp();
            o += I + "{ const int64_t " + i + " = (" + lv.idx + ") - (" + std::to_string(a->lo) + "LL);\n";
            o += I + "  const auto " + staged + " = " + val + ";\n";
            // Function copy-out and packed slice updates use the current
            // sequence length. Dynamic containers have no fixed depth.
            const auto extent = (a->akind==1 || a->akind==2)
                ? acc_arr(a)+".size()" : std::to_string(a->depth)+"ULL";
            o += I + "  if (static_cast<uint64_t>(" + i + ") < " + extent + ") {\n";
            if (a->ew > 64) {
                if (lv.slice) {
                    const std::string nt = tmp();
                    o += I + "    " + T + " " + nt + " = " + acc_arr(a) + "[" + i + "];\n";
                    if (lv.w <= 64) o += I + "    " + nt + ".set_u64(" + lv.lo + ", " + std::to_string(lv.w) + ", " + staged + ");\n";
                    else o += I + "    " + nt + ".set_wide(" + lv.lo + ", " + staged + ");\n";
                    if (nba) o += I + "    q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + i + "), " + nt + "});\n";
                    else {
                        if (track_ && comb) o += I + "    if (!(" + acc_arr(a) + "[" + i + "] == " + nt + ")) { " + acc_arr(a) + "[" + i + "] = " + nt + "; " + chg_ + " = true; }\n";
                        else o += I + "    " + acc_arr(a) + "[" + i + "] = " + nt + ";\n";
                    }
                } else {
                    const std::string nt = tmp();
                    o += I + "    const " + T + " " + nt + " = " + staged + ";\n";
                    if (nba) o += I + "    q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + i + "), " + nt + "});\n";
                    else if (track_ && comb) o += I + "    if (!(" + acc_arr(a) + "[" + i + "] == " + nt + ")) { " + acc_arr(a) + "[" + i + "] = " + nt + "; " + chg_ + " = true; }\n";
                    else o += I + "    " + acc_arr(a) + "[" + i + "] = " + nt + ";\n";
                }
                o += I + "  }\n" + I + "}\n";
                return;
            }
            std::string mk = lit(maskv(a->ew)), vv = staged;
            if (lv.slice) {
                const std::string l = tmp();
                o += I + "    const int64_t " + l + " = " + lv.lo + ";\n";
                o += I + "    if (" + l + " >= 0 && " + l + " < " + std::to_string(a->ew) + ") {\n";
                mk = "((" + lit(maskv(lv.w)) + " << " + l + ") & " + lit(maskv(a->ew)) + ")";
                vv = "((" + staged + " << " + l + ") & " + mk + ")";
            }
            const std::string mt = tmp(), vt = tmp();
            o += I + "    const uint64_t " + mt + " = " + mk + "; const uint64_t " + vt + " = " + vv + ";\n";
            if (nba) {
                o += I + "    q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + i + "), " + mt + ", " + vt + "});\n";
            } else if (track_ && comb) {
                const std::string nt = tmp();
                o += I + "    const " + T + " " + nt + " = static_cast<" + T + ">((static_cast<uint64_t>(" + acc_arr(a) + "[" + i + "]) & ~" + mt +
                     ") | " + vt + ");\n";
                o += I + "    if (" + acc_arr(a) + "[" + i + "] != " + nt + ") { " + acc_arr(a) + "[" + i + "] = " + nt + "; " + chg_ + " = true; }\n";
            } else {
                o += I + "    " + acc_arr(a) + "[" + i + "] = static_cast<" + T + ">((static_cast<uint64_t>(" + acc_arr(a) + "[" + i + "]) & ~" + mt + ") | " +
                     vt + ");\n";
            }
            if (lv.slice) o += I + "    }\n";
            o += I + "  }\n" + I + "}\n";
            return;
        }
    }

    // Resolve before emitting any call. A fixed result is copied by value,
    // while sequence destinations can accept either vector or deque results.
    bool emit_array_call(Arr* dst, Node* rhs, const std::string& ac, std::string& o, const std::string& I) {
        if (!rhs || rhs->object_type() != OT::FuncCall || rhs->name().starts_with("__")) return false;
        Fn* rf = resolve_fn(rhs);
        if (!rf || !rf->ret_akind) return false;
        if (!dst->akind) {
            if (!same_fixed_domain(dst, rf->fixed_result)) unsupported(rhs, "incompatible fixed array result");
            else o += I + ac + " = " + gen_self(rhs, self(rhs)) + ";\n";
        } else if (rf->ret_akind <= 2 && dst->akind <= 2) {
            gen_fn(rf);
            o += I + "{ auto _rv = " + gen(rhs, 64, false) + "; " + ac + ".assign(_rv.begin(), _rv.end()); }\n";
        } else unsupported(rhs, "incompatible sequence result");
        return true;
    }

    // new[N] creates fresh default elements even if N has not changed.
    // Evaluate a positional source against the old destination and commit
    // only after truncation or padding. An unrecognized source is an error.
    void emit_dynamic_allocation(Arr* dst, Node* call, const std::string& ac,
                                 std::string& o, const std::string& I) {
        const auto args=lst(call,"Tf_call_args");
        if (dst->akind!=1 || args.empty() || args.size()>2) {
            unsupported(call,"expected a dynamic array, size and optional source");
            return;
        }
        if (cur_rw_) cur_rw_->writes.insert(dst->id);
        const auto extent=as_i64(args.front());
        const auto type="std::vector<"+arr_elem_cpp_type(dst)+">";
        if (args.size()==1) {
            o+=I+ac+" = "+type+"(static_cast<size_t>(std::max<int64_t>(0, "+extent+")));\n";
            return;
        }
        if (auto* src=resolve_arr_expr(args[1])) {
            if (src->akind>1 || !src->axes.empty() || src->elem_cls!=dst->elem_cls ||
                src->elem_is_str!=dst->elem_is_str || src->elem_is_real!=dst->elem_is_real ||
                src->ew!=dst->ew) {
                unsupported(call,"unsupported dynamic array copy source type");
                return;
            }
            if (cur_rw_) cur_rw_->reads.insert(src->id);
            o+=I+"vsim_dyn_resize_copy("+ac+", "+extent+", "+arr_expr_cpp(args[1])+");\n";
            return;
        }
        o+=I+"{ const auto _count=static_cast<size_t>(std::max<int64_t>(0, "+extent+")); "+type+" _fresh;\n";
        if (!(args[1]->object_type()==OT::FuncCall && args[1]->name()=="__empty_queue__") &&
            !emit_sequence_pattern(dst,args[1],"_fresh",o,I+"  "))
            unsupported(call,"expected a compatible array or positional new[] source");
        o+=I+"  _fresh.resize(_count); "+ac+" = std::move(_fresh); }\n";
    }

    // Shared by assignments and static and automatic sequence initializers.
    // Snapshot the source before clearing the result in case the two alias.
    bool emit_projection(Node* rhs, const std::string& ac, std::string& o, const std::string& I) {
        if (!rhs || rhs->object_type() != OT::MethodFuncCall || !ref1(rhs, "With")) return false;
        Node* mp = ref1(rhs, "Prefix");
        const auto& mn = rhs->name();
        if (mp && resolve_arr_expr(mp)) {
            static const std::set<std::string> kQ = {"find", "find_index", "find_first", "find_first_index",
                                                      "find_last", "find_last_index", "min", "max", "unique", "unique_index", "map"};
            Arr* sa = resolve_arr_expr(mp);
            const bool string_index = sa->elem_is_str && sa->akind != 3 &&
                (mn == "find_index" || mn == "find_first_index" || mn == "find_last_index");
            if (kQ.count(mn) && (!sa->elem_is_str || string_index) && !sa->elem_cls) {
                std::string kx; uint32_t kw = 64; bool ks = false;
                if (with_iter_expr(rhs, kx, kw, ks)) {
                    const std::string sc = arr_expr_cpp(mp);
                    const bool idx = mn.find("index") != std::string::npos;
                    const bool assoc = sa->akind == 3;
                    const std::string kt = ks ? "int64_t" : "uint64_t";
                    const std::string key = ks && kw < 64 ? "vsim_sext(static_cast<uint64_t>(" + kx + "), " + std::to_string(kw) + ")"
                                          : ks ? "static_cast<int64_t>(" + kx + ")" : "static_cast<uint64_t>(" + kx + ")";
                    const std::string et = "std::decay_t<decltype(" + ac + "[0])>";
                    std::string loop = assoc
                        ? "for (const auto& _x : _src) { const int64_t _p = static_cast<int64_t>(_x.first); const uint64_t _wp = static_cast<uint64_t>(_p); (void)_wp; const uint64_t _wi = vsim_seq_val(_x); (void)_wi; const " + kt + " _k = " + key + "; BODY }"
                        : "for (size_t _pi = 0; _pi < _src.size(); ++_pi) { const int64_t _p = static_cast<int64_t>(_pi); const uint64_t _wp = static_cast<uint64_t>(_p); (void)_wp; " +
                          (string_index ? std::string("const auto& _wi = _src[_pi]; ") : "const uint64_t _wi = vsim_seq_val(_src[_pi]); ") +
                          "(void)_wi; const " + kt + " _k = " + key + "; BODY }";
                    std::string body, pre, post;
                    const std::string out_v = idx ? "_p" : "_wi";
                    auto push = "{ " + ac + ".push_back(static_cast<" + et + ">(" + out_v + ")); }";
                    if (mn == "map") body = "{ " + ac + ".push_back(static_cast<" + et + ">(static_cast<uint64_t>(_k))); }";
                    else if (mn == "find" || mn == "find_index") body = "if (_k) " + push;
                    else if (mn == "find_first" || mn == "find_first_index") body = "if (_k) { " + push + " break; }";
                    else if (mn == "find_last" || mn == "find_last_index") {
                        pre = idx ? "int64_t _last = 0; " : "uint64_t _last = 0; ";
                        body = "if (_k) { _h = true; _last = " + out_v + "; }";
                        post = "if (_h) " + ac + ".push_back(static_cast<" + et + ">(_last)); ";
                    }
                    else if (mn == "min" || mn == "max") { pre = kt + " _bk{}; uint64_t _bv = 0; "; body = "if (!_h || _k " + std::string(mn == "min" ? "<" : ">") + " _bk) { _h = true; _bk = _k; _bv = _wi; }"; post = "if (_h) " + ac + ".push_back(static_cast<" + et + ">(_bv)); "; }
                    else { pre = "std::vector<" + kt + "> _seen; "; body = "{ bool _d = false; for (auto _s : _seen) if (_s == _k) { _d = true; break; } if (!_d) { _seen.push_back(_k); " + push + " } }"; }
                    const size_t bp = loop.find("BODY");
                    loop = loop.substr(0, bp) + body + loop.substr(bp + 4);
                    o += I + "{ auto _src = " + sc + "; " + ac + ".clear(); bool _h = false; (void)_h; " + pre + loop + " " + post + "}\n";
                    return true;
                }
            }
        }
        return false;
    }

    // Share typed staging between declaration and assignment. Build the
    // replacement first so a self-splice still sees the entire source.
    bool emit_sequence_pattern(Arr* la, Node* rhs, const std::string& ac, std::string& o, const std::string& I) {
        // A replicated assignment pattern contributes N elements. A
        // packed replication with the same operands has no pattern tag.
        if ((la->akind==1 || la->akind==2) && rhs && rhs->object_type()==OT::Operation &&
            rhs->get_field_int("VpiOpType")==V::VpiMultiConcatOp && lst(rhs,"Attributes").size()==1 &&
            lst(rhs,"Attributes").front()->name()=="vfe.pattern.repeat_one") {
            auto ops = lst(rhs, "Operands");
            if (ops.size()==2 && ops[1]->object_type()==OT::Constant && !la->elem_cls &&
                !la->elem_is_str && !la->elem_is_real) {
                auto count = parse_const(ops[0]);
                auto rs = self(ops[1]);
                auto width = std::max(la->ew,rs.w);
                if (count.ok && count.v()>1 && count.v()<=2147483647) {
                    auto value = fit(gen(ops[1],width,rs.s),width,false,la->ew);
                    o += I + ac + ".assign(" + std::to_string(count.v()) + ", static_cast<" +
                         arr_elem_cpp_type(la) + ">(" + value + "));\n";
                    return true;
                }
            }
            unsupported(rhs,"unsupported sequence replication item or count");
            return true;
        }
        // `d = '{1, 2, 3}` / `q = {1, 2, 3}` on dynamic arrays and queues: rebuild from the operand list
        if ((la->akind == 1 || la->akind == 2) && rhs && rhs->object_type() == OT::Operation &&
            (rhs->get_field_int("VpiOpType") == V::VpiAssignmentPatternOp || rhs->get_field_int("VpiOpType") == V::VpiConcatOp)) {
            auto ops = lst(rhs, "Operands");
            bool plain = true;
            for (Node* op : ops) if (op && op->object_type() == OT::Operation && op->get_field_int("VpiOpType") == V::VpiMultiConcatOp) plain = false;
            if (plain) {
                o += I + "{ " + (la->akind == 1 ? "std::vector<" : "std::deque<") + arr_elem_cpp_type(la) + "> _nv;\n";
                for (Node* op : ops) {
                    // Unpacked concatenation splices a sequence, even when empty.
                    // Keep the destination intact until all aliased reads finish.
                    if (rhs->get_field_int("VpiOpType") == V::VpiConcatOp) {
                        if (Arr* src = queue_slice(op)) {
                            if (!slice_compatible(la, src)) unsupported(op, "incompatible queue slice splice");
                            else o += I + "  { const auto _part = " + read_slice(op, src) +
                                "; _nv.insert(_nv.end(), _part.begin(), _part.end()); }\n";
                            continue;
                        }
                        if (Arr* src = resolve_arr_expr(op)) {
                            if ((src->akind != 1 && src->akind != 2) ||
                                src->elem_cls != la->elem_cls || src->elem_is_str != la->elem_is_str ||
                                src->ew != la->ew || src->esgn != la->esgn) {
                                unsupported(op, "unsupported unpacked concatenation domain");
                            } else {
                                if (cur_rw_) cur_rw_->reads.insert(src->id);
                                o += I + "  { const auto& _src = " + arr_expr_cpp(op) +
                                     "; _nv.insert(_nv.end(), _src.begin(), _src.end()); }\n";
                            }
                            continue;
                        }
                    }
                    std::string ev;
                    if (la->elem_is_str) ev = gen_str_expr(op);
                    else if (la->elem_cls) ev = gen_cls_expr(op, la->elem_cls);
                    else {
                        SW rs = self(op);
                        uint32_t W = std::max(la->ew, rs.w);
                        std::string v = fit(gen(op, W, rs.s), W, false, la->ew);
                        ev = la->ew > 64 ? v : ("static_cast<" + arr_elem_cpp_type(la) + ">(" + v + ")");
                    }
                    o += I + "  _nv.push_back(" + ev + ");\n";
                }
                o += I + "  " + ac + " = std::move(_nv); }\n";
                return true;
            }
        }
        return false;
    }

    bool emit_map_value(Arr* la, Node* rhs, const std::string& ac, std::string& o, const std::string& I) {
        if (la->akind == 3 && rhs && rhs->object_type() == OT::FuncCall && rhs->name().rfind("__", 0) != 0) {
            Fn* callee = resolve_fn(rhs);
            if (!callee || !same_map_domain(la, callee->return_map))
                unsupported(rhs, "incompatible associative function result");
            else
                o += I + ac + " = " + gen_self(rhs, self(rhs)) + ";\n";
            return true;
        }
        // Stage the complete pattern before replacing the map so RHS
        // reads can still refer to the old entries and default.
        if (la->akind == 3 && rhs && rhs->object_type() == OT::Operation &&
            (rhs->get_field_int("VpiOpType") == V::VpiAssignmentPatternOp || rhs->get_field_int("VpiOpType") == V::VpiConcatOp)) {
            auto ops = lst(rhs, "Operands");
            o += I + "{ auto& _dst = " + ac + "; " + map_storage(la) + " _next;\n";
            for (size_t oi = 0; oi < ops.size();) {
                Node* key = ops[oi++];
                const bool tagged = key && key->object_type() == OT::TaggedPattern;
                Node* value = tagged ? ref1(key, "Pattern") : oi < ops.size() ? ops[oi++] : nullptr;
                if (!key || !value || (tagged && (key->name() != "default" || oi != ops.size()))) {
                    unsupported(rhs, "malformed associative assignment pattern");
                    break;
                }
                const std::string target = tagged ? ".fallback" : "[" + array_key(la, key) + "]";
                std::string ev;
                if (la->elem_is_str) ev = gen_str_expr(value);
                else if (la->elem_cls) ev = gen_cls_expr(value, la->elem_cls);
                else {
                    SW rs = self(value);
                    uint32_t W = std::max(la->ew, rs.w);
                    std::string v = fit(gen(value, W, rs.s), W, false, la->ew);
                    ev = la->ew > 64 ? v : ("static_cast<" + arr_elem_cpp_type(la) + ">(" + v + ")");
                }
                o += I + "  _next" + target + " = " + ev + ";\n";
            }
            o += I + "  _dst = std::move(_next); }\n";
            return true;
        }
        return false;
    }

    bool is_unpacked_stream(Node* n) {
        if (!n || n->object_type() != OT::Operation) return false;
        const int64_t t = n->get_field_int("VpiOpType");
        if (t != V::VpiStreamLROp && t != V::VpiStreamRLOp) return false;
        if (has_attr(n, "vfe.stream_unpacked.1")) return true;
        for (Node* o : lst(n, "Operands")) {
            if (!o) continue;
            if (o->object_type() == OT::SysFuncCall && o->name() == "vfe.stream.with_range") return true;
            if (resolve_arr_expr(o) || is_str_expr(o) || is_unpacked_stream(o)) return true;
        }
        return false;
    }

    void emit_stream_with_bounds(Node* call, std::string& o, const std::string& I,
                                 std::string& lo_v, std::string& hi_v, std::string& rev_v, bool& explicit_dir) {
        auto args = lst(call, "Tf_call_args");
        lo_v = tmp(); hi_v = tmp(); rev_v = tmp();
        explicit_dir = false;
        if (args.size() == 2) {
            o += I + "const int64_t " + lo_v + " = " + as_i64(args[1]) + ";\n";
            o += I + "const int64_t " + hi_v + " = " + lo_v + ";\n";
            o += I + "const bool " + rev_v + " = false;\n";
            return;
        }
        const auto kc = parse_const(args[1]);
        const int64_t k = kc.ok ? static_cast<int64_t>(kc.v()) : 0;
        const std::string ltmp = tmp(), rtmp = tmp();
        o += I + "const int64_t " + ltmp + " = " + as_i64(args[2]) + ";\n";
        o += I + "const int64_t " + rtmp + " = " + as_i64(args[3]) + ";\n";
        if (k == 1) {
            o += I + "const int64_t " + lo_v + " = " + ltmp + ";\n";
            o += I + "const int64_t " + hi_v + " = " + ltmp + " + (" + rtmp + " > 0 ? " + rtmp + " - 1 : -1);\n";
            o += I + "const bool " + rev_v + " = false;\n";
        } else if (k == 2) {
            o += I + "const int64_t " + lo_v + " = " + ltmp + " - (" + rtmp + " > 0 ? " + rtmp + " - 1 : -1);\n";
            o += I + "const int64_t " + hi_v + " = " + ltmp + ";\n";
            o += I + "const bool " + rev_v + " = false;\n";
        } else {
            explicit_dir = true;
            o += I + "const int64_t " + lo_v + " = std::min(" + ltmp + ", " + rtmp + ");\n";
            o += I + "const int64_t " + hi_v + " = std::max(" + ltmp + ", " + rtmp + ");\n";
            o += I + "const bool " + rev_v + " = (" + ltmp + " > " + rtmp + ");\n";
        }
    }

    void emit_stream_push_elem(Arr* a, const std::string& elem_expr, const std::string& bs,
                               std::string& o, const std::string& I) {
        if (a->elem_is_str) {
            o += I + bs + ".push_str(" + elem_expr + ");\n";
        } else if (a->ew > 64) {
            any_wide_ = true;
            o += I + bs + ".push_words((" + elem_expr + ").w, " + std::to_string(a->ew) + "u);\n";
        } else {
            o += I + bs + ".push_u64(static_cast<uint64_t>(" + elem_expr + "), " + std::to_string(a->ew) + "u);\n";
        }
    }

    bool emit_stream_pack(Node* item, const std::string& bs, std::string& o, const std::string& I) {
        if (!item) return true;
        if (item->object_type() == OT::SysFuncCall && item->name() == "vfe.stream.with_range") {
            auto args = lst(item, "Tf_call_args");
            if (args.empty()) return false;
            Arr* a = resolve_arr_expr(args[0]);
            if (!a || !a->axes.empty() || a->elem_cls || a->elem_is_event || a->akind == 3) return false;
            if (cur_rw_) cur_rw_->reads.insert(a->id);
            o += I + "{\n";
            o += I + "  const auto& _sa = " + arr_expr_cpp(args[0]) + ";\n";
            std::string lo_v, hi_v, rev_v;
            bool explicit_dir = false;
            emit_stream_with_bounds(item, o, I + "  ", lo_v, hi_v, rev_v, explicit_dir);
            const std::string cnt_v = tmp(), step_v = tmp(), idx_v = tmp(), from_hi_v = tmp();
            o += I + "  const int64_t " + cnt_v + " = (" + hi_v + " >= " + lo_v + ") ? (" + hi_v + " - " + lo_v + " + 1) : 0;\n";
            if (explicit_dir) o += I + "  const bool " + from_hi_v + " = " + rev_v + ";\n";
            else o += I + "  const bool " + from_hi_v + " = " + ((a->akind == 0 && a->left > a->right) ? "true" : "false") + ";\n";
            o += I + "  for (int64_t " + step_v + " = 0; " + step_v + " < " + cnt_v + "; ++" + step_v + ") {\n";
            o += I + "    const int64_t " + idx_v + " = " + from_hi_v + " ? (" + hi_v + " - " + step_v + ") : (" + lo_v + " + " + step_v + ");\n";
            if (a->akind == 0) {
                const std::string phys_v = tmp();
                o += I + "    const int64_t " + phys_v + " = " + idx_v + " - " + std::to_string(a->lo) + "LL;\n";
                o += I + "    if (" + phys_v + " >= 0 && static_cast<size_t>(" + phys_v + ") < _sa.size()) {\n";
                emit_stream_push_elem(a, "_sa[static_cast<size_t>(" + phys_v + ")]", bs, o, I + "      ");
                o += I + "    } else if (!" + std::string(a->elem_is_str ? "true" : "false") + ") {\n";
                if (!a->elem_is_str) {
                    if (a->ew > 64) o += I + "      " + bs + ".push_words(nullptr, " + std::to_string(a->ew) + "u);\n";
                    else o += I + "      " + bs + ".push_u64(0ULL, " + std::to_string(a->ew) + "u);\n";
                }
                o += I + "    }\n";
            } else {
                o += I + "    if (" + idx_v + " >= 0 && static_cast<size_t>(" + idx_v + ") < _sa.size()) {\n";
                emit_stream_push_elem(a, "_sa[static_cast<size_t>(" + idx_v + ")]", bs, o, I + "      ");
                o += I + "    } else if (!" + std::string(a->elem_is_str ? "true" : "false") + ") {\n";
                if (!a->elem_is_str) {
                    if (a->ew > 64) o += I + "      " + bs + ".push_words(nullptr, " + std::to_string(a->ew) + "u);\n";
                    else o += I + "      " + bs + ".push_u64(0ULL, " + std::to_string(a->ew) + "u);\n";
                }
                o += I + "    }\n";
            }
            o += I + "  }\n" + I + "}\n";
            return true;
        }
        if (item->object_type() == OT::Operation &&
            (item->get_field_int("VpiOpType") == V::VpiStreamLROp || item->get_field_int("VpiOpType") == V::VpiStreamRLOp)) {
            const int64_t sw_raw = item->get_field_int("VpiSize");
            const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
            const std::string sub = tmp();
            o += I + "{\n" + I + "  vsim_rt::VBitStream " + sub + ";\n";
            for (Node* ch : lst(item, "Operands")) {
                if (!emit_stream_pack(ch, sub, o, I + "  ")) return false;
            }
            if (item->get_field_int("VpiOpType") == V::VpiStreamRLOp)
                o += I + "  " + sub + ".reverse_slices(" + std::to_string(sliceW) + "u);\n";
            o += I + "  " + bs + ".bits.insert(" + bs + ".bits.end(), " + sub + ".bits.begin(), " + sub + ".bits.end());\n";
            o += I + "}\n";
            return true;
        }
        if (Arr* a = resolve_arr_expr(item)) {
            if (!a->axes.empty() || a->elem_cls || a->elem_is_event) return false;
            if (cur_rw_) cur_rw_->reads.insert(a->id);
            o += I + "{\n";
            o += I + "  const auto& _sa = " + arr_expr_cpp(item) + ";\n";
            if (a->akind == 3) {
                o += I + "  for (const auto& _kv : _sa) {\n";
                emit_stream_push_elem(a, "_kv.second", bs, o, I + "    ");
                o += I + "  }\n";
            } else if (a->akind == 0 && a->left > a->right) {
                o += I + "  for (size_t _i = _sa.size(); _i-- > 0;) {\n";
                emit_stream_push_elem(a, "_sa[_i]", bs, o, I + "    ");
                o += I + "  }\n";
            } else {
                o += I + "  for (size_t _i = 0; _i < _sa.size(); ++_i) {\n";
                emit_stream_push_elem(a, "_sa[_i]", bs, o, I + "    ");
                o += I + "  }\n";
            }
            o += I + "}\n";
            return true;
        }
        if (is_str_expr(item)) {
            o += I + bs + ".push_str(" + gen_str_expr(item) + ");\n";
            return true;
        }
        SW sw = self(item);
        if (item->object_type() == OT::Constant) {
            ConstVal cv = parse_const(item);
            if (cv.ok && cv.w == 0) return true;
        }
        if (sw.w == 0) return true;
        if (sw.w > 64) {
            any_wide_ = true;
            const std::string wt = tmp();
            o += I + "{ const auto " + wt + " = " + gen(item, sw.w, false) + "; " +
                 bs + ".push_words(" + wt + ".w, " + std::to_string(sw.w) + "u); }\n";
        } else {
            o += I + bs + ".push_u64(static_cast<uint64_t>(" + gen(item, sw.w, false) + "), " + std::to_string(sw.w) + "u);\n";
        }
        return true;
    }

    void emit_stream_pop_elem(Arr* a, const std::string& elem_dst, const std::string& bs, const std::string& pos,
                              std::string& o, const std::string& I) {
        if (a->elem_is_str) {
            const std::string st = tmp(), ch = tmp();
            o += I + "{ std::string " + st + "; while (" + pos + " + 8u <= " + bs + ".size()) { "
                 "const char " + ch + " = static_cast<char>(" + bs + ".pop_u64(8u, " + pos + ")); "
                 "if (" + ch + " == '\\0') break; " + st + ".push_back(" + ch + "); } " + elem_dst + " = std::move(" + st + "); }\n";
        } else if (a->ew > 64) {
            any_wide_ = true;
            const std::string wt = tmp();
            o += I + "{ " + ty(a->ew) + " " + wt + "{}; " + bs + ".pop_words(" + wt + ".w, " +
                 std::to_string(a->ew) + "u, " + pos + "); " + elem_dst + " = " + wt + "; }\n";
        } else {
            o += I + elem_dst + " = static_cast<" + arr_elem_cpp_type(a) + ">(" + bs + ".pop_u64(" +
                 std::to_string(a->ew) + "u, " + pos + "));\n";
        }
    }

    bool emit_stream_unpack(Node* item, const std::string& bs, const std::string& pos,
                            std::string& o, const std::string& I, bool greedy_dyn) {
        if (!item) return false;
        if (item->object_type() == OT::SysFuncCall && item->name() == "vfe.stream.with_range") {
            auto args = lst(item, "Tf_call_args");
            if (args.empty()) return false;
            Arr* a = resolve_arr_expr(args[0]);
            if (!a || !a->axes.empty() || a->elem_cls || a->elem_is_event || a->akind == 3) return false;
            if (cur_rw_) cur_rw_->writes.insert(a->id);
            o += I + "{\n";
            o += I + "  auto& _da = " + arr_expr_cpp(args[0]) + ";\n";
            std::string lo_v, hi_v, rev_v;
            bool explicit_dir = false;
            emit_stream_with_bounds(item, o, I + "  ", lo_v, hi_v, rev_v, explicit_dir);
            if (a->akind == 1 || a->akind == 2) {
                o += I + "  if (" + hi_v + " >= 0 && static_cast<size_t>(" + hi_v + ") >= _da.size()) _da.resize(static_cast<size_t>(" + hi_v + ") + 1u);\n";
            }
            const std::string cnt_v = tmp(), step_v = tmp(), idx_v = tmp(), from_hi_v = tmp();
            o += I + "  const int64_t " + cnt_v + " = (" + hi_v + " >= " + lo_v + ") ? (" + hi_v + " - " + lo_v + " + 1) : 0;\n";
            if (explicit_dir) o += I + "  const bool " + from_hi_v + " = " + rev_v + ";\n";
            else o += I + "  const bool " + from_hi_v + " = " + ((a->akind == 0 && a->left > a->right) ? "true" : "false") + ";\n";
            o += I + "  for (int64_t " + step_v + " = 0; " + step_v + " < " + cnt_v + "; ++" + step_v + ") {\n";
            o += I + "    const int64_t " + idx_v + " = " + from_hi_v + " ? (" + hi_v + " - " + step_v + ") : (" + lo_v + " + " + step_v + ");\n";
            const std::string slot_v = tmp();
            if (a->akind == 0) {
                o += I + "    const int64_t " + slot_v + " = " + idx_v + " - " + std::to_string(a->lo) + "LL;\n";
            } else {
                o += I + "    const int64_t " + slot_v + " = " + idx_v + ";\n";
            }
            o += I + "    if (" + slot_v + " >= 0 && static_cast<size_t>(" + slot_v + ") < _da.size()) {\n";
            emit_stream_pop_elem(a, "_da[static_cast<size_t>(" + slot_v + ")]", bs, pos, o, I + "      ");
            o += I + "    } else { " + pos + " += " + std::to_string(a->ew) + "u; }\n";
            o += I + "  }\n" + I + "}\n";
            return true;
        }
        if (Arr* a = resolve_arr_expr(item)) {
            if (!a->axes.empty() || a->elem_cls || a->elem_is_event || a->akind == 3) return false;
            if (cur_rw_) cur_rw_->writes.insert(a->id);
            o += I + "{\n";
            o += I + "  auto& _da = " + arr_expr_cpp(item) + ";\n";
            if (a->akind == 1 || a->akind == 2) {
                if (greedy_dyn) {
                    o += I + "  const size_t _rem = (" + bs + ".size() > " + pos + ") ? (" + bs + ".size() - " + pos + ") : 0u;\n";
                    o += I + "  _da.resize(_rem / " + std::to_string(a->ew) + "u);\n";
                } else {
                    o += I + "  if (_da.empty()) {\n";
                    o += I + "    const size_t _rem = (" + bs + ".size() > " + pos + ") ? (" + bs + ".size() - " + pos + ") : 0u;\n";
                    o += I + "    _da.resize(_rem / " + std::to_string(a->ew) + "u);\n";
                    o += I + "  }\n";
                }
            }
            if (a->akind == 0 && a->left > a->right) {
                o += I + "  for (size_t _i = _da.size(); _i-- > 0;) {\n";
                emit_stream_pop_elem(a, "_da[_i]", bs, pos, o, I + "    ");
                o += I + "  }\n";
            } else {
                o += I + "  for (size_t _i = 0; _i < _da.size(); ++_i) {\n";
                emit_stream_pop_elem(a, "_da[_i]", bs, pos, o, I + "    ");
                o += I + "  }\n";
            }
            o += I + "}\n";
            return true;
        }
        if (is_str_expr(item)) {
            std::string dst;
            if (item->object_type() == OT::RefObj) {
                Ref lr = resolve_ref(item);
                if (lr.sig && lr.sig->vkind == 2) {
                    if (!lr.sig->local && cur_rw_) cur_rw_->writes.insert(lr.sig->id);
                    dst = rd_raw(lr.sig);
                }
            } else if (item->object_type() == OT::HierPath) {
                ClsAccess ca = resolve_cls_hier(item);
                if (ca.ok && ca.field_sig && ca.field_sig->vkind == 2) dst = ca.expr;
            }
            if (dst.empty()) return false;
            o += I + "{ std::string _ds; while (" + pos + " + 8u <= " + bs + ".size()) "
                 "_ds.push_back(static_cast<char>(" + bs + ".pop_u64(8u, " + pos + "))); " +
                 dst + " = std::move(_ds); }\n";
            return true;
        }
        if (item->object_type() == OT::HierPath) {
            ClsAccess ca = resolve_cls_hier(item);
            if (ca.ok && ca.field_sig && !ca.is_slice) {
                const uint32_t fw = ca.field_sig->w;
                if (fw <= 64) {
                    o += I + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" +
                         and_mask(bs + ".pop_u64(" + std::to_string(fw) + "u, " + pos + ")", fw) + ");\n";
                } else {
                    any_wide_ = true;
                    const std::string wt = tmp();
                    o += I + "{ " + ty(fw) + " " + wt + "{}; " + bs + ".pop_words(" + wt + ".w, " +
                         std::to_string(fw) + "u, " + pos + "); " + ca.expr + " = " + wt + "; }\n";
                }
                return true;
            }
        }
        LV lv = parse_lv(item);
        if (!lv.sig && !lv.arr && !lv.concat) return false;
        if (lv.w > 64) {
            any_wide_ = true;
            const std::string wt = tmp();
            o += I + "{\n" + I + "  " + ty(lv.w) + " " + wt + "{};\n";
            o += I + "  " + bs + ".pop_words(" + wt + ".w, " + std::to_string(lv.w) + "u, " + pos + ");\n";
            emit_store(lv, wt, false, false, o, in_depth_guess(I) + 1);
            o += I + "}\n";
        } else {
            const std::string vt = tmp();
            o += I + "{ const uint64_t " + vt + " = " + bs + ".pop_u64(" + std::to_string(lv.w) + "u, " + pos + ");\n";
            emit_store(lv, vt, false, false, o, in_depth_guess(I) + 1);
            o += I + "}\n";
        }
        return true;
    }

    static int in_depth_guess(const std::string& I) { return static_cast<int>(I.size() / 2); }

    bool emit_stream_to_arr(Arr* dst, const std::string& ac, Node* rhs, std::string& o, const std::string& I) {
        if (!dst || !rhs || rhs->object_type() != OT::Operation) return false;
        const int64_t rop = rhs->get_field_int("VpiOpType");
        if (rop != V::VpiStreamLROp && rop != V::VpiStreamRLOp) return false;
        if (!dst->axes.empty() || dst->elem_cls || dst->elem_is_event || dst->akind == 3) {
            unsupported(rhs, "streaming into incompatible unpacked array");
            return true;
        }
        if (!compat()) {
            unsupported(rhs, "unpacked streaming requires compatible runtime");
            return true;
        }
        if (cur_rw_) cur_rw_->writes.insert(dst->id);
        const int64_t sw_raw = rhs->get_field_int("VpiSize");
        const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
        o += I + "{\n" + I + "  vsim_rt::VBitStream _bs;\n";
        for (Node* ch : lst(rhs, "Operands")) {
            if (!emit_stream_pack(ch, "_bs", o, I + "  ")) {
                unsupported(ch, "unsupported streaming source operand");
                o += I + "}\n";
                return true;
            }
        }
        if (rop == V::VpiStreamRLOp)
            o += I + "  _bs.reverse_slices(" + std::to_string(sliceW) + "u);\n";
        o += I + "  size_t _pos = 0;\n";
        o += I + "  auto& _da = " + ac + ";\n";
        if (dst->akind == 1 || dst->akind == 2) {
            o += I + "  _da.resize(_bs.size() / " + std::to_string(dst->ew) + "u);\n";
        }
        if (dst->akind == 0 && dst->left > dst->right) {
            o += I + "  for (size_t _i = _da.size(); _i-- > 0;) {\n";
            emit_stream_pop_elem(dst, "_da[_i]", "_bs", "_pos", o, I + "    ");
            o += I + "  }\n";
        } else {
            o += I + "  for (size_t _i = 0; _i < _da.size(); ++_i) {\n";
            emit_stream_pop_elem(dst, "_da[_i]", "_bs", "_pos", o, I + "    ");
            o += I + "  }\n";
        }
        o += I + "}\n";
        return true;
    }

    std::string gen_unpacked_stream_expr(Node* n, SW sw, bool reverse, bool exact_target_w = false) {
        if (!compat()) {
            unsupported(n, "unpacked streaming requires compatible runtime");
            return zeroc(sw.w);
        }
        const int64_t sw_raw = n->get_field_int("VpiSize");
        const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
        const uint32_t W = sw.w ? sw.w : 1u;
        if (W > 64) any_wide_ = true;
        const std::string rty = W <= 64 ? "uint64_t" : ty(W);
        std::string body = "  vsim_rt::VBitStream _bs;\n";
        for (Node* o : lst(n, "Operands")) {
            if (!emit_stream_pack(o, "_bs", body, "  ")) {
                unsupported(o, "unsupported streaming operand");
                return zeroc(W);
            }
        }
        if (reverse) body += "  _bs.reverse_slices(" + std::to_string(sliceW) + "u);\n";
        body += "  size_t _pos = 0;\n";
        if (W <= 64) {
            if (exact_target_w)
                body += "  return _bs.pop_u64(" + std::to_string(W) + "u, _pos);\n";
            else
                body += "  return _bs.pop_u64(static_cast<uint32_t>(std::min<size_t>(_bs.size(), " +
                        std::to_string(W) + "u)), _pos);\n";
        } else {
            body += "  " + rty + " _rv{};\n";
            body += "  _bs.pop_words(_rv.w, " + std::to_string(W) + "u, _pos);\n";
            body += "  return _rv;\n";
        }
        return "[&]() -> " + rty + " {\n" + body + "}()";
    }

    void gen_assign(Node* lhs, Node* rhs, bool blocking, bool comb, std::string& o, int in, Node* lscope, Node* rscope) {
        Node* save = cur_scope_;
        const std::string I = ind_s(in);
        cur_scope_ = lscope;
        if (Arr* a = queue_slice(lhs)) {
            if (!blocking) unsupported(lhs, "nonblocking queue slice store");
            else assign_slice(lhs, a, rhs, rscope, o, I);
            cur_scope_ = save;
            return;
        }
        // 1. Class handle assignment (`c = new(...)`, `c = null`, `c = d`, `c.sub = new(...)`)
        if (Cls* lcls = infer_cls(lhs)) {
            cur_scope_ = rscope;
            std::string rhse = gen_cls_expr(rhs, lcls);
            cur_scope_ = lscope;
            o += I + class_store(lhs, rhse) + "\n";
            cur_scope_ = save;
            return;
        }
        // 1c. Named event assignment (`e1 = e2`, `e = null`, `arr[i] = e`)
        if (is_event_expr(lhs)) {
            cur_scope_ = rscope;
            std::string rhse = gen_event_expr(rhs);
            cur_scope_ = lscope;
            Sig dummy_ev;
            dummy_ev.vkind = 5;
            o += I + copy_object_output(lhs, &dummy_ev, rhse) + "\n";
            cur_scope_ = save;
            return;
        }
        // 1b. String character store (`s[i] = "x"`, IEEE 1800 §6.16): out-of-range or NUL stores are ignored.
        if (lhs && lhs->object_type() == OT::BitSelect && blocking) {
            Ref sb = base_of(lhs);
            if (sb.sig && sb.sig->vkind == 2 && !sb.arr) {
                std::string sref = sb.sig->local ? sb.sig->cpp : ((cur_cls_ ? "_g_top->" : "") + sb.sig->cpp);
                cur_scope_ = rscope;
                SW rs = self(rhs);
                std::string idx = as_i64(ref1(lhs, "VpiIndex"));
                std::string ch = "static_cast<char>(" + gen(rhs, std::max<uint32_t>(rs.w, 8), false) + ")";
                o += I + "{ const int64_t _ci = " + idx + "; const char _cc = " + ch + "; if (_cc != 0 && _ci >= 0 && static_cast<size_t>(_ci) < " + sref + ".size()) " + sref + "[static_cast<size_t>(_ci)] = _cc; }\n";
                cur_scope_ = save;
                return;
            }
        }
        // 2. Class member field assignment (`c.x = v`, `this.x = v`)
        if (lhs && lhs->object_type() == OT::HierPath) {
            ClsAccess ca = resolve_cls_hier(lhs);
            if (ca.ok && ca.is_slice) {
                // c.p.fst = v : read-modify-write of the bit slice inside the class field
                cur_scope_ = rscope;
                SW rs = self(rhs);
                const uint32_t FW = ca.field_sig->w;
                const uint32_t W = std::max({rs.w, ca.slice_w, 1u});
                if (FW > 64) {
                    const std::string v = fit(gen(rhs, W, rs.s), W, false, ca.slice_w);
                    o += I + ca.expr + " = (" + ca.expr + ").put_bits(" + std::to_string(ca.slice_lo) + ", " + std::to_string(ca.slice_w) + ", " + (ca.slice_w > 64 ? "(" + v + ").low64()" : v) + ");\n";
                } else {
                    const std::string v = fit(gen(rhs, W, rs.s), W, false, ca.slice_w);
                    const uint64_t m = maskv(ca.slice_w) << ca.slice_lo;
                    o += I + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">((static_cast<uint64_t>(" + ca.expr + ") & ~" + lit(m) + ") | ((static_cast<uint64_t>(" + v + ") << " + std::to_string(ca.slice_lo) + ") & " + lit(m) + "));\n";
                }
                cur_scope_ = save;
                return;
            }
            if (ca.ok && ca.field_sig) {
                cur_scope_ = rscope;
                if (ca.field_sig->vkind == 5) {
                    o += I + ca.expr + " = " + gen_event_expr(rhs) + ";\n";
                    cur_scope_ = save;
                    return;
                }
                if (ca.field_sig->vkind == 1) {
                    o += I + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" +
                         real_store_expr(ca.field_sig->is_shortreal, gen_real(rhs)) + ");\n";
                    cur_scope_ = save;
                    return;
                }
                if (ca.field_sig->vkind == 2) {
                    o += I + ca.expr + " = " + gen_str_expr(rhs) + ";\n";
                    cur_scope_ = save;
                    return;
                }
                SW rs = self(rhs);
                uint32_t W = std::max(ca.field_sig->w, rs.w);
                std::string v = fit(gen(rhs, W, rs.s), W, false, ca.field_sig->w);
                o += I + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" + v + ");\n";
                cur_scope_ = save;
                return;
            }
        }
        // 2b. String variable assignment (`s = "..."`, `s = $sformatf(...)`, `s = {a, b}`)
        if (lhs && lhs->object_type() == OT::RefObj) {
            Ref lr = resolve_ref(lhs);
            if (lr.sig && lr.sig->vkind == 2) {
                cur_scope_ = rscope;
                std::string rhs_s = gen_str_expr(rhs);
                std::string dst = (cur_cls_ && !lr.sig->local) ? ("_g_top->" + lr.sig->cpp) : lr.sig->cpp;
                if (!lr.sig->local && cur_rw_) cur_rw_->writes.insert(lr.sig->id);
                o += I + dst + " = " + rhs_s + ";\n";
                cur_scope_ = save;
                return;
            }
        }
        // 3. Whole array assignment (`a = new[N]`, `q = {}`, `a = b`, `a = '{...}`)
        if (Arr* la = resolve_arr_expr(lhs)) {
            if (!la->axes.empty()) {
                if (!blocking || la->bounded_queue || (la->akind!=1 && la->akind!=2))
                    unsupported(lhs, "nested sequence reassignment");
                else {
                    const auto dst = arr_expr_cpp(lhs);
                    if (cur_rw_) cur_rw_->writes.insert(la->id);
                    cur_scope_ = rscope;
                    o += I+dst+" = "+sequence_value(la,rhs,0)+";\n";
                }
                cur_scope_ = save;
                return;
            }
            if (la->block_array && !blocking) unsupported(lhs, "nonblocking assignment to automatic map or sequence");
            std::string ac = arr_expr_cpp(lhs);
            cur_scope_ = rscope;
            if (emit_stream_to_arr(la, ac, rhs, o, I)) {
                cur_scope_ = save;
                return;
            }
            if (la->akind != 0) {
                if (rhs && rhs->object_type() == OT::FuncCall && rhs->name() == "__new_array__") {
                    if (!blocking) unsupported(lhs,"nonblocking dynamic allocation");
                    else emit_dynamic_allocation(la,rhs,ac,o,I);
                    cur_scope_ = save;
                    return;
                }
                if (rhs && rhs->object_type() == OT::FuncCall && rhs->name() == "__empty_queue__") {
                    o += I + ac + ".clear();\n";
                    cur_scope_ = save;
                    return;
                }
                if (Arr* src = queue_slice(rhs)) {
                    if (!blocking || !slice_compatible(la, src)) unsupported(rhs, "unsupported queue slice assignment");
                    else {
                        if (cur_rw_) cur_rw_->writes.insert(la->id);
                        o += I + ac + " = " + read_slice(rhs, src) + ";\n";
                    }
                    cur_scope_ = save;
                    return;
                }
                if (Arr* ra = resolve_arr_expr(rhs); ra && ra->akind == la->akind) {
                    if (cur_rw_) { cur_rw_->reads.insert(ra->id); cur_rw_->writes.insert(la->id); }
                    const auto source = arr_expr_cpp(rhs);
                    if (la->akind == 3 && !same_map_domain(la, ra)) {
                        if (!copy_integral_map(la, ra, ac, source, o, I))
                            unsupported(rhs, "incompatible associative assignment domains");
                    } else o += I + ac + " = " + source + ";\n";
                    cur_scope_ = save;
                    return;
                }
                if ((la->akind == 1 || la->akind == 2) && emit_array_call(la, rhs, ac, o, I)) {
                    cur_scope_ = save;
                    return;
                }
                // single-element `q = '{x}` collapsed to a scalar by the frontend
                if (rhs && (la->akind == 1 || la->akind == 2) && !la->elem_is_str && !la->elem_cls &&
                    rhs->object_type() != OT::Operation && rhs->object_type() != OT::FuncCall && !resolve_arr_expr(rhs) &&
                    rhs->object_type() != OT::MethodFuncCall && rhs->object_type() != OT::HierPath) {
                    SW rs = self(rhs);
                    uint32_t W = std::max(la->ew, rs.w);
                    std::string v = fit(gen(rhs, W, rs.s), W, false, la->ew);
                    o += I + ac + ".clear(); " + ac + ".push_back(" + (la->ew > 64 ? v : ("static_cast<" + arr_elem_cpp_type(la) + ">(" + v + ")")) + ");\n";
                    cur_scope_ = save;
                    return;
                }
                if (emit_object_projection(la,ac,rhs,blocking,o,I)) {
                    cur_scope_=save;
                    return;
                }
                if (emit_text_locator(la,ac,rhs,blocking,o,I)) {
                    cur_scope_=save;
                    return;
                }
                // value-returning unique/unique_index on a queue: r = q.unique
                if (rhs && (la->akind == 1 || la->akind == 2) && !la->elem_is_str && !la->elem_cls) {
                    Node* mp = nullptr; std::string mn;
                    if (rhs->object_type() == OT::MethodFuncCall) { mp = ref1(rhs, "Prefix"); mn = rhs->name(); }
                    else if (rhs->object_type() == OT::HierPath) {
                        auto he = lst(rhs, "Path_elems");
                        if (he.size() == 2) { mp = he[0]; mn = he[1]->name(); }
                    }
                    if (emit_projection(rhs, ac, o, I)) {
                        cur_scope_ = save;
                        return;
                    }
                    // `r = q.min` / `r = q.max` (IEEE 1800 7.12.1): a queue holding the extreme element, empty for an
                    // empty source; elements of a signed type compare signed.
                    if (mp && (mn == "min" || mn == "max") && resolve_arr_expr(mp) && lst(rhs, "Tf_call_args").empty() &&
                        !ref1(rhs, "With")) {
                        Arr* sa = resolve_arr_expr(mp);
                        if ((sa->ew>64 || la->ew>64) && la->ew!=sa->ew)
                            unsupported(rhs,"incompatible wide extremum destination");
                        const auto selected = sa->ew>64 ? "_best" : "static_cast<" + arr_elem_cpp_type(la) + ">(" +
                            (sa->esgn && sa->ew<la->ew ? "vsim_sext(_best," + std::to_string(sa->ew) + ")" :
                             "(_best & " + lit(maskv(la->ew)) + ")") + ")";
                        o += I + "{ " + extremum_scan(mp,sa,mn=="min") + ac + ".clear(); if (_found) " +
                             ac + ".push_back(" + selected + "); }\n";
                        cur_scope_ = save;
                        return;
                    }
                    if (mp && (mn == "unique" || mn == "unique_index") && resolve_arr_expr(mp) && lst(rhs, "Tf_call_args").empty()) {
                        Arr* sa = resolve_arr_expr(mp);
                        std::string sc = arr_expr_cpp(mp);
                        if (sa->akind==3) {
                            const bool index=mn=="unique_index";
                            if (ref1(rhs,"With") || sa->elem_cls || sa->elem_is_real ||
                                (index && (sa->wildcard_key || sa->key_cls || sa->assoc_str_key || sa->key_width>64)) ||
                                (!index && (la->ew!=sa->ew || la->elem_is_str!=sa->elem_is_str)))
                                unsupported(rhs,"incompatible associative distinct result");
                            else o+=I+"vsim_distinct<"+(index?"true":"false")+">("+sc+", "+ac+");\n";
                        } else if (mn == "unique")
                            o += I + "{ auto _src = " + sc + "; " + ac + ".clear(); for (const auto& _e : _src) { bool _d = false; for (const auto& _x : " + ac + ") if (vsim_seq_val(_x) == vsim_seq_val(_e)) { _d = true; break; } if (!_d) " + ac + ".push_back(static_cast<std::decay_t<decltype(" + ac + "[0])>>(vsim_seq_val(_e))); } }\n";
                        else
                            o += I + "{ auto _src = " + sc + "; " + ac + ".clear(); for (size_t _i = 0; _i < _src.size(); ++_i) { bool _d = false; for (size_t _j = 0; _j < _i; ++_j) if (_src[_j] == _src[_i]) { _d = true; break; } if (!_d) " + ac + ".push_back(static_cast<std::decay_t<decltype(" + ac + "[0])>>(_i)); } }\n";
                        (void)sa;
                        cur_scope_ = save;
                        return;
                    }
                }
                if (emit_map_value(la, rhs, ac, o, I)) {
                    cur_scope_ = save;
                    return;
                }
                if (emit_sequence_pattern(la, rhs, ac, o, I)) {
                    cur_scope_ = save;
                    return;
                }
            } else {
                if (auto* rows=sequence_row(rhs); rows && rows->axes[1].kind==V::VpiStaticArray) {
                    if (!blocking || rows->akind!=2 || !compatible_fixed_row(rows,la))
                        unsupported(rhs,"incompatible fixed row assignment");
                    else {
                        auto access=bind_row(rows,rhs);
                        if (cur_rw_) cur_rw_->writes.insert(la->id);
                        auto value="vsim_seq_rd("+access.storage+", "+access.index+")";
                        o+=I+ac+" = "+fixed_row_order(la,value)+";\n";
                    }
                    cur_scope_=save;
                    return;
                }
                if (emit_array_call(la, rhs, ac, o, I)) {
                    cur_scope_ = save;
                    return;
                }
                if (Arr* ra = resolve_arr_expr(rhs); ra && ra->akind == 0 && ra->depth == la->depth) {
                    // Both assignments and input ports pair elements by declaration
                    // position. Physical slots run from numeric low to high.
                    if (cur_rw_) { cur_rw_->reads.insert(ra->id); cur_rw_->writes.insert(la->id); }
                    const auto source = arr_expr_cpp(rhs);
                    if (la->depth > 1 && la->fixed_axes.empty() && ra->fixed_axes.empty() &&
                        (la->left > la->right) != (ra->left > ra->right)) {
                        // Bind the destination only once. Copy before reversing so
                        // aliased storage never overlaps a reverse_copy range.
                        o += I + "{ auto& _dst = " + ac + "; _dst = " + source +
                             "; std::reverse(_dst.begin(), _dst.end()); }\n";
                    } else {
                        o += I + ac + " = " + source + ";\n";
                    }
                    cur_scope_ = save;
                    return;
                }
                // `a = '{default: v}` is lowered to the bare scalar: broadcast it to every element
                if (rhs && !la->elem_is_str && !la->elem_cls && la->depth > 1 && rhs->object_type() != OT::Operation && rhs->object_type() != OT::FuncCall &&
                    !resolve_arr_expr(rhs) && rhs->object_type() != OT::HierPath && rhs->object_type() != OT::MethodFuncCall) {
                    SW rs = self(rhs);
                    uint32_t W = std::max(la->ew, rs.w);
                    std::string v = fit(gen(rhs, W, rs.s), W, false, la->ew);
                    o += I + "{ const auto _bv = " + (la->ew > 64 ? v : ("static_cast<" + arr_elem_cpp_type(la) + ">(" + v + ")")) + "; for (auto& _e : " + ac + ") _e = _bv; }\n";
                    cur_scope_ = save;
                    return;
                }
                if (rhs && rhs->object_type() == OT::Operation &&
                    (rhs->get_field_int("VpiOpType") == V::VpiAssignmentPatternOp || rhs->get_field_int("VpiOpType") == V::VpiConcatOp)) {
                    auto ops = lst(rhs, "Operands");
                    // Evaluate the complete RHS before replacing any element.
                    // A swap or permutation can read the same array on the RHS.
                    if (ops.size() != static_cast<size_t>(la->depth)) {
                        unsupported(rhs, "fixed array pattern length mismatch");
                        cur_scope_ = save;
                        return;
                    }
                    if (cur_rw_) cur_rw_->writes.insert(la->id);
                    // Literal-only patterns cannot alias or carry side effects.
                    const bool stage = !std::all_of(ops.begin(), ops.end(), [](Node* item) {
                        return item && item->object_type() == OT::Constant;
                    });
                    const std::string target = stage ? "  _next" : ac;
                    if (stage) {
                        o += I + "{ std::remove_cvref_t<decltype(" + ac + ")> _next";
                        if (la->depth > 65536) o += "(" + std::to_string(la->depth) + ")";
                        o += ";\n";
                    }
                    for (size_t idx_i = 0; idx_i < ops.size(); ++idx_i) {
                        // items run left to right in declared order: `a[3:0] = '{w,x,y,z}` puts w in a[3] (storage slot 3)
                        const std::string slot = std::to_string(la->left >= la->right && la->left != la->right
                                                                    ? la->depth - 1 - static_cast<int64_t>(idx_i)
                                                                    : static_cast<int64_t>(idx_i));
                        if (la->elem_is_str) {
                            o += I + target + "[" + slot + "] = " + gen_str_expr(ops[idx_i]) + ";\n";
                        } else if (la->elem_cls) {
                            o += I + target + "[" + slot + "] = " + gen_cls_expr(ops[idx_i], la->elem_cls) + ";\n";
                        } else if (la->elem_is_event) {
                            o += I + target + "[" + slot + "] = " + gen_event_expr(ops[idx_i]) + ";\n";
                        } else if (la->elem_is_real) {
                            o += I + target + "[" + slot + "] = static_cast<" + arr_elem_cpp_type(la) + ">(" +
                                 real_store_expr(la->elem_is_shortreal, gen_real(ops[idx_i])) + ");\n";
                        } else {
                            SW rs = self(ops[idx_i]);
                            uint32_t W = std::max(la->ew, rs.w);
                            std::string ev = fit(gen(ops[idx_i], W, rs.s), W, false, la->ew);
                            o += I + target + "[" + slot + "] = " + (la->ew > 64 ? ev : ("static_cast<" + arr_elem_cpp_type(la) + ">(" + ev + ")")) + ";\n";
                        }
                    }
                    if (stage) o += I + "  " + ac + " = std::move(_next); }\n";
                    cur_scope_ = save;
                    return;
                }
            }
        }
        // 4. Dynamic/Queue/Assoc (or string-element) array element write (`a[i] = v`, `q[i] = v`, `m[k] = v`)
        if (lhs && lhs->object_type() == OT::BitSelect) {
            Ref b = base_of(lhs);
            if (b.expr) if (auto m=fixed_member(lhs)) {
                auto* a=m->array;
                if (!blocking || a->constant_storage) unsupported(lhs,"nonblocking or constant fixed member store");
                const auto off=fixed_offset(a,m->indices,lhs);
                note_write(a->id);
                cur_scope_=rscope;
                auto rs=self(rhs);
                auto width=std::max(a->ew,rs.w);
                auto value=fit(gen(rhs,width,rs.s),width,false,a->ew);
                o+=I+"{ const auto _value="+value+"; const uint64_t _ix=uint64_t("+off+"); if (_ix<"+
                    lit(a->depth)+") "+m->storage+"[_ix]=_value; }\n";
                cur_scope_=save;
                return;
            }
            if (auto* row = sequence_row(lhs)) {
                if (!blocking || row->bounded_queue) unsupported(lhs,"bounded or nonblocking row store");
                if (cur_rw_) cur_rw_->writes.insert(row->id);
                const auto access = bind_row(row,lhs);
                cur_scope_ = rscope;
                const auto value = sequence_value(row,rhs,1);
                if (row->akind==3) o += I+access.storage+"["+access.index+"] = "+value+";\n";
                else o += I+"vsim_seq_wr<"+(row->akind==2 ? "true" : "false")+">("+
                        access.storage+", "+access.index+", "+value+");\n";
                cur_scope_ = save;
                return;
            }
            if (auto* a = sequence_row(b.expr)) {
                if (a->akind==3 && (a->record_owner.empty() || a->axes[1].kind!=V::VpiStaticArray)) {
                    unsupported(lhs,"indexed queue element store on associative outer array");
                    cur_scope_ = save;
                    return;
                }
                if (a->bounded_queue) unsupported(lhs,"bounded queue indexed growth");
                if (!blocking) unsupported(lhs,"nested sequence nonblocking store");
                if (cur_rw_) cur_rw_->writes.insert(a->id);
                const auto access = bind_row(a,b.expr);
                const auto inner = row_offset(a,ref1(lhs,"VpiIndex"));
                cur_scope_ = rscope;
                const SW rs = self(rhs);
                const auto width = std::max(a->ew,rs.w);
                const auto val = a->elem_is_str ? gen_str_expr(rhs) : fit(gen(rhs,width,rs.s),width,false,a->ew);
                if (a->akind==3) {
                    o+=I+"{ const auto _value="+val+"; const auto _key="+access.index+"; const auto _slot="+inner+
                        "; if (uint64_t(_slot)<"+lit(a->axes[1].count)+") { "+record_siblings(a,lhs)+
                        access.storage+"[_key][_slot] = _value; } }\n";
                } else o += I+"vsim_row_wr<"+(a->axes[0].kind==V::VpiQueueArray ? "true" : "false")+
                     ", "+(a->axes[1].kind==V::VpiQueueArray ? "true" : "false")+">("+
                     access.storage+", "+access.index+", "+inner+", "+val+");\n";
                cur_scope_ = save;
                return;
            }
            if (b.arr && (b.arr->akind != 0 || b.arr->elem_is_str || b.arr->elem_cls ||
                          b.arr->elem_is_event || (b.arr->elem_is_real && blocking))) {
                if (!b.arr->axes.empty()) {
                    unsupported(lhs, "nested sequence indexed write");
                    cur_scope_ = save;
                    return;
                }
                if (b.arr->block_array && !blocking) unsupported(lhs, "nonblocking assignment to automatic map or sequence");
                Node* idx = ref1(lhs, "VpiIndex");
                std::string ix = array_key(b.arr, idx);
                cur_scope_ = rscope;
                std::string val;
                if (b.arr->elem_cls) val = gen_cls_expr(rhs, b.arr->elem_cls);
                else if (b.arr->elem_is_str) val = gen_str_expr(rhs);
                else if (b.arr->elem_is_event) val = gen_event_expr(rhs);
                else if (b.arr->elem_is_real) val = "static_cast<" + arr_elem_cpp_type(b.arr) + ">(" +
                                                    real_store_expr(b.arr->elem_is_shortreal, gen_real(rhs)) + ")";
                else {
                    SW rs = self(rhs);
                    uint32_t W = std::max(b.arr->ew, rs.w);
                    val = "static_cast<" + arr_elem_cpp_type(b.arr) + ">(" + fit(gen(rhs, W, rs.s), W, false, b.arr->ew) + ")";
                }
                if (cur_rw_) cur_rw_->writes.insert(b.arr->id);
                if (b.arr->akind==3 && !b.arr->record_owner.empty())
                    o+=I+"{ const auto _value="+val+"; const auto _key="+ix+"; "+record_siblings(b.arr,lhs)+
                        acc_arr(b.arr)+"[_key] = _value; }\n";
                else if (b.arr->akind == 3) o += I + acc_arr(b.arr) + "[" + ix + "] = " + val + ";\n";
                else if (b.arr->akind == 0) o += I + "{ const int64_t _i = " + ix + " - " + std::to_string(b.arr->lo) + "; if (_i >= 0 && _i < " + std::to_string(b.arr->depth) + ") " + acc_arr(b.arr) + "[static_cast<size_t>(_i)] = " + val + "; }\n";
                else {
                    if (b.arr->bounded_queue) unsupported(lhs,"bounded queue indexed growth");
                    o += I + (b.arr->akind==2 ? "vsim_seq_wr<true>(" : "vsim_seq_wr<false>(") +
                         acc_arr(b.arr) + ", " + ix + ", " + val + ");\n";
                }
                cur_scope_ = save;
                return;
            }
        }
        const int64_t lhs_op = (lhs && lhs->object_type() == OT::Operation) ? lhs->get_field_int("VpiOpType") : 0;
        if (lhs_op == V::VpiStreamRLOp || lhs_op == V::VpiStreamLROp) {
            if (is_unpacked_stream(lhs) || is_unpacked_stream(rhs) || resolve_arr_expr(rhs) || is_str_expr(rhs)) {
                if (!compat()) {
                    unsupported(lhs, "unpacked streaming requires compatible runtime");
                    cur_scope_ = save;
                    return;
                }
                const int64_t sw_raw = lhs->get_field_int("VpiSize");
                const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
                o += I + "{\n" + I + "  vsim_rt::VBitStream _bs;\n";
                cur_scope_ = rscope;
                if (!emit_stream_pack(rhs, "_bs", o, I + "  ")) {
                    unsupported(rhs, "unsupported streaming source operand");
                    o += I + "}\n";
                    cur_scope_ = save;
                    return;
                }
                if (lhs_op == V::VpiStreamRLOp)
                    o += I + "  _bs.reverse_slices(" + std::to_string(sliceW) + "u);\n";
                o += I + "  size_t _pos = 0;\n";
                cur_scope_ = lscope;
                auto lops = lst(lhs, "Operands");
                for (size_t li = 0; li < lops.size(); ++li) {
                    if (!emit_stream_unpack(lops[li], "_bs", "_pos", o, I + "  ", li + 1 == lops.size()))
                        unsupported(lops[li], "unsupported streaming unpack target");
                }
                o += I + "}\n";
                cur_scope_ = save;
                return;
            }
            LV lv;
            lv.concat = true;
            uint32_t tot = 0;
            for (Node* op_l : lst(lhs, "Operands")) {
                LV p = parse_lv(op_l);
                tot += p.w;
                lv.parts.push_back(std::move(p));
            }
            if (lv.parts.empty() || tot == 0 || tot > kMaxWidth) {
                unsupported(lhs, "streaming unpack target width unsupported");
                cur_scope_ = save;
                return;
            }
            lv.w = tot;
            if (lv.w > 64) any_wide_ = true;
            cur_scope_ = rscope;
            SW rs = self(rhs);
            const uint32_t sw = rs.w ? rs.w : 1u;
            if (sw > kMaxWidth) {
                unsupported(lhs, "streaming source width unsupported");
                cur_scope_ = save;
                return;
            }
            if (sw > 64) any_wide_ = true;
            const int64_t sw_raw = lhs->get_field_int("VpiSize");
            const uint32_t sliceW = sw_raw > 0 ? static_cast<uint32_t>(sw_raw) : 1u;
            std::string v = gen(rhs, sw, false);
            if (lhs_op == V::VpiStreamRLOp) {
                const std::string fn = sw > 64 ? ("vsim_rt::vsim_stream_rl<" + std::to_string(sw) + ">")
                                               : ("vsim_stream_rl_u64<" + std::to_string(sw) + ">");
                v = fn + "(" + v + ", " + std::to_string(sliceW) + "u)";
            }
            if (sw > lv.w) {
                const uint32_t drop = sw - lv.w;
                if (sw <= 64) v = and_mask("vsim_shr(" + v + ", " + std::to_string(drop) + "ULL)", lv.w);
                else if (lv.w <= 64) v = and_mask("(" + v + ").extract_u64(" + std::to_string(drop) + ", " + std::to_string(lv.w) + ")", lv.w);
                else v = fit("(" + v + ").shr(" + std::to_string(drop) + "ULL)", sw, false, lv.w);
            } else if (sw < lv.w) {
                const uint32_t pad = lv.w - sw;
                if (lv.w <= 64) v = and_mask("vsim_shl(" + fit(v, sw, false, lv.w) + ", " + std::to_string(pad) + "ULL)", lv.w);
                else v = "(" + fit(v, sw, false, lv.w) + ").shl(" + std::to_string(pad) + "ULL)";
            }
            cur_scope_ = lscope;
            emit_store(lv, v, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        LV lv = parse_lv(lhs);
        cur_scope_ = rscope;
        if (rhs && is_unpacked_stream(rhs)) {
            const uint32_t tw = lv.w ? lv.w : 1u;
            if (tw > kMaxWidth) {
                unsupported(rhs, "streaming destination width unsupported");
                cur_scope_ = save;
                return;
            }
            std::string v = gen_unpacked_stream_expr(rhs, {tw, false}, rhs->get_field_int("VpiOpType") == V::VpiStreamRLOp, true);
            cur_scope_ = lscope;
            emit_store(lv, v, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        if (!lv.concat && !lv.slice && ((lv.sig && lv.sig->vkind == 1) ||
                                       (lv.arr && lv.arr->elem_is_real))) {
            // real / shortreal target: convert the RHS by value (IEEE 1800 6.12.1)
            const bool dst_sr = (lv.sig && lv.sig->is_shortreal) || (lv.arr && lv.arr->elem_is_shortreal);
            std::string v = real_store_expr(dst_sr, gen_real(rhs));
            cur_scope_ = lscope;
            emit_store(lv, v, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        if (!lv.concat && lv.w > 64 && !lv.slice && lv.sig && is_real_expr(rhs)) {
            std::string v = ty(lv.w) + "::from_double(" + gen_real(rhs) + ")";
            cur_scope_ = lscope;
            emit_store(lv, v, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        if (!lv.concat && lv.w <= 64 && is_real_expr(rhs)) {
            // real -> integral: round to nearest, ties away from zero (IEEE 1800 6.12.2)
            std::string v = "vsim_rt::sv_real_to_u64(" + gen_real(rhs) + ")";
            if (lv.w < 64) v = and_mask(v, lv.w);
            cur_scope_ = lscope;
            emit_store(lv, v, !blocking, comb, o, in);
            cur_scope_ = save;
            return;
        }
        SW rs = self(rhs);
        uint32_t W = std::max(lv.w, rs.w);
        // Concatenations are unsigned and self-determined. Fusing only
        // the final store lets us skip packing discarded high bits.
        std::string v;
        if (compat() && lv.w && lv.w<=kMaxWidth && rhs && rhs->object_type()==OT::Operation &&
            rhs->get_field_int("VpiOpType")==V::VpiConcatOp)
            v=random_concat(rhs,lv.w);
        if (v.empty()) {
            v=gen(rhs,W,rs.s);
            if (W>lv.w) v=fit(v,W,false,lv.w);
        }
        cur_scope_ = lscope;
        emit_store(lv, v, !blocking, comb, o, in);
        cur_scope_ = save;
    }

    // Stack-local maps cannot cross a suspended procedural activation.
    unsigned active_block_arrays_ = 0;

    // Identify the nearest suspension boundary without guessing from source
    // indentation. Retain ordinary block storage when it explains rejection.
    static std::string delay_context(Node* delay) {
        std::string path;
        auto add = [&](const char* kind) {
            if (!path.empty()) path += "/";
            path += kind;
        };
        unsigned depth = 0;
        for (auto* p = delay->parent; p && depth++<32; p = p->parent) {
            switch (p->object_type()) {
                case OT::Begin: add(lst(p,"Variables").empty() ? "block" : "locals"); break;
                case OT::NamedBegin: add("named"); break;
                case OT::IfStmt: case OT::IfElse: add("if"); break;
                case OT::CaseStmt: add("case"); break;
                case OT::ForeverStmt: add("forever"); break;
                case OT::ForStmt: add("for"); break;
                case OT::WhileStmt: case OT::DoWhile: add("while"); break;
                case OT::Repeat: add("repeat"); break;
                case OT::ForkStmt: add("fork"); break;
                case OT::NamedFork: add("named_fork"); break;
                case OT::EventControl: add("event"); break;
                case OT::DelayControl: add("delay"); break;
                case OT::Task: add("task"); return path;
                case OT::Always: add("always"); return path;
                case OT::Initial: add("initial"); return path;
                default: break;
            }
        }
        return path.empty() ? "unknown" : path;
    }

    // ---------------- statements ----------------
    // A detached loop branch may outlive its lexical iteration. Only
    // model-owned scalar references remain valid after the loop exits.
    static bool persistent_operand(Node* expr,unsigned depth=0) {
        if (!expr || depth>64) return false;
        if (expr->object_type()==OT::Constant) return true;
        if (expr->object_type()==OT::RefObj) {
            auto* v=ref1(expr,"Actual_group");
            return v && v->parent && v->parent->object_type()==OT::ModuleInst;
        }
        if (expr->object_type()!=OT::Operation) return false;
        const auto op=expr->get_field_int("VpiOpType");
        if (op==V::VpiAssignmentOp || op==V::VpiPostIncOp || op==V::VpiPostDecOp ||
            op==V::VpiPreIncOp || op==V::VpiPreDecOp) return false;
        for (auto* arg:lst(expr,"Operands")) if (!persistent_operand(arg,depth+1)) return false;
        return true;
    }

    static bool detached_case(Node* branch) {
        if (!branch || branch->object_type()!=OT::CaseStmt || branch->get_field_int("VpiRandType")!=2) return false;
        for (auto* item:lst(branch,"Case_items")) {
            auto* stmt=ref1(item,"Stmt");
            for (auto* w:lst(item,"VpiExprs")) if (!persistent_operand(w)) return false;
            if (!stmt) return false;
            if (stmt->object_type()==OT::NullStmt) continue;
            if (stmt->object_type()!=OT::Assignment || !stmt->get_field_bool("VpiBlocking") ||
                !persistent_operand(ref1(stmt,"Lhs")) || !persistent_operand(ref1(stmt,"Rhs"))) return false;
        }
        return true;
    }

    // Find a break owned by this loop. Do not count an exit from a nested
    // loop or fork. This is a structural admission check, not a termination
    // proof. Dynamic execution is still bounded by the driver timeout.
    static bool has_local_break(Node* body,unsigned depth=0) {
        if (!body || depth>128) return false;
        switch (body->object_type()) {
            case OT::BreakStmt: return true;
            case OT::Begin:
            case OT::NamedBegin:
                for (auto* stmt:lst(body,"Stmts"))
                    if (has_local_break(stmt,depth+1)) return true;
                return false;
            case OT::IfStmt:
            case OT::IfElse:
                return has_local_break(ref1(body,"VpiStmt"),depth+1) ||
                       has_local_break(ref1(body,"VpiElseStmt"),depth+1);
            case OT::CaseStmt:
                for (auto* item:lst(body,"Case_items"))
                    if (has_local_break(ref1(item,"Stmt"),depth+1)) return true;
                return false;
            default: return false;
        }
    }

    unsigned synchronous_forever_depth_=0;
    Node* cur_root_stmt_ = nullptr;

    static bool contains_disable_of(Node* root, Node* target, unsigned depth = 0) {
        if (!root || !target || depth > 128) return false;
        switch (root->object_type()) {
            case OT::Disable: {
                auto* ref = ref1(root, "VpiExpr");
                return ref && ref->object_type() == OT::RefObj && ref1(ref, "Actual_group") == target;
            }
            case OT::Begin:
            case OT::NamedBegin:
            case OT::ForkStmt:
            case OT::NamedFork:
                for (Node* c : lst(root, "Stmts"))
                    if (contains_disable_of(c, target, depth + 1)) return true;
                return false;
            case OT::IfStmt:
            case OT::IfElse:
                return contains_disable_of(ref1(root, "VpiStmt"), target, depth + 1) ||
                       contains_disable_of(ref1(root, "VpiElseStmt"), target, depth + 1);
            case OT::CaseStmt:
                for (Node* ci : lst(root, "Case_items"))
                    if (contains_disable_of(ref1(ci, "Stmt"), target, depth + 1)) return true;
                return false;
            case OT::ForStmt:
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::ForeverStmt:
                return contains_disable_of(ref1(root, "VpiStmt"), target, depth + 1);
            case OT::DelayControl:
            case OT::EventControl:
            case OT::WaitStmt:
                return contains_disable_of(ref1(root, "Stmt"), target, depth + 1);
            default:
                return contains_disable_of(ref1(root, "Stmt"), target, depth + 1) ||
                       contains_disable_of(ref1(root, "Else_stmt"), target, depth + 1);
        }
    }

    static bool stmt_contains_node(Node* root, Node* target, unsigned depth = 0) {
        if (!root || !target || depth > 128) return false;
        if (root == target) return true;
        switch (root->object_type()) {
            case OT::Begin:
            case OT::NamedBegin:
            case OT::ForkStmt:
            case OT::NamedFork:
                for (Node* c : lst(root, "Stmts"))
                    if (stmt_contains_node(c, target, depth + 1)) return true;
                return false;
            case OT::IfStmt:
            case OT::IfElse:
                return stmt_contains_node(ref1(root, "VpiStmt"), target, depth + 1) ||
                       stmt_contains_node(ref1(root, "VpiElseStmt"), target, depth + 1);
            case OT::CaseStmt:
                for (Node* ci : lst(root, "Case_items"))
                    if (stmt_contains_node(ref1(ci, "Stmt"), target, depth + 1)) return true;
                return false;
            case OT::ForStmt:
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::ForeverStmt:
                return stmt_contains_node(ref1(root, "VpiStmt"), target, depth + 1);
            case OT::DelayControl:
            case OT::EventControl:
            case OT::WaitStmt:
                return stmt_contains_node(ref1(root, "Stmt"), target, depth + 1);
            default:
                return stmt_contains_node(ref1(root, "Stmt"), target, depth + 1) ||
                       stmt_contains_node(ref1(root, "Else_stmt"), target, depth + 1);
        }
    }

    bool has_async_fork_impl(Node* root, std::unordered_set<const Node*>& visited, unsigned depth = 0) {
        if (!root || depth > 128) return false;
        switch (root->object_type()) {
            case OT::ForkStmt:
            case OT::NamedFork:
                if (!is_synchronous_fork_impl(root, visited)) return true;
                for (Node* c : lst(root, "Stmts"))
                    if (has_async_fork_impl(c, visited, depth + 1)) return true;
                return false;
            case OT::Begin:
            case OT::NamedBegin:
                for (Node* c : lst(root, "Stmts"))
                    if (has_async_fork_impl(c, visited, depth + 1)) return true;
                return false;
            case OT::IfStmt:
            case OT::IfElse:
                return has_async_fork_impl(ref1(root, "VpiStmt"), visited, depth + 1) ||
                       has_async_fork_impl(ref1(root, "VpiElseStmt"), visited, depth + 1);
            case OT::CaseStmt:
                for (Node* ci : lst(root, "Case_items"))
                    if (has_async_fork_impl(ref1(ci, "Stmt"), visited, depth + 1)) return true;
                return false;
            case OT::ForStmt:
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::ForeverStmt:
                return has_async_fork_impl(ref1(root, "VpiStmt"), visited, depth + 1);
            case OT::DelayControl:
            case OT::EventControl:
            case OT::WaitStmt:
                return has_async_fork_impl(ref1(root, "Stmt"), visited, depth + 1);
            default:
                return has_async_fork_impl(ref1(root, "Stmt"), visited, depth + 1) ||
                       has_async_fork_impl(ref1(root, "Else_stmt"), visited, depth + 1);
        }
    }

    bool has_async_fork(Node* root) {
        std::unordered_set<const Node*> visited;
        return has_async_fork_impl(root, visited);
    }

    bool stmt_is_sync_fork_child(Node* s, Node* child_root, Node* fork_node, bool multi_child,
                                 std::unordered_set<const Node*>& visited, unsigned depth = 0) {
        if (!s) return true;
        if (depth > 64) return false;
        switch (s->object_type()) {
            case OT::NullStmt:
            case OT::Assignment:
            case OT::BreakStmt:
            case OT::ContinueStmt:
            case OT::ReturnStmt:
            case OT::SysTaskCall:
            case OT::FuncCall:
            case OT::MethodFuncCall:
                return true;
            case OT::DelayControl:
            case OT::EventControl:
            case OT::WaitStmt:
            case OT::WaitFork:
            case OT::DisableFork:
                return false;
            case OT::ForkStmt:
            case OT::NamedFork:
                if (!is_synchronous_fork_impl(s, visited)) return false;
                if (multi_child) {
                    for (Node* c : lst(s, "Stmts"))
                        if (!stmt_is_sync_fork_child(c, child_root, fork_node, true, visited, depth + 1)) return false;
                }
                return true;
            case OT::Disable: {
                auto* ref = ref1(s, "VpiExpr");
                auto* target = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                if (!target) return false;
                if (multi_child) return stmt_contains_node(child_root, target);
                return true;
            }
            case OT::Begin:
            case OT::NamedBegin:
                for (Node* c : lst(s, "Stmts"))
                    if (!stmt_is_sync_fork_child(c, child_root, fork_node, multi_child, visited, depth + 1)) return false;
                return true;
            case OT::IfStmt:
            case OT::IfElse:
                return stmt_is_sync_fork_child(ref1(s, "VpiStmt"), child_root, fork_node, multi_child, visited, depth + 1) &&
                       stmt_is_sync_fork_child(ref1(s, "VpiElseStmt"), child_root, fork_node, multi_child, visited, depth + 1);
            case OT::CaseStmt:
                for (Node* ci : lst(s, "Case_items"))
                    if (!stmt_is_sync_fork_child(ref1(ci, "Stmt"), child_root, fork_node, multi_child, visited, depth + 1))
                        return false;
                return true;
            case OT::ForStmt:
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::ForeverStmt:
                return stmt_is_sync_fork_child(ref1(s, "VpiStmt"), child_root, fork_node, multi_child, visited, depth + 1);
            case OT::TaskCall:
            case OT::MethodTaskCall: {
                if (s->object_type() == OT::TaskCall &&
                    (implicit_random(s) || super_new(s) || s->name() == "constraint_mode"))
                    return true;
                Fn* f = nullptr;
                if (s->object_type() == OT::TaskCall || resolve_scope_fn(s)) {
                    f = resolve_fn(s);
                } else {
                    Node* pfx = ref1(s, "Prefix");
                    if (pfx && (resolve_arr_expr(pfx) || is_str_expr(pfx))) return true;
                    Cls* c = pfx ? infer_cls(pfx) : nullptr;
                    if (!c) return false;
                    f = c->find_method(s->name());
                    if (f && f->is_virtual) return false;
                }
                if (!f || !f->node) return false;
                if (!visited.insert(f->node).second) return true;
                Node* body = ref1(f->node, "Stmt");
                bool ok = stmt_is_sync_fork_child(body, body, fork_node, multi_child, visited, depth + 1);
                visited.erase(f->node);
                return ok;
            }
            default:
                if (ref1(s, "VpiStmt")) return false;
                return stmt_is_sync_fork_child(ref1(s, "Stmt"), child_root, fork_node, multi_child, visited, depth + 1) &&
                       stmt_is_sync_fork_child(ref1(s, "Else_stmt"), child_root, fork_node, multi_child, visited, depth + 1);
        }
    }

    bool is_synchronous_fork_impl(Node* s, std::unordered_set<const Node*>& visited) {
        if (!s || (s->object_type() != OT::ForkStmt && s->object_type() != OT::NamedFork)) return false;
        const auto& stmts = lst(s, "Stmts");
        if (stmts.empty()) return true;
        if (s->get_field_int("VpiJoinType") != V::VpiJoin) return false;
        const bool multi_child = stmts.size() > 1;
        for (Node* c : stmts)
            if (!stmt_is_sync_fork_child(c, c, s, multi_child, visited)) return false;
        return true;
    }

    bool is_synchronous_fork(Node* s) {
        std::unordered_set<const Node*> visited;
        return is_synchronous_fork_impl(s, visited);
    }

    // A terminal fork in a class method can outlive the method frame.
    // Admit only a call through a by-value input handle (optionally
    // guarded by a field comparison). The handle is captured at spawn,
    // but the guard and virtual dispatch execute when the parent yields.
    Node* method_fork_site_=nullptr;
    bool direct_fork_=false;
    bool emit_method_child(Node* fork,std::string& o,int in) {
#if defined(VFE_UHDM_FORK_JOIN_MODES) && defined(VFE_UHDM_FORK_CONTROLS)
        if (!cur_fn_ || !cur_cls_ || cur_fn_->is_ctor || !compat() || !opts_.require_executable_timing ||
            opts_.four_state || opts_.threads!=1 || fork->get_field_int("VpiJoinType")!=V::VpiJoinNone ||
            !lst(fork,"Variables").empty() || lst(fork,"Stmts").size()!=1) return false;
        auto single=[](Node* node) -> Node* {
            if (node && node->object_type()==OT::Begin)
                return lst(node,"Variables").empty() && lst(node,"Stmts").size()==1
                    ? lst(node,"Stmts").front() : nullptr;
            return node;
        };
        if (single(ref1(cur_fn_->node,"Stmt"))!=fork) return false;
        auto* body=single(lst(fork,"Stmts").front());
        if (!body) return false;
        bool guarded=body->object_type()==OT::IfStmt;
        auto* call=guarded ? single(ref1(body,"VpiStmt")) : body;
        if (!call || call->object_type()!=OT::MethodTaskCall || !lst(call,"Tf_call_args").empty()) return false;
        auto* receiver=ref1(call,"Prefix");
        if (!receiver || receiver->object_type()!=OT::RefObj) return false;
        Sig* input=nullptr;
        for (size_t i=0;i<cur_fn_->params.size();++i)
            if (cur_fn_->param_dirs[i]==1 && cur_fn_->params[i]->node==ref1(receiver,"Actual_group"))
                input=cur_fn_->params[i];
        if (!input || !input->cls || input->parr || cur_fn_->bindings.contains(input)) return false;
        auto* callee=input->cls->find_method(call->name());
        if (!callee || callee->is_static || callee->is_ctor || !callee->params.empty()) return false;
        if (guarded) {
            auto* test=ref1(body,"VpiCondition");
            if (!test || test->object_type()!=OT::Operation ||
                (test->get_field_int("VpiOpType")!=V::VpiNeqOp && test->get_field_int("VpiOpType")!=V::VpiEqOp))
                return false;
            const auto& operands=lst(test,"Operands");
            if (operands.size()!=2 || !operands[0] || operands[0]->object_type()!=OT::HierPath ||
                !operands[1] || operands[1]->object_type()!=OT::Constant) return false;
            const auto& path=lst(operands[0],"Path_elems");
            if (path.size()!=2 || !path[0] || !path[1] || path[0]->object_type()!=OT::RefObj ||
                ref1(path[0],"Actual_group")!=input->node || path[1]->object_type()!=OT::RefObj ||
                !input->cls->find_field(path[1]->name())) return false;
        }
        method_fork_site_=fork;
        const auto pad=ind_s(in);
        o+=pad+"_g_top->_defer_method(["+input->cpp+"] {\n";
        o+=pad+"  if (!"+input->cpp+") { std::fputs(\"VSIM_FORK_NULL "+cstr(fork->file)+":"+
            std::to_string(fork->line_no)+"\\n\",stderr); _g_top->_record_task(true,true); return; }\n";
        gen_stmt(body,o,in+1,false);
        o+=pad+"});\n";
        return true;
#else
        (void)fork; (void)o; (void)in;
        return false;
#endif
    }

    // Jobs belong to an initial activation. A thrown ModelExit destroys
    // pending captures without running them. No callback may silently
    // enqueue work outside the supported, immediate parent context.
    std::string method_child_members() const {
        std::string code =
            "  using _ChildList = std::vector<std::pair<uint64_t, std::function<void()>>>;\n"
            "  _ChildList* _children=nullptr;\n"
            "  void _defer_method(std::function<void()> action) {\n"
            "    if (!_children) { std::fputs(\"VSIM_FORK_FRAME no active initial parent\\n\",stderr); _record_task(true,true); return; }\n"
            "    _children->emplace_back(vsim_rt::sv_rand(),std::move(action));\n"
            "  }\n"
            "  void _release_children() {\n"
            "    auto* pending=_children; _children=nullptr;\n"
            "    for (auto& [seed,action]:*pending) {\n";
        if (process_type_)
            code+="      struct Restore { decltype(_current)& slot; decltype(_current) parent;\n"
                  "        ~Restore() { slot=parent; } } restore{_current,_current};\n"
                  "      _current=std::make_shared<"+process_type_->cpp+">();\n"
                  "      _current->_rng.seed(seed);\n"
                  "      vsim_rt::ProcessRngScope child_rng(_current->_rng);\n";
        else
            code+="      std::mt19937_64 engine(seed);\n"
                  "      vsim_rt::ProcessRngScope child_rng(engine);\n";
        return code+
            "      action();\n"
            "    }\n"
            "    pending->clear(); _children=pending;\n"
            "  }\n";
    }

    // Non-null only while emitting a validated unconditional fork site.
    Node* detached_site_=nullptr;

    bool emit_qualified_if(Node* s, std::string& o, int in, bool comb, bool coro) {
        auto get_if_qual = [](Node* node) -> int {
            if (!node) return 0;
            for (Node* at : lst(node, "Attributes"))
                if (at->name() == "vfe.unique0.1") return 3;
            const int64_t q = node->get_field_int("VpiQualifier");
            if (q == 1) return 1;
            if (q == 2) return 2;
            return 0;
        };
        const int qual = get_if_qual(s);
        if (qual == 0) return false;

        struct IfArm { Node* cond; Node* stmt; };
        std::vector<IfArm> arms;
        Node* else_stmt = nullptr;
        Node* cur = s;
        while (cur && (cur->object_type() == OT::IfStmt || cur->object_type() == OT::IfElse)) {
            if (cur != s && get_if_qual(cur) != 0) {
                else_stmt = cur;
                break;
            }
            arms.push_back({ref1(cur, "VpiCondition"), ref1(cur, "VpiStmt")});
            else_stmt = cur->object_type() == OT::IfElse ? ref1(cur, "VpiElseStmt") : nullptr;
            if (else_stmt && (else_stmt->object_type() == OT::IfStmt || else_stmt->object_type() == OT::IfElse)) {
                cur = else_stmt;
                else_stmt = nullptr;
                continue;
            }
            break;
        }

        const std::string I = ind_s(in);
        const std::string owner = cur_cls_ ? "_g_top->" : "";
        const char* qkind = qual == 2 ? "priority" : "unique";
        auto emit_violation = [&](std::string& dst, int d) {
            const std::string D = ind_s(d);
            const std::string en = compat() ? (owner + "_ctx->assertOn()") : std::string("vsim_rt::sv_assert_on()");
            dst += D + "if (" + en + ") {\n";
            if (compat()) {
                dst += D + "  " + owner + "_ctx->qualifierViolation(\"" + qkind + "\", \"if\", \"" +
                       cstr(s->file) + "\", " + std::to_string(s->line_no) + ", \"" + cstr(format_scope()) + "\");\n";
            }
            dst += D + "  " + owner + "_record_task(true, true);\n";
            if (coro) dst += D + "  if (_proc->state == vsim_rt::VProc::KILLED || " + owner + "_finished) co_return;\n";
            dst += D + "}\n";
        };

        if (qual == 2) {
            for (size_t i = 0; i < arms.size(); ++i) {
                SW sc = self(arms[i].cond);
                o += (i == 0 ? I + "if (" : " else if (") + nz(gen(arms[i].cond, sc.w, false), sc.w) + ") {\n";
                if (coro) gen_coro_stmt(arms[i].stmt, o, in + 1);
                else gen_stmt(arms[i].stmt, o, in + 1, comb);
                o += I + "}";
            }
            o += " else {\n";
            if (else_stmt) {
                if (coro) gen_coro_stmt(else_stmt, o, in + 1);
                else gen_stmt(else_stmt, o, in + 1, comb);
            } else {
                emit_violation(o, in + 1);
            }
            o += I + "}\n";
            return true;
        }

        o += I + "{\n";
        o += I + "  int _qm = 0;\n";
        o += I + "  int _qpick = -1;\n";
        for (size_t i = 0; i < arms.size(); ++i) {
            SW sc = self(arms[i].cond);
            o += I + "  if (" + nz(gen(arms[i].cond, sc.w, false), sc.w) + ") { if (_qpick < 0) _qpick = " +
                 std::to_string(i) + "; ++_qm; }\n";
        }
        const std::string vcond = (qual == 3) ? "_qm > 1" : (else_stmt ? "_qm > 1" : "_qm != 1");
        o += I + "  if (" + vcond + ") {\n";
        emit_violation(o, in + 2);
        o += I + "  }\n";
        for (size_t i = 0; i < arms.size(); ++i) {
            o += (i == 0 ? I + "  if (_qpick == " : " else if (_qpick == ") + std::to_string(i) + ") {\n";
            if (coro) gen_coro_stmt(arms[i].stmt, o, in + 2);
            else gen_stmt(arms[i].stmt, o, in + 2, comb);
            o += I + "  }";
        }
        if (else_stmt) {
            o += " else {\n";
            if (coro) gen_coro_stmt(else_stmt, o, in + 2);
            else gen_stmt(else_stmt, o, in + 2, comb);
            o += I + "  }";
        }
        o += "\n" + I + "}\n";
        return true;
    }

    void gen_stmt(Node* s, std::string& o, int in, bool comb) {
        if (!s) return;
        struct RootScopeGuard {
            Node*& slot;
            Node* prev;
            ~RootScopeGuard() { slot = prev; }
        } root_guard{cur_root_stmt_, cur_root_stmt_};
        if (!cur_root_stmt_) cur_root_stmt_ = s;
        if (s == detached_site_) {
            o += ind_s(in) + "_fork_seeds.push_back(vsim_rt::sv_rand());\n";
            return;
        }
        if ((s->object_type() == OT::ForkStmt || s->object_type() == OT::NamedFork) && !is_synchronous_fork(s)) {
            if (s->object_type() == OT::ForkStmt && emit_method_child(s, o, in)) return;
            unsupported(s, "FORK_FRAME: expected a supported detached activation or a single deferred randcase");
            return;
        }
        const std::string I = ind_s(in);
        switch (s->object_type()) {
            case OT::NullStmt:
                return;
            case OT::ForkStmt:
            case OT::NamedFork:
            case OT::Begin:
            case OT::NamedBegin: {
                const bool is_fork = s->object_type() == OT::ForkStmt || s->object_type() == OT::NamedFork;
                const auto outer_arrays = active_block_arrays_;
                o += I + "{\n";
                for (Node* bv : lst(s, "Variables")) {
                    if (auto it = arr_by_node_.find(bv); it != arr_by_node_.end() && it->second->block_array) {
                        // C++ scope handles normal exit, continue, break and unwinding.
                        Arr* map = it->second;
                        ++active_block_arrays_;
                        o += I + "  " + local_storage(map) + " " + map->cpp + "{};\n";
                        Node* saved = cur_scope_;
                        cur_scope_ = s;
                        if (map->akind != 3) {
                            if (map->init) {
                                bool emitted = false;
                                if (map->akind == 1 && map->init->object_type() == OT::FuncCall &&
                                    map->init->name() == "__new_array__") {
                                    emit_dynamic_allocation(map, map->init, map->cpp, o, I + "  ");
                                    emitted = true;
                                } else {
                                    emitted = emit_array_call(map, map->init, map->cpp, o, I + "  ") ||
                                              emit_sequence_pattern(map, map->init, map->cpp, o, I + "  ") ||
                                              emit_text_locator(map, map->cpp, map->init, true, o, I + "  ") ||
                                              emit_projection(map->init, map->cpp, o, I + "  ");
                                }
                                if (!emitted) unsupported(map->init, "automatic array initializer");
                            }
                        } else if (map->init && !emit_map_value(map, map->init, map->cpp, o, I + "  "))
                            unsupported(map->init, "automatic map requires an assignment pattern");
                        cur_scope_ = saved;
                        continue;
                    }
                    auto bit = sig_by_node_.find(bv);
                    if (bit == sig_by_node_.end() || !bit->second->blk_init) continue;
                    Sig* l = bit->second;
                    const std::string lcpp = (cur_cls_ && !l->local) ? ("_g_top->" + l->cpp) : l->cpp;
                    Node* saved_scope = cur_scope_;
                    cur_scope_ = s;
                    // A block can be entered many times within one activation.
                    // Uninitialized two-state values and handles start afresh.
                    if (!l->init) o += I + "  " + lcpp + " = {};\n";
                    else if (l->vkind == 3 && l->cls) o += I + "  " + lcpp + " = " + gen_cls_expr(l->init, l->cls) + ";\n";
                    else if (l->vkind == 2) o += I + "  " + lcpp + " = " + gen_str_expr(l->init) + ";\n";
                    else if (l->vkind == 5) o += I + "  " + lcpp + " = " + gen_event_expr(l->init) + ";\n";
                    else if (l->vkind == 1) o += I + "  " + lcpp + " = static_cast<" + sig_cpp_type(l, false) + ">(" + real_store_expr(l->is_shortreal, gen_real(l->init)) + ");\n";
                    else {
                        SW sw = self(l->init);
                        uint32_t W = std::max(l->w, sw.w);
                        std::string val = gen(l->init, W, sw.s);
                        if (W > l->w) val = fit(val, W, false, l->w);
                        o += I + "  " + lcpp + " = " + (l->w > 64 ? val : "static_cast<" + sig_cpp_type(l, false) + ">(" + val + ")") + ";\n";
                    }
                    cur_scope_ = saved_scope;
                }
                for (Node* ev : lst(s, "Named_events")) {
                    auto eit = sig_by_node_.find(ev);
                    if (eit == sig_by_node_.end() || !eit->second->blk_init) continue;
                    Sig* l = eit->second;
                    const std::string lcpp = (cur_cls_ && !l->local) ? ("_g_top->" + l->cpp) : l->cpp;
                    Node* saved_scope = cur_scope_;
                    cur_scope_ = s;
                    if (has_attr(ev, "vfe.event.init_null.1")) o += I + "  " + lcpp + " = vsim_rt::VEvent::null_event();\n";
                    else if (l->init) o += I + "  " + lcpp + " = " + gen_event_expr(l->init) + ";\n";
                    else o += I + "  " + lcpp + " = vsim_rt::VEvent{};\n";
                    cur_scope_ = saved_scope;
                }
                const bool target = (s->object_type() == OT::NamedBegin || s->object_type() == OT::NamedFork) &&
                                    ((s->object_type() == OT::NamedBegin && s->name() == "$vfe$randsequence") ||
                                     contains_disable_of(s, s));
                if (target) block_exits_.emplace(s, "_exit_blk_" + std::to_string(next_tmp_++));
                for (Node* c : lst(s, "Stmts")) {
                    if (is_fork) {
                        o += I + "  {\n";
                        gen_stmt(c, o, in + 2, comb);
                        o += I + "  }\n";
                    } else {
                        gen_stmt(c, o, in + 1, comb);
                    }
                }
                active_block_arrays_ = outer_arrays;
                o += I + "}\n";
                if (target) {
                    o += I + block_exits_.at(s) + ":;\n";
                    block_exits_.erase(s);
                }
                return;
            }
            case OT::IfStmt:
            case OT::IfElse: {
                if (emit_qualified_if(s, o, in, comb, false)) return;
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "if (" + nz(gen(c, sc.w, false), sc.w) + ") {\n";
                gen_stmt(ref1(s, "VpiStmt"), o, in + 1, comb);
                o += I + "}";
                if (Node* e = ref1(s, "VpiElseStmt")) {
                    o += " else {\n";
                    gen_stmt(e, o, in + 1, comb);
                    o += I + "}";
                }
                o += "\n";
                return;
            }
            case OT::CaseStmt: {
                const int64_t ct = s->get_field_int("VpiCaseType");
                if (s->get_field_int("VpiRandType") == 2) {
                    // IEEE 1800 18.16: each weight is self-determined,
                    // evaluated once and zero-extended for unsigned addition.
                    auto items = lst(s, "Case_items");
                    if (!compat() || opts_.threads != 1 || items.empty()) {
                        unsupported(s, "randcase requires single-thread compatibility mode and weighted branches");
                        return;
                    }
                    uint32_t width = 0;
                    std::vector<std::string> weights;
                    o += I + "{\n";
                    for (auto* item : items) {
                        auto exprs = lst(item, "VpiExprs");
                        if (exprs.size() != 1 || !ref1(item, "Stmt") || is_real_expr(exprs[0]) || is_str_expr(exprs[0])) {
                            unsupported(item, "randcase requires one integral weight and one action");
                            return;
                        }
                        auto* expr = exprs[0];
                        auto sw = self(expr);
                        if (!sw.w || sw.w > 64) {
                            unsupported(item, "randcase weight exceeds 64 bits");
                            return;
                        }
                        width = std::max(width, sw.w);
                        weights.push_back(tmp());
                        o += I + "  const uint64_t " + weights.back() + " = static_cast<uint64_t>(" +
                             gen(expr, sw.w, sw.s) + ") & " + lit(maskv(sw.w)) + ";\n";
                    }
                    const auto sum = tmp(), pick = tmp();
                    o += I + "  uint64_t " + sum + " = 0;\n";
                    for (const auto& weight : weights)
                        o += I + "  " + sum + " = (" + sum + " + " + weight + ") & " + lit(maskv(width)) + ";\n";
                    // Avoid a draw (and an underflow) for zero total weight.
                    o += I + "  if (" + sum + ") {\n";
                    o += I + "    auto " + pick + " = vsim_rt::sv_urandom_range(" + sum + " - 1, 0);\n";
                    size_t index = 0;
                    for (auto* item : items) {
                        const auto& weight = weights[index];
                        const auto test = index ? "(" + pick + " -= " + weights[index - 1] + ")" : pick;
                        o += I + "    " + (index ? "else " : "") + "if (" + test + " < " + weight + ") {\n";
                        gen_stmt(ref1(item, "Stmt"), o, in + 3, comb);
                        o += I + "    }\n";
                        ++index;
                    }
                    o += I + "  }\n" + I + "}\n";
                    return;
                }
                const bool is_z = (ct == V::VpiCaseZ);
                const bool is_x = (ct == V::VpiCaseX);
                const bool inside = ct == V::VpiCaseInside;
                if (ct != V::VpiCaseExact && !is_z && !is_x && !inside) {
                    unsupported(s, "case statement kind");
                    return;
                }
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                uint32_t W = sc.w;
                bool Sg = sc.s;
                for (Node* ci : lst(s, "Case_items"))
                    for (Node* e : lst(ci, "VpiExprs")) {
                        // Use a common comparison type and evaluate the selector once.
                        auto include = [&](Node* term) {
                            SW se = self(term);
                            W = std::max(W, se.w);
                            Sg = Sg && se.s;
                        };
                        if (inside && e->object_type() == OT::Range) {
                            Node* l = ref1(e, "Left_expr"), *r = ref1(e, "Right_expr");
                            if (!l || !r) { unsupported(e, "incomplete case inside range"); return; }
                            include(l);
                            include(r);
                        } else include(e);
                    }
                const std::string cv = tmp();
                o += I + "{ const auto " + cv + " = " + gen(c, W, Sg) + ";\n";
                bool first = true;
                Node* def = nullptr;
                bool has_def = false;
                for (Node* ci : lst(s, "Case_items")) {
                    auto es = lst(ci, "VpiExprs");
                    if (es.empty()) {
                        def = ref1(ci, "Stmt");
                        has_def = true;
                        continue;
                    }
                    std::string cond;
                    for (Node* e : es) {
                        if (!cond.empty()) cond += " || ";
                        bool handled = false;
                        if (inside && e->object_type() == OT::Range) {
                            // Never reorder bounds. A descending interval is empty.
                            auto bound = [&](bool lower) {
                                std::string x = gen(ref1(e, lower ? "Left_expr" : "Right_expr"), W, Sg);
                                if (W > 64) return cv + (Sg ? ".s" : ".u") + (lower ? "ge(" : "le(") + x + ")";
                                auto cast = [&](const std::string& v) {
                                    return Sg ? "vsim_sext(" + v + ", " + std::to_string(W) + ")" : v;
                                };
                                return "(" + cast(cv) + (lower ? " >= " : " <= ") + cast(x) + ")";
                            };
                            cond += "(" + bound(true) + " && " + bound(false) + ")";
                            continue;
                        }
                        if (inside && W > 64 && e->object_type() == OT::Constant) {
                            const auto k = parse_const(e);
                            if (std::any_of(k.b4.begin(), k.b4.end(), [](auto v) { return v != 0; })) {
                                unsupported(e, "wide case inside wildcard"); return;
                            }
                        }
                        if ((is_z || is_x || inside) && W <= 64 && e->object_type() == OT::Constant) {
                            ConstVal k = parse_const(e);
                            if (k.ok && !k.fill) {
                                uint64_t a4 = k.a4.empty() ? 0 : k.a4[0];
                                uint64_t b4 = k.b4.empty() ? 0 : k.b4[0];
                                uint64_t dc = (is_x || inside) ? b4 : (b4 & ~a4);
                                if (inside && !dc) {
                                    cond += "(" + cv + " == " + gen(e, W, Sg) + ")";
                                    continue;
                                }
                                uint64_t care = (~dc) & maskv(W);
                                cond += "((" + cv + " & " + lit(care) + ") == " + lit(a4 & care) + ")";
                                handled = true;
                            }
                        }
                        if (!handled) cond += "(" + cv + " == " + gen(e, W, Sg) + ")";
                    }
                    o += I + "  " + (first ? "" : "else ") + "if (" + cond + ") {\n";
                    gen_stmt(ref1(ci, "Stmt"), o, in + 2, comb);
                    o += I + "  }\n";
                    first = false;
                }
                if (has_def) {
                    o += I + (first ? "  {\n" : "  else {\n");
                    gen_stmt(def, o, in + 2, comb);
                    o += I + "  }\n";
                }
                o += I + "}\n";
                return;
            }
            case OT::ForStmt: {
                const std::string label = "_cont" + std::to_string(next_tmp_++);
                o += I + "{\n";
                for (Node* i0 : lst(s, "VpiForInitStmts")) gen_stmt(i0, o, in + 1, comb);
                Node* c = ref1(s, "VpiCondition");
                o += I + "  for (;;) {\n";
                if (c) {
                    SW sc = self(c);
                    o += I + "    if (!" + nz(gen(c, sc.w, false), sc.w) + ") break;\n";
                }
                loop_labels_.push_back(label);
                o += I + "    {\n";
                gen_stmt(ref1(s, "VpiStmt"), o, in + 3, comb);
                o += I + "    }\n";
                loop_labels_.pop_back();
                o += I + "    " + label + ":;\n";
                for (Node* i1 : lst(s, "VpiForIncStmts")) gen_stmt(i1, o, in + 2, comb);
                o += I + "  }\n" + I + "}\n";
                return;
            }
            case OT::ForeverStmt: {
                auto* body=ref1(s,"VpiStmt");
                if (opts_.four_state || !has_local_break(body)) {
                    unsupported(s,"FOREVER_EXIT: expected a two-state procedural loop with a local break");
                    return;
                }
                // A nested continue belongs to this loop, even when the
                // enclosing for statement uses a separate increment label.
                o+=I+"for (;;) {\n";
                ++synchronous_forever_depth_;
                loop_labels_.push_back("");
                gen_stmt(body,o,in+1,comb);
                loop_labels_.pop_back();
                --synchronous_forever_depth_;
                o+=I+"}\n";
                return;
            }
            case OT::WhileStmt: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "while (" + nz(gen(c, sc.w, false), sc.w) + ") {\n";
                loop_labels_.push_back("");
                gen_stmt(ref1(s, "VpiStmt"), o, in + 1, comb);
                loop_labels_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::DoWhile: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "do {\n";
                loop_labels_.push_back("");
                gen_stmt(ref1(s, "VpiStmt"), o, in + 1, comb);
                loop_labels_.pop_back();
                o += I + "} while (" + nz(gen(c, sc.w, false), sc.w) + ");\n";
                return;
            }
            case OT::Repeat: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                const std::string r = tmp(), n = tmp();
                // IEEE 1800 §12.7.3: a negative (signed) repeat count executes zero times.
                const std::string cnt = (sc.s && sc.w <= 64)
                    ? "static_cast<uint64_t>(std::max<int64_t>(0, " + as_i64(c) + "))"
                    : to64(gen(c, sc.w, false), sc.w);
                o += I + "for (uint64_t " + r + " = 0, " + n + " = " + cnt + "; " + r + " < " + n + "; ++" + r + ") {\n";
                loop_labels_.push_back("");
                gen_stmt(ref1(s, "VpiStmt"), o, in + 1, comb);
                loop_labels_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::Disable: {
                auto* ref = ref1(s, "VpiExpr");
                auto* target = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                if (target && block_exits_.contains(target) &&
                    (ref->name() == target->name() || target->name().empty())) {
                    o += I + "goto " + block_exits_.at(target) + ";\n";
                    return;
                }
                if (target && cur_fn_ && cur_fn_->is_task && target == cur_fn_->node) {
                    o += I + "return;\n";
                    return;
                }
                if (target &&
                    (target->object_type() == OT::NamedBegin ||
                     (target->object_type() == OT::NamedFork && is_synchronous_fork(target))) &&
                    cur_root_stmt_ && stmt_contains_node(cur_root_stmt_, target) &&
                    !has_async_fork(cur_root_stmt_)) {
                    o += I + "/* inactive synchronous block disable */ ;\n";
                    return;
                }
                if (use_coro_ && target && !non_coro_blocks_.contains(target) && coro_dq_ids_.contains(target)) {
                    const std::string top = cur_cls_ ? "_g_top->" : "";
                    o += I + top + "_dq_" + std::to_string(coro_dq_ids_.at(target)) + ".disable_all();\n";
                    return;
                }
                unsupported(s, "DISABLE_TARGET: expected enclosing synchronous block or task");
                return;
            }
            case OT::BreakStmt:
                o += I + "break;\n";
                return;
            case OT::ContinueStmt:
                if (!loop_labels_.empty() && !loop_labels_.back().empty()) o += I + "goto " + loop_labels_.back() + ";\n";
                else o += I + "continue;\n";
                return;
            case OT::ReturnStmt: {
                if (!cur_fn_) {
                    err("return outside of a function");
                    return;
                }
                if (cur_fn_->is_task) {
                    o += I + "return;\n";
                    return;
                }
                if (Node* v = ref1(s, "VpiCondition")) {
                    if (cur_fn_->fixed_result) {
                        if (!same_fixed_domain(cur_fn_->fixed_result, resolve_arr_expr(v)))
                            unsupported(v, "incompatible fixed array return expression");
                        else o += I + "return " + arr_expr_cpp(v) + ";\n";
                    } else if (cur_fn_->return_map) {
                        // A range constructor would discard the missing-key default.
                        if (!same_map_domain(cur_fn_->return_map, resolve_arr_expr(v)))
                            unsupported(v, "incompatible associative return expression");
                        else o += I + "return " + arr_expr_cpp(v) + ";\n";
                    } else if (cur_fn_->ret_akind) {
                        const std::string ac = arr_expr_cpp(v);
                        if (ac.empty()) { err("unsupported container return value"); return; }
                        o += I + "return std::remove_cvref_t<decltype(_ret)>(" + ac + ".begin(), " + ac + ".end());\n";
                    } else if (cur_fn_->ret_cls) {
                        o += I + "return " + gen_cls_expr(v, cur_fn_->ret_cls) + ";\n";
                    } else if (cur_fn_->ret_str) {
                        o += I + "return " + gen_str_expr(v) + ";\n";
                    } else if (cur_fn_->ret && cur_fn_->ret->vkind == 5) {
                        o += I + "return " + gen_event_expr(v) + ";\n";
                    } else if (cur_fn_->ret && cur_fn_->ret->vkind == 1) {
                        o += I + "return " + real_store_expr(cur_fn_->ret->is_shortreal, gen_real(v)) + ";\n";
                    } else {
                        SW sv = self(v);
                        uint32_t W = std::max(sv.w, cur_fn_->rw);
                        o += I + "return " + fit(gen(v, W, sv.s), W, false, cur_fn_->rw) + ";\n";
                    }
                } else {
                    o += I + "return _ret;\n";
                }
                return;
            }
            case OT::Assignment: {
                if (wait_prefix_ && !s->get_field_bool("VpiBlocking")) {
                    unsupported(s, "initial NBA before first edge wait requires a time-zero commit");
                    return;
                }
                Node* lhs = ref1(s, "Lhs");
                Node* rhs = ref1(s, "Rhs");
                if (lhs && lhs->object_type() == OT::BitSelect && rhs && rhs->object_type() == OT::Operation) {
                    auto args = lst(rhs, "Operands");
                    if (!args.empty() && args.front() == lhs) {
                        o += I + "{\n";
                        IndexBinding binding(*this, lhs, o, in + 1);
                        gen_assign(lhs, rhs, s->get_field_bool("VpiBlocking"), comb, o, in + 1, cur_scope_, cur_scope_);
                        o += I + "}\n";
                        return;
                    }
                }
                gen_assign(lhs, rhs, s->get_field_bool("VpiBlocking"), comb, o, in, cur_scope_, cur_scope_);
                return;
            }
            case OT::MethodTaskCall:
                if (super_new(s)) {
                    if (first_super(cur_fn_) != s) unsupported(s, "super.new must be the first constructor statement");
                    return;
                }
                if (!resolve_scope_fn(s)) {
                    o += I + "(void)(" + gen_method_call_expr(s) + ");\n";
                    return;
                }
                [[fallthrough]];
            case OT::FuncCall: // Discard the result, preserving side effects and binding.
            case OT::TaskCall: {
                if (s->name()=="constraint_mode" && cur_cls_ && !cur_cls_->find_method(s->name()) &&
                    (!cur_fn_ || !cur_fn_->is_static) && s->object_type()==OT::TaskCall &&
                    lst(s,"Tf_call_args").size()==1 && family_mode(cur_cls_,s)) {
                    o+=I+"_set_family_rule(15u,(("+gen(lst(s,"Tf_call_args").front(),32,false)+")&1ULL)!=0);\n";
                    return;
                }
                if (implicit_random(s)) {
                    o += I + "(void)(" + random_call(s, cur_cls_, "this->") + ");\n";
                    return;
                }
                Fn* f = resolve_fn(s);
                if (!f) return;
                if (use_coro_ && coro_fns_.contains(f)) {
                    unsupported(s, "coroutine task called from non-coroutine context");
                    return;
                }
                gen_fn(f);
                if (cur_rw_) {
                    cur_rw_->reads.insert(f->rwset.reads.begin(), f->rwset.reads.end());
                    cur_rw_->writes.insert(f->rwset.writes.begin(), f->rwset.writes.end());
                }
                auto args = lst(s, "Tf_call_args");
                std::string fcpp = f->owner_cls
                    ? (f->is_static && cur_cls_ != f->owner_cls ? (f->owner_cls->cpp + "::" + f->cpp) : f->cpp)
                    : (cur_cls_ ? ("_g_top->" + f->cpp) : f->cpp);
                std::string pre, post, call = fcpp + "(";
                for (size_t i = 0, emitted = 0; i < f->params.size(); ++i) {
                    if (f->bindings.contains(f->params[i])) continue;
                    if (emitted++) call += ", ";
                    const uint32_t pw = f->params[i]->w;
                    const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
                    if (sequence_input(f,i)) {
                        call += sequence_argument(s,f->params[i],i<args.size() ? args[i] : nullptr);
                        continue;
                    }
                    if (f->params[i]->parr && i < args.size()) call += arr_expr_cpp(args[i]);
                    else if (dir == 1) call += gen_input_arg(f->params[i], i < args.size() ? args[i] : nullptr);
                    else if (f->params[i]->vkind == 3 || f->params[i]->vkind == 5) {
                        const std::string tv = tmp();
                        pre += I + "  " + sig_cpp_type(f->params[i], false) + " " + tv +
                               (dir == 3 && i < args.size() ? (" = " + (f->params[i]->vkind == 5 ? gen_event_expr(args[i]) : gen_cls_expr(args[i], f->params[i]->cls))) : "") + ";\n";
                        call += tv;
                        if (i < args.size()) post += I + "  " + copy_object_output(args[i], f->params[i], tv) + "\n";
                    } else if (f->params[i]->vkind == 2) {
                        const std::string tv = tmp();
                        pre += I + "  std::string " + tv + (dir == 3 && i < args.size() ? (" = " + gen_str_expr(args[i])) : "") + ";\n";
                        call += tv;
                        if (i < args.size()) post += I + "  " + copy_object_output(args[i], f->params[i], tv) + "\n";
                    } else if (f->params[i]->vkind == 1) {
                        const std::string tv = tmp();
                        const std::string rtp = sig_cpp_type(f->params[i], false);
                        if (dir == 3 && i < args.size()) {
                            pre += I + "  " + rtp + " " + tv + " = " + real_store_expr(f->params[i]->is_shortreal, gen_real(args[i])) + ";\n";
                        } else {
                            pre += I + "  " + rtp + " " + tv + "{};\n";
                        }
                        call += tv;
                        if (i < args.size()) {
                            const std::string dv = f->params[i]->is_shortreal
                                ? ("vsim_rt::sv_bits_to_shortreal(" + tv + ")")
                                : ("std::bit_cast<double>(" + tv + ")");
                            if (args[i]->object_type() == OT::HierPath) {
                                ClsAccess ca = resolve_cls_hier(args[i]);
                                if (ca.ok && ca.field_sig) {
                                    const std::string rv = ca.field_sig->vkind == 1
                                        ? real_store_expr(ca.field_sig->is_shortreal, dv)
                                        : ("static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(std::llround(" + dv + "))");
                                    post += I + "  " + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" + rv + ");\n";
                                }
                            } else if (is_real_expr(args[i])) {
                                LV lv = parse_lv(args[i]);
                                emit_store(lv, real_store_expr(is_shortreal_expr(args[i]), dv), false, comb, post, in + 1);
                            } else {
                                LV lv = parse_lv(args[i]);
                                emit_store(lv, fit("static_cast<uint64_t>(std::llround(" + dv + "))", 64, true, lv.w), false, comb, post, in + 1);
                            }
                        }
                    } else {
                        const std::string tv = tmp();
                        if (dir == 3 && i < args.size()) {
                            SW a = self(args[i]);
                            uint32_t W = std::max(a.w, pw);
                            pre += I + "  " + ty(pw) + " " + tv + " = " + fit(gen(args[i], W, a.s), W, false, pw) + ";\n";
                        } else {
                            pre += I + "  " + ty(pw) + " " + tv + " = " + zeroc(pw) + ";\n";
                        }
                        call += tv;
                        if (i < args.size()) {
                            LV lv = parse_lv(args[i]);
                            emit_store(lv, fit(tv, pw, f->params[i]->sgn, lv.w), false, comb, post, in + 1);
                        }
                    }
                }
                o += I + "{\n" + pre + I + "  " + call + ");\n" + post + I + "}\n";
                return;
            }
            case OT::SysFuncCall:
                // A void cast discards a function's status, never its
                // side effects. Only a bare $cast invokes task semantics.
                if (s->name() == "$cast") o += I + "(void)(" + gen_self(s, self(s)) + ");\n";
                else unsupported(s, "discarded system function " + s->name());
                return;
            case OT::SysTaskCall: {
                std::string nm = s->name();
                auto args = lst(s, "Tf_call_args");
                const std::string ctx_owner = cur_cls_ ? "_g_top->" : "";
                if (trace_task(s, o, I, ctx_owner)) return;
                if (nm=="$random" || nm=="$urandom") {
                    o+=I+"(void)("+system_random(s)+");\n";
                    return;
                }
                // Termination belongs to the model, including calls from worker threads.
                if (nm == "$cast") {
                    if (args.size() != 2) {
                        unsupported(s, "$cast requires a destination and a source");
                        return;
                    }
                    if (auto check = checked_cast(args[0], args[1], comb); !check.empty()) {
                        o += I + "if (!(" + check + ")) {\n";
                        if (compat()) {
                            o += I + "  const bool _halt = " + ctx_owner + "_ctx->reportCastFailure(\"" +
                                 cstr(s->file) + "\", " + std::to_string(s->line_no) + ", \"" +
                                 cstr(format_scope()) + "\");\n";
                            o += I + "  " + ctx_owner + "_record_task(true, _halt);\n";
                        } else o += I + "  " + ctx_owner + "_aborted = true;\n";
                        o += I + "}\n";
                    } else {
                        gen_assign(args[0], args[1], true, comb, o, in, cur_scope_, cur_scope_);
                    }
                    return;
                }
                if (nm == "$finish" || nm == "$exit") {
                    o += I + ctx_owner + "_record_task(false, true);\n";
                    return;
                }
                if (nm == "$stop" || nm == "$fatal" || nm == "$error") {

                    size_t first = (nm == "$fatal" && !args.empty()) ? 1 : 0;
                    if (compat() && args.size() > first) o += gen_print(args, first, true, 'd', I);
                    if (nm != "$error") {
                        // Verilator-style location report so a failing check is identifiable (`%Error: file:line: Verilog $stop`)
                        const std::string ctx_t = cur_cls_ ? "(Verilated::defaultContextp() ? Verilated::defaultContextp()->time() : 0ULL)" : "(_ctx ? _ctx->time() : 0ULL)";
                        std::string loc = s->file.empty() ? std::string("<unknown>") : s->file;
                        std::string esc;
                        for (char ch : loc) { if (ch == '%') esc += "%%"; else if (ch == '\\') esc += '/'; else esc += ch; }
                        o += I + "vsim_rt::sv_print(true, 'd', {vsim_rt::FmtArg::str(\"%%" + std::string(nm == "$fatal" ? "Fatal" : "Error") + ": " + cstr(esc) + ":" +
                             std::to_string(s->line_no) + ": Verilog " + nm + "\")}, " + ctx_t + ");\n";
                    }
                    // IEEE 1800 / Verilator semantics: `$stop` and `$fatal` halt simulation at once (Verilator exits non-zero);
                    // statements after them must not run. `$error` only reports.
                    if (nm != "$error") o += I + "std::fflush(stdout);\n";
                    o += I + ctx_owner + "_record_task(true, " + (nm == "$error" ? "false" : "true") + ");\n";
                    return;
                }
                if (nm == "$sformat" && args.size() >= 2 && compat()) {
                    const std::string ctx_t = cur_cls_ ? "(Verilated::defaultContextp() ? Verilated::defaultContextp()->time() : 0ULL)" : "(_ctx ? _ctx->time() : 0ULL)";
                    std::string expr = "vsim_rt::sv_format_str({" + gen_fmt_list(args, 1) + "}, " + ctx_t + ")";
                    if (args[0]->object_type() == OT::RefObj) {
                        Ref dr = resolve_ref(args[0]);
                        if (dr.sig && dr.sig->vkind == 2) {
                            o += I + rd_raw(dr.sig) + " = " + expr + ";\n";
                            return;
                        }
                    }
                    { TgtInfo ti = tgt_info(args[0]); store_str(ti, expr, o, in, comb); }
                    return;
                }
                if (compat()) {
                    if (gen_io_print(nm, args, I, o, in, comb)) return;
                    if (nm == "$c" || nm == "$cpure") {
                        std::string code;
                        for (Node* a : args) {
                            if (a->object_type() == OT::Constant && a->get_field_string("VpiValue").rfind("STRING:", 0) == 0) code += a->get_field_string("VpiValue").substr(7);
                            else { SW sw = self(a); code += "(" + gen(a, std::max<uint32_t>(sw.w, 1), sw.s) + ")"; }
                        }
                        o += I + code + ";\n";
                        return;
                    }
                    std::string io = gen_io_func(nm, args);
                    if (!io.empty()) { o += I + "(void)" + io + ";\n"; return; }
                }
                if (nm == "vfe.event.trigger" || nm == "vfe.event.nbtrigger") {
                    if (!use_coro_ || !compat() || args.empty()) {
                        unsupported(s, "named event trigger requires coroutine scheduler");
                        return;
                    }
                    const std::string top = cur_cls_ ? "_g_top->" : "";
                    const std::string ev_c = gen_event_expr(args[0]);
                    if (nm == "vfe.event.trigger") {
                        o += I + "(" + ev_c + ").trigger(" + top + "_coro_now(), &" + top + "_coro_sched);\n";
                    } else {
                        std::string ticks = "0ULL";
                        if (args.size() >= 2 && args[1]) {
                            if (is_real_expr(args[1])) {
                                ticks = "static_cast<uint64_t>(std::llround(std::max(0.0, static_cast<double>(" + gen_real(args[1]) + ")) * static_cast<double>(" + std::to_string(ticks_per_unit()) + "ULL)))";
                            } else {
                                SW dsw = self(args[1]);
                                uint32_t dw = std::max<uint32_t>(dsw.w, 1);
                                std::string dv = gen(args[1], dw, dsw.s);
                                std::string te = (dsw.s && dsw.w <= 64)
                                    ? ("static_cast<uint64_t>(std::max<int64_t>(0, " + as_i64(args[1]) + "))")
                                    : ("static_cast<uint64_t>(" + to64(dv, dw) + ")");
                                ticks = "((" + te + ") * " + std::to_string(ticks_per_unit()) + "ULL)";
                            }
                        }
                        o += I + "(" + ev_c + ").nbtrigger(" + top + "_coro_now(), " + ticks + ", &" + top + "_coro_sched);\n";
                    }
                    return;
                }
                if (nm == "vfe.event.nbtrigger_ev" || nm == "vfe.event.wait_order") {
                    unsupported(s, nm + " requires coroutine execution");
                    return;
                }
                static const std::unordered_map<std::string, std::pair<bool, char>> kPrint = {
                    {"$display", {true, 'd'}}, {"$displayb", {true, 'b'}}, {"$displayo", {true, 'o'}}, {"$displayh", {true, 'h'}},
                    {"$write", {false, 'd'}}, {"$writeb", {false, 'b'}}, {"$writeo", {false, 'o'}}, {"$writeh", {false, 'h'}},
                    {"$info", {true, 'd'}}, {"$warning", {true, 'd'}}};
                if (auto pk = kPrint.find(nm); pk != kPrint.end() && compat()) o += gen_print(args, 0, pk->second.first, pk->second.second, I);
                else if (!kPrint.count(nm)) unsupported(s, "system task " + nm);
                return;
            }
            case OT::AssertStmt:
            case OT::Assume:
            case OT::Cover:
            case OT::Restrict: {
                // Procedural concurrent assertion: register with module SVA list once.
                bool dup = false;
                for (auto& p : sva_items_) if (p.first == s) { dup = true; break; }
                if (!dup) sva_items_.push_back({s, cur_scope_});
                return;
            }
            case OT::ImmediateAssert:
            case OT::ImmediateAssume:
            case OT::ImmediateCover: {
                if (!opts_.assertions) return;
                Node* c = ref1(s, "Expr");
                if (!c) { unsupported(s, "missing immediate assertion expression"); return; }
                const bool cover = s->object_type() == OT::ImmediateCover;
                SW sc = self(c);
                const std::string owner = cur_cls_ ? "_g_top->" : "";
                // Disabled assertions must not evaluate expressions or run either action.
                const auto enabled = compat() ? owner + "_ctx->assertOn()" : std::string("vsim_rt::sv_assert_on()");
                o += I + "if (" + enabled + ") {\n";
                o += I + "if (" + nz(gen(c, std::max<uint32_t>(sc.w, 1), false), std::max<uint32_t>(sc.w, 1)) + ") {\n";
                o += I + "  ++" + owner + (cover ? "_sva_cover_count" : "_sva_pass_count") + ";\n";
                if (Node* ps = ref1(s, "Stmt")) gen_stmt(ps, o, in + 1, comb);
                o += I + "}";
                if (!cover) {
                    o += " else {\n";
                    o += I + "  ++" + owner + "_sva_fail_count;\n";
                    if (Node* es = ref1(s, "Else_stmt")) gen_stmt(es, o, in + 1, comb);
                    else {
                        const std::string ctx = owner + "_ctx";
                        if (compat()) o += I + "  vsim_rt::sv_print(true, 'd', {vsim_rt::FmtArg::str(\"%%Error: Assertion failed\")}, " + ctx + " ? " + ctx + "->time() : 0ULL);\n";
                        o += I + "  " + owner + "_record_task(true, true);\n";
                    }
                    o += I + "}";
                }
                o += "\n" + I + "}\n";
                return;
            }
            case OT::EventStmt: {
                if (!use_coro_ || !compat()) {
                    unsupported(s, "named event trigger requires coroutine scheduler");
                    return;
                }
                const std::string top = cur_cls_ ? "_g_top->" : "";
                Node* ne = ref1(s, "Named_event");
                std::string ev_c;
                if (ne) {
                    if (auto it = sig_by_node_.find(ne); it != sig_by_node_.end() && it->second->vkind == 5) {
                        ev_c = rd(it->second);
                    } else if (!ne->name().empty()) {
                        Ref r = lookup_name(ne->name(), cur_scope_);
                        if (r.sig && r.sig->vkind == 5) ev_c = rd(r.sig);
                        else if (cur_cls_) {
                            if (Sig* cf = cur_cls_->find_field(ne->name()); cf && cf->vkind == 5) ev_c = cf->cpp;
                        }
                    }
                }
                if (ev_c.empty()) {
                    unsupported(s, "unresolved named event trigger target");
                    return;
                }
                if (s->get_field_bool("VpiBlocking"))
                    o += I + "(" + ev_c + ").trigger(" + top + "_coro_now(), &" + top + "_coro_sched);\n";
                else
                    o += I + "(" + ev_c + ").nbtrigger(" + top + "_coro_now(), 0ULL, &" + top + "_coro_sched);\n";
                return;
            }
            case OT::EventControl:
                unsupported(s, "event_control requires a direct scalar initial-process suspension");
                return;
            case OT::WaitStmt:
                unsupported(s, "conditional wait requires a straight-line timed initial process");
                return;
            case OT::DelayControl:
                if (synchronous_forever_depth_) {
                    unsupported(s,"FOREVER_TIMING: cannot suspend a synchronous forever loop");
                    return;
                }
                if (active_block_arrays_) {
                    unsupported(s, "delay across automatic map lifetime or sequence lifetime");
                    return;
                }
                if (opts_.require_executable_timing) {
                    unsupported(s, "procedural delay context=" + delay_context(s));
                    return;
                }
                gen_stmt(ref1(s, "Stmt"), o, in, comb);
                return;
            case OT::Force:
            case OT::Release: {
                // IEEE 1800 §10.6.2 (whole-signal targets): `force` overrides every other store until `release`;
                // a released net re-takes its drivers, a released variable keeps the forced value.
                Node* l = ref1(s, "Lhs");
                LV lv = parse_lv(l);
                std::vector<const LV*> leaves;
                std::function<void(const LV&)> flat = [&](const LV& x) { if (x.concat) for (const LV& p : x.parts) flat(p); else leaves.push_back(&x); };
                flat(lv);
                for (const LV* x : leaves)
                    if (!x->sig || x->sig->local || ((x->sig->w > 64 || x->sig->vkind != 0) && x->slice)) { err("unsupported force/release target"); return; }
                any_force_ = true;
                const std::string P = cur_cls_ ? "_g_top->" : "";
                const bool isf = s->object_type() == OT::Force;
                Node* rhs = isf ? ref1(s, "Rhs") : nullptr;
                Sig* source = rhs && rhs->object_type() == OT::RefObj ? resolve_ref(rhs).sig : nullptr;
                if (isf) {
                    if (rhs && rhs->object_type() == OT::Constant) {
                        for (const LV* x : leaves) {
                            if (force_links_.contains(x->sig->id)) {
                                if (x->slice) unsupported_live_force_ = s;
                                else o += I + P + "_force_from" + std::to_string(x->sig->id) + " = -1;\n";
                            }
                        }
                    } else if (lv.concat || !lv.sig || lv.slice || lv.sig->vkind || lv.sig->w > 64 || cur_cls_ || comb ||
                               !source || source->local || source->is_net || source->vkind || source->w != lv.sig->w) {
                        unsupported_live_force_ = s;
                    } else {
                        force_links_[lv.sig->id][source->id] = {lv.sig, source};
                        if (force_links_.contains(lv.sig->id))
                            o += I + "_force_from" + std::to_string(lv.sig->id) + " = " +
                                 std::to_string(source->id) + ";\n";
                    }
                } else {
                    for (const LV* x : leaves) {
                        if (force_links_.contains(x->sig->id)) {
                            if (x->slice) unsupported_live_force_ = s;
                            else o += I + P + "_force_from" + std::to_string(x->sig->id) + " = -1;\n";
                        }
                    }
                }
                if (isf) {
                    Node* r = ref1(s, "Rhs");
                    SW rs = self(r);
                    const uint32_t W = std::max(rs.w, lv.w);
                    in_force_ = true;
                    emit_store(lv, fit(gen(r, W, rs.s), W, rs.s, lv.w), false, false, o, in);
                    in_force_ = false;
                }
                bool net = false;
                for (const LV* x : leaves) {
                    Sig* fs = x->sig;
                    fs->forced = true;
                    net = net || fs->is_net;
                    const std::string fz = P + "fz" + std::to_string(fs->id);
                    std::string m = (fs->w > 64 || fs->vkind != 0) ? std::string("~uint64_t{0}") : lit(maskv(fs->w));
                    if (x->slice) m = "((" + lit(maskv(x->w)) + " << (" + x->lo + ")) & " + lit(maskv(fs->w)) + ")";
                    o += I + fz + (isf ? " |= " + m : " &= ~" + m) + ";\n";
                    if (isf && fs->w <= 64 && fs->vkind == 0) o += I + P + "fv" + std::to_string(fs->id) + " = (" + P + "fv" + std::to_string(fs->id) + " & ~" + m + ") | (static_cast<uint64_t>(" + P + fs->cpp + ") & " + m + ");\n";
                }
                if (!isf && net) o += I + P + "_force_settle();\n";
                return;
            }
            default:
                err(std::string("unsupported statement ") + std::string(s->class_name()));
                return;
        }
    }

    // ---------------- file I/O and misc system tasks/functions ($fopen, $fscanf, $readmemh, $timeformat, ...) ----------------
    bool uses_post_ = false;  // $strobe/$monitor used: eval() must flush the postponed region
    std::string ctx_ptr() const { return cur_cls_ ? "Verilated::defaultContextp()" : "_ctx"; }
    static std::string r32(const std::string& x) { return "(static_cast<uint64_t>(static_cast<int64_t>(" + x + ")) & 0xffffffffULL)"; }
    std::string fdx(Node* n) { return "vsim_rt::sv_u32(" + as_i64(n) + ")"; }
    std::string str_arg(Node* n) {
        if (n->object_type() != OT::Constant && !is_str_expr(n)) {
            SW s = self(n);
            if (s.w > 64) return "vsim_rt::sv_words_to_str((" + gen(n, s.w, false) + ").w, " + std::to_string(s.w) + ")";
        }
        return gen_str_expr(n);
    }
    struct TgtInfo { bool str = false, real = false; Sig* sig = nullptr; LV lv; uint32_t w = 0; };
    TgtInfo tgt_info(Node* t) {
        TgtInfo ti;
        if (t && t->object_type() == OT::RefObj) {
            Ref r = resolve_ref(t);
            if (r.sig && r.sig->vkind == 2) { ti.str = true; ti.sig = r.sig; return ti; }
            if (r.sig && r.sig->vkind == 1) ti.real = true;
        }
        ti.lv = parse_lv(t);
        if (ti.lv.arr && !ti.lv.slice && ti.lv.arr->elem_is_real) ti.real = true;
        ti.w = ti.real ? 64 : ti.lv.w;
        return ti;
    }
    void store_str(const TgtInfo& ti, const std::string& se, std::string& o, int in, bool comb) {
        if (ti.str) { o += ind_s(in) + rd_raw(ti.sig) + " = " + se + ";\n"; return; }
        const std::string w = std::to_string(ti.w);
        emit_store(ti.lv, ti.w <= 64 ? "vsim_rt::sv_pack64(" + se + ", " + w + ")" : "vsim_rt::sv_str_to_wide<" + ty(ti.w) + ">(" + se + ", " + w + ")", false, comb, o, in);
    }
    void store_scan(const TgtInfo& ti, const std::string& so, std::string& o, int in, bool comb) {
        if (ti.str) { o += ind_s(in) + rd_raw(ti.sig) + " = vsim_rt::sv_so_str(" + so + ");\n"; return; }
        const std::string w = std::to_string(ti.w);
        std::string v = ti.real ? "vsim_rt::sv_so_real(" + so + ")"
                      : ti.w <= 64 ? "vsim_rt::sv_so_u64(" + so + ", " + w + ")"
                                   : "vsim_rt::sv_so_wide<" + ty(ti.w) + ">(" + so + ", " + w + ")";
        emit_store(ti.lv, v, false, comb, o, in);
    }
    // $fscanf / $sscanf
    std::string gen_scan(bool from_file, std::span<Node* const> args) {
        if (args.size() < 2) return "0ULL";
        std::string b = "[&]() -> uint64_t {\n";
        b += "  vsim_rt::sv_modname_ref() = \"top." + cstr(top_def_name_) + "\";\n";
        b += "  vsim_rt::sv_design_time() = {" + std::to_string(top_tunit_) + ", " + std::to_string(top_tprec_) + "};\n";
        b += "  const std::string _sf = " + str_arg(args[1]) + ";\n";
        b += "  vsim_rt::ScanSrc _src;\n";
        std::string _keep;
        if (from_file) { b += "  _src.f = vsim_rt::sv_fp(" + fdx(args[0]) + ");\n  if (!_src.f) return 0xffffffffULL;\n"; }
        else { b += "  const std::string _ss = " + str_arg(args[0]) + ";\n  _src.s = &_ss;\n"; }
        std::vector<TgtInfo> ts;
        std::string wd;
        for (size_t i = 2; i < args.size(); ++i) { ts.push_back(tgt_info(args[i])); wd += (i > 2 ? ", " : "") + std::to_string(ts.back().str ? 0u : ts.back().w); }
        b += "  std::vector<uint32_t> _wd{" + wd + "};\n  std::vector<vsim_rt::ScanOut> _so(" + std::to_string(ts.size()) + ");\n";
        b += "  const int _n = vsim_rt::sv_scan(_src, _sf, _wd, _so);\n";
        for (size_t i = 0; i < ts.size(); ++i) {
            b += "  if (_so[" + std::to_string(i) + "].set) {\n";
            store_scan(ts[i], "_so[" + std::to_string(i) + "]", b, 2, false);
            b += "  }\n";
        }
        b += "  return " + r32("_n") + ";\n}()";
        return b;
    }
    // Array element access helpers for $fread / $readmem / $writemem.
    std::string arr_size_expr(Arr* a) { return a->akind == 0 ? std::to_string(a->depth) + "LL" : "static_cast<int64_t>(" + acc_arr(a) + ".size())"; }
    std::string gen_fread(std::span<Node* const> args) {
        if (args.size() < 2) return "0ULL";
        auto have = [&](size_t i) { return i < args.size() && args[i] != nullptr; };
        Arr* a = resolve_arr_expr(args[0]);
        const std::string fd = fdx(args[1]);
        const std::string st = have(2) ? as_i64(args[2]) : "0", cn = have(3) ? as_i64(args[3]) : "0";
        const std::string hs = have(2) ? "true" : "false", hc = have(3) ? "true" : "false";
        std::string b = "[&]() -> uint64_t {\n";
        if (a && a->akind <= 2 && !a->elem_is_str) {
            note_write(a->id);
            const std::string T = stype(a->ew);
            b += "  const int64_t _sz = " + arr_size_expr(a) + ";\n";
            b += "  auto _set = [&](int64_t _e, int _sh, int _c, bool _f) {\n    if (_e < 0 || _e >= _sz) return;\n    auto& _x = " + acc_arr(a) + "[_e];\n";
            if (a->ew > 64) b += "    if (_f) _x = " + T + "{};\n    _x.w[_sh / 64] |= static_cast<uint64_t>(_c) << (_sh % 64);\n    _x.norm();\n";
            else b += "    if (_f) _x = 0;\n    _x = static_cast<" + T + ">(static_cast<uint64_t>(_x) | ((static_cast<uint64_t>(_c) << _sh) & " + lit(maskv(a->ew)) + "));\n";
            b += "  };\n";
            b += "  return vsim_rt::sv_fread(" + std::to_string(a->ew) + ", " + std::to_string(a->akind == 0 ? a->lo : 0) + ", _sz, " + fd + ", " + hs + ", " + st + ", " + hc + ", " + cn + ", _set);\n}()";
            return b;
        }
        TgtInfo ti = tgt_info(args[0]);
        const uint32_t W = ti.w;
        b += "  " + ty(W) + " _v = " + (W > 64 ? "{}" : "0") + ";\n";
        b += "  auto _set = [&](int64_t _e, int _sh, int _c, bool _f) {\n    if (_e != 0) return;\n";
        if (W > 64) b += "    if (_f) _v = {};\n    _v.w[_sh / 64] |= static_cast<uint64_t>(_c) << (_sh % 64);\n    _v.norm();\n";
        else b += "    if (_f) _v = 0;\n    _v |= (static_cast<uint64_t>(_c) << _sh) & " + lit(maskv(W)) + ";\n";
        b += "  };\n";
        b += "  const uint64_t _r = vsim_rt::sv_fread(" + std::to_string(W) + ", 0, 1, " + fd + ", false, 0, false, 0, _set);\n";
        b += "  if (_r) {\n";
        emit_store(ti.lv, "_v", false, false, b, 2);
        b += "  }\n  return _r;\n}()";
        return b;
    }
    std::string gen_readmem(const std::string& fnm, std::span<Node* const> args) {
        if (args.size() < 2 || args.size() > 4) { err("invalid argument count for " + fnm); return "0ULL"; }
        const std::string read_end = std::string("  })) ") + (cur_cls_ ? "_g_top->" : "") + "_record_task(true, true);\n";
        auto have = [&](size_t i) { return i < args.size() && args[i] != nullptr; };
        Arr* a = resolve_arr_expr(args[1]);
        if (!a || a->akind > 3 || a->elem_is_str || a->assoc_str_key) { err("unsupported $" + fnm.substr(1) + " target"); return "0ULL"; }
        const bool rd_ = fnm.rfind("$readmem", 0) == 0, hex = fnm.back() == 'h';
        if (a->akind == 3) {
            // Associative array: sparse, keyed by address.
            if (a->key_cls || a->key_width > 64 || a->elem_cls || a->elem_is_real) {
                unsupported(args[1], "memory file requires an integral address up to 64 bits and packed elements");
                return {};
            }
            if (!rd_ && have(2)) {
                unsupported(args[1], "bounded associative memory file output");
                return {};
            }
            const std::string T = stype(a->ew), ac = acc_arr(a);
            const std::string st = have(2) ? as_i64(args[2]) : "0", fi = have(3) ? as_i64(args[3]) : "0";
            const std::string rad = hex ? "'h'" : "'b'";
            const std::string nd = std::to_string(hex ? (a->ew + 3) / 4 : a->ew);
            std::string b = "[&]() -> uint64_t {\n  const std::string _fn = " + str_arg(args[0]) + ";\n";
            if (rd_) {
                note_write(a->id);
                // A memory file updates the addresses it contains. Preserve
                // unrelated entries and the fallback, including on open failure.
                b += "  if (!vsim_rt::sv_readmem(_fn, " + std::string(hex ? "true" : "false") + ", " + std::to_string(a->ew) + ", 0, INT64_MAX, " +
                     (have(2) ? "true" : "false") + ", " + st + ", " + (have(3) ? "true" : "false") + ", " + fi + ", [&](int64_t _i, const std::vector<uint64_t>& _w) {\n";
                if (a->ew > 64) b += "    " + T + " _t{}; for (unsigned _k = 0; _k < " + T + "::Words; ++_k) _t.w[_k] = _w[_k]; _t.norm(); " + ac + "[_i] = _t;\n";
                else b += "    " + ac + "[_i] = static_cast<" + T + ">(_w[0]);\n";
                b += read_end;
            } else {
                // The implicit first address is zero. Only discontinuities
                // need @ markers. Unsigned successor arithmetic avoids overflow.
                b += "  std::ofstream _o(_fn, std::ios::binary);\n  uint64_t _next = 0;\n  for (const auto& [_k, _v] : " + ac +
                     ") {\n    const uint64_t _addr = static_cast<uint64_t>(_k);\n"
                     "    if (_addr != _next) _o << \"@\" << std::hex << _addr << std::dec << \"\\n\";\n    _next = _addr + 1;\n";
                if (a->ew > 64) b += "    _o << vsim_rt::fmt_digits(vsim_rt::FmtArg::wide(_v.w, " + std::to_string(a->ew) + ", false), " + rad + ", false, " + nd + ") << \"\\n\";\n";
                else b += "    _o << vsim_rt::fmt_digits(vsim_rt::FmtArg::u64(static_cast<uint64_t>(_v), " + std::to_string(a->ew) + ", false), " + rad + ", false, " + nd + ") << \"\\n\";\n";
                b += "  }\n";
            }
            return b + "  return 0ULL;\n}()";
        }
        const std::string T = stype(a->ew);
        const std::string lo = a->akind == 0 ? std::to_string(a->lo) : "0";
        const std::string st = have(2) ? as_i64(args[2]) : "0", fi = have(3) ? as_i64(args[3]) : "0";
        const std::string common = std::string(hex ? "true" : "false") + ", " + std::to_string(a->ew) + ", " + lo + ", " + arr_size_expr(a) + ", " +
                                   (have(2) ? "true" : "false") + ", " + st + ", " + (have(3) ? "true" : "false") + ", " + fi;
        std::string b = "[&]() -> uint64_t {\n  const std::string _fn = " + str_arg(args[0]) + ";\n";
        if (rd_) {
            note_write(a->id);
            b += "  if (!vsim_rt::sv_readmem(_fn, " + common + ", [&](int64_t _i, const std::vector<uint64_t>& _w) {\n    if (_i < 0 || _i >= " + arr_size_expr(a) + ") return;\n";
            if (a->ew > 64) b += "    " + T + " _t{}; for (unsigned _k = 0; _k < " + T + "::Words; ++_k) _t.w[_k] = _w[_k]; _t.norm(); " + acc_arr(a) + "[_i] = _t;\n";
            else b += "    " + acc_arr(a) + "[_i] = static_cast<" + T + ">(_w[0]);\n";
            b += read_end;
        } else {
            b += "  vsim_rt::sv_writemem(_fn, " + common + ", [&](int64_t _i) -> std::vector<uint64_t> {\n";
            if (a->ew > 64) b += "    const auto& _x = " + acc_arr(a) + "[_i]; return std::vector<uint64_t>(_x.w, _x.w + " + T + "::Words);\n";
            else b += "    return std::vector<uint64_t>{static_cast<uint64_t>(" + acc_arr(a) + "[_i])};\n";
            b += "  });\n";
        }
        return b + "  return 0ULL;\n}()";
    }
    // A trace request belongs to the executing model. The generated host
    // samples settled signals once per tick, including the terminating tick.
    bool trace_task(Node* s, std::string& out, const std::string& indent, const std::string& owner = {}) {
        if (!opts_.emit_trace || !s->name().starts_with("$dump")) return false;
        const auto args = lst(s, "Tf_call_args");
        if (s->name() == "$dumpfile" && args.size() == 1 && args[0] && args[0]->object_type() == OT::Constant) {
            const auto path = args[0]->get_field_string("VpiValue");
            if (path.starts_with("STRING:") && path.size() > 7) {
                out += indent + owner + "_ctx->requestDumpFile(vsim_rt::fmt_unescape(\"" + clit(path.substr(7)) + "\"));\n";
                return true;
            }
        }
        if (s->name() == "$dumpvars" && args.size() <= 2) {
            bool full = args.empty();
            if (!full && args[0] && args[0]->object_type() == OT::Constant) {
                const auto depth = parse_const(args[0]);
                full = depth.ok && depth.w <= 64 && !depth.v() &&
                       std::ranges::all_of(depth.b4, [](auto word) { return word == 0; });
            }
            if (full && (args.size() < 2 || (args[1] && args[1]->name() == scope_meta_.front().name))) {
                out += indent + owner + "_ctx->requestDumpVars();\n";
                return true;
            }
        }
        unsupported(s, "VCD tracing supports a literal $dumpfile and full-design $dumpvars");
        return true;
    }

    // Returns the C++ expression for an I/O-style system function/task, or "" when `fnm` is not one of them.
    std::string gen_io_func(const std::string& fnm, std::span<Node* const> args) {
        auto have = [&](size_t i) { return i < args.size() && args[i] != nullptr; };
        const std::string cp = ctx_ptr();
        auto blk = [&](const std::string& body) { return "[&]() -> uint64_t { " + body + " return 0ULL; }()"; };
        if (fnm == "$fopen") {
            if (!have(0)) return "0ULL";
            return "static_cast<uint64_t>(vsim_rt::sv_fopen(" + str_arg(args[0]) + ", " + (have(1) ? str_arg(args[1]) : "std::string()") + ", " + (have(1) ? "true" : "false") + "))";
        }
        if (fnm == "$isunbounded") {
            if (!have(0)) return "0ULL";
            Node* a = args[0];
            if (a->object_type() == OT::Constant && a->get_field_string("VpiValue") == "STRING:$") return "1ULL";
            if (a->object_type() == OT::RefObj) {
                Node* act = a->get_field_ref("Actual_group");
                if (act && act->get_field_string("VpiValue") == "STRING:$") return "1ULL";
                if (act && ref1(act, "Expr") && ref1(act, "Expr")->get_field_string("VpiValue") == "STRING:$") return "1ULL";
                if (a->get_field_string("VpiValue") == "STRING:$") return "1ULL";
            }
            return "0ULL";
        }
        if (fnm == "$c" || fnm == "$cpure" || (fnm.size() > 2 && fnm[1] == 'c' && std::all_of(fnm.begin() + 2, fnm.end(), [](char ch) { return std::isdigit(static_cast<unsigned char>(ch)); }))) {
            std::string code;
            for (Node* a : args) {
                if (a->object_type() == OT::Constant && a->get_field_string("VpiValue").rfind("STRING:", 0) == 0) code += a->get_field_string("VpiValue").substr(7);
                else { SW sw = self(a); code += "(" + gen(a, std::max<uint32_t>(sw.w, 1), sw.s) + ")"; }
            }
            return "static_cast<uint64_t>(" + code + ")";
        }
        if (fnm == "$fclose") return have(0) ? blk("vsim_rt::sv_fclose(" + fdx(args[0]) + ");") : "0ULL";
        if (fnm == "$fflush") return blk(have(0) ? "vsim_rt::sv_fflush(" + fdx(args[0]) + ", false);" : "vsim_rt::sv_fflush(0, true);");
        if (fnm == "$feof") return have(0) ? "static_cast<uint64_t>(vsim_rt::sv_feof(" + fdx(args[0]) + "))" : "1ULL";
        if (fnm == "$fgetc") return have(0) ? r32("vsim_rt::sv_fgetc(" + fdx(args[0]) + ")") : r32("-1");
        if (fnm == "$ungetc" && args.size() >= 2) return r32("vsim_rt::sv_ungetc(" + as_i64(args[0]) + ", " + fdx(args[1]) + ")");
        if (fnm == "$ftell") return have(0) ? r32("vsim_rt::sv_ftell(" + fdx(args[0]) + ")") : r32("-1");
        if ((fnm == "$rewind" || fnm == "$frewind") && have(0)) return r32("vsim_rt::sv_rewind(" + fdx(args[0]) + ")");
        if (fnm == "$fseek" && args.size() >= 3) return r32("vsim_rt::sv_fseek(" + fdx(args[0]) + ", " + as_i64(args[1]) + ", " + as_i64(args[2]) + ")");
        if (fnm == "$ferror" && args.size() >= 2) {
            TgtInfo ti = tgt_info(args[1]);
            std::string b = "[&]() -> uint64_t {\n  std::string _m;\n  const int64_t _r = vsim_rt::sv_ferror(" + fdx(args[0]) + ", _m);\n";
            store_str(ti, "_m", b, 1, false);
            return b + "  return " + r32("_r") + ";\n}()";
        }
        if (fnm == "$fgets" && args.size() >= 2) {
            TgtInfo ti = tgt_info(args[0]);
            std::string b = "[&]() -> uint64_t {\n  const std::string _l = vsim_rt::sv_fgets(" + fdx(args[1]) + ", " + (ti.str ? std::string("0") : std::to_string(ti.w / 8)) + ");\n  if (_l.empty()) return 0ULL;\n";
            store_str(ti, "_l", b, 1, false);
            return b + "  return static_cast<uint64_t>(_l.size());\n}()";
        }
        if (fnm == "$fscanf") return gen_scan(true, args);
        if (fnm == "$sscanf") return gen_scan(false, args);
        if (fnm == "$fread") return gen_fread(args);
        if (fnm == "$readmemb" || fnm == "$readmemh" || fnm == "$writememb" || fnm == "$writememh") return gen_readmem(fnm, args);
        if (fnm == "$system") return have(0) ? r32("vsim_rt::sv_system(" + str_arg(args[0]) + ")") : "0ULL";
        if (fnm == "$timeformat") {
            // Omitted arguments retain the current formatting settings.
            std::string body = "auto& _t = vsim_rt::sv_timefmt(); _t.tick_exp = " + std::to_string(top_tprec_) + ";";
            if (have(0)) body += " _t.set = true; _t.units = static_cast<int>(" + as_i64(args[0]) + ");";
            if (have(1)) body += " _t.prec = static_cast<int>(" + as_i64(args[1]) + ");";
            if (have(2)) body += " _t.suffix = " + str_arg(args[2]) + ";";
            if (have(3)) body += " _t.minw = static_cast<int>(" + as_i64(args[3]) + ");";
            return blk(body);
        }
        if (fnm == "$printtimescale") {
            // Resolve in the declaring scope. Reject other explicit paths until
            // they can be bound to a specific instance.
            Node* scope = cur_scope_;
            while (scope && scope->object_type() != OT::ModuleInst) scope = scope->parent;
            if (!scope) scope = top_node_;
            std::string name = scope == top_node_ ? top_def_name_ : tail_name(scope->name());
            if (have(0) && args[0]->name() != name) {
                unsupported(args[0], "nonlocal $printtimescale target");
                return "0ULL";
            }
            const auto unit = scope->get_field_int("VpiTimeUnit");
            const auto precision = scope->get_field_int("VpiTimePrecision");
            return blk("vsim_rt::sv_print(true, 'd', {vsim_rt::FmtArg::raw_str(std::string(\"Time scale of " +
                       cstr(name) + " is \") + vsim_rt::sv_timescale_str(" + std::to_string(unit ? unit : top_tunit_) +
                       ") + \" / \" + vsim_rt::sv_timescale_str(" + std::to_string(precision ? precision : top_tprec_) + "))});");
        }
        if (fnm == "$timeunit") return r32(std::to_string(top_tunit_));
        if (fnm == "$timeprecision") return r32(std::to_string(top_tprec_));
        if (fnm == "$get_initial_random_seed") return "0ULL";
        if ((fnm == "$assertoff" || fnm == "$asserton") && args.empty()) {
            const std::string set = compat() ? (cur_cls_ ? "_g_top->_ctx->assertOn" : "_ctx->assertOn") : "vsim_rt::sv_assert_set";
            return blk(set + (fnm == "$asserton" ? "(true);" : "(false);"));
        }
        if (fnm == "$monitoron") return blk("vsim_rt::sv_monitor_on(true);");
        if (fnm == "$monitoroff") return blk("vsim_rt::sv_monitor_on(false);");
        static const std::unordered_set<std::string> kNoop = {
            "$dumpfile", "$dumpvars", "$dumpoff", "$dumpon", "$dumpall", "$dumpflush", "$dumplimit", "$dumpports", "$dumpportsoff", "$dumpportson",
            "$dumpportsall", "$dumpportsflush", "$dumpportslimit", "$sdf_annotate", "$stacktrace", "$setup", "$hold", "$setuphold", "$recovery", "$removal",
            "$recrem", "$skew", "$timeskew", "$fullskew", "$period", "$width", "$nochange", "$coverage_control", "$coverage_get", "$coverage_get_max",
            "$q_initialize", "$q_add", "$q_remove", "$q_full", "$q_exam", "$coverage_merge", "$coverage_save", "$get_coverage", "$set_coverage_db_name", "$load_coverage_db"};
        if (kNoop.count(fnm)) return "0ULL";
        return std::string();
    }
    std::string top_name_() const { return "top"; }
    // Print-family tasks with fd/string/strobe/monitor variants. Returns false when `nm` is not one of them.
    bool gen_io_print(const std::string& nm, std::span<Node* const> args, const std::string& I, std::string& o, int in, bool comb) {
        if (nm.size() < 5 || nm[0] != '$') return false;
        std::string n = nm.substr(1);
        char pre = 0, rad = 'd';
        static const char* const kBases[] = {"display", "write", "strobe", "monitor"};
        std::string base;
        auto try_base = [&](const std::string& s) {
            for (const char* b : kBases) {
                const std::string bs = b;
                if (s.rfind(bs, 0) != 0) continue;
                const std::string suf = s.substr(bs.size());
                if (suf.empty()) { base = bs; return true; }
                if (suf == "b" || suf == "o" || suf == "h") { base = bs; rad = suf[0]; return true; }
            }
            return false;
        };
        if (n[0] == 'f' && try_base(n.substr(1))) pre = 'f';
        else if (n[0] == 's' && n.rfind("swrite", 0) == 0 && try_base(n.substr(1))) pre = 's';
        else if (try_base(n)) { if (base == "display" || base == "write") return false; }
        else return false;
        if (pre == 's' && base != "write") return false;
        size_t first = 0;
        std::string fd = "1u";
        if (pre == 'f') { if (args.empty()) return true; fd = fdx(args[0]); first = 1; }
        if (pre == 's') { if (args.empty()) return true; first = 1; }
        const bool nl = base != "write";
        std::string pre_decl;
        const std::string list = gen_fmt_list(args, first, &pre_decl, I + "  ");
        auto mk = [&](const std::string& now) { return "vsim_rt::sv_print_s(" + std::string(nl ? "true" : "false") + ", '" + std::string(1, rad) + "', {" + list + "}, " + now + ")"; };
        const std::string ct = cur_cls_ ? "(Verilated::defaultContextp() ? Verilated::defaultContextp()->time() : 0ULL)" : "(_ctx ? _ctx->time() : 0ULL)";
        if (base == "display" || base == "write") {
            if (pre == 's') {
                TgtInfo ti = tgt_info(args[0]);
                o += I + "{\n" + pre_decl;
                store_str(ti, mk(ct), o, in + 1, comb);
                o += I + "}\n";
            } else {
                o += I + "{\n" + pre_decl + I + "  vsim_rt::sv_fwrite(" + fd + ", " + mk(ct) + ");\n" + I + "}\n";
            }
        } else if (base == "strobe") {
            uses_post_ = true;
            o += I + "vsim_rt::sv_strobe([=, this]() {\n" + pre_decl + I + "  vsim_rt::sv_fwrite(" + fd + ", " + mk(ct) + ");\n" + I + "});\n";
        } else {
            uses_post_ = true;
            // Direct time arguments participate in output but never trigger
            // a monitor. Keep expressions and ordinary data arguments live.
            std::string time_args;
            for (size_t i = first; i < args.size(); ++i) {
                if (args[i]->object_type() != OT::SysFuncCall) continue;
                const auto name = args[i]->name();
                if (name == "$time" || name == "$stime" || name == "$realtime")
                    time_args += std::to_string(i - first) + ",";
            }
            o += I + "vsim_rt::sv_monitor(" + fd + ", [=, this](vsim_rt::SvMon& _mon, uint64_t _now) {\n" +
                 pre_decl + I + "  vsim_rt::sv_monitor_sample(_mon, _now, " + std::to_string(ticks_per_unit()) +
                 "ULL, '" + std::string(1, rad) + "', {" + list + "}, {" + time_args + "});\n" + I + "});\n";
        }
        return true;
    }

    // Emits a vsim_rt::sv_print call for $display/$write-style system tasks (string constants + expressions).
    std::string gen_print(std::span<Node* const> args, size_t first, bool nl, char radix, const std::string& I) {
        std::string pre;
        std::string list = gen_fmt_list(args, first, &pre, I);
        const std::string ctx_t = cur_cls_ ? "(Verilated::defaultContextp() ? Verilated::defaultContextp()->time() : 0ULL)" : "(_ctx ? _ctx->time() : 0ULL)";
        return I + "{\n" + pre + I + "  vsim_rt::sv_print(" + (nl ? "true" : "false") + ", '" + std::string(1, radix) + "', {" + list + "}, " + ctx_t + ", " + std::to_string(ticks_per_unit()) + "ULL);\n" + I + "}\n";
    }

    // ---------------- SVA (concurrent assertions) ----------------
    struct SvaStep { int dmin, dmax, leaf, rmin, rmax; bool terminal = false; };
    struct SvaHist { int depth; std::string expr; };
    struct SvaCtx { int idx = 0; std::vector<std::string> leaves; std::vector<SvaStep> ante, cons; std::vector<SvaHist> hist; bool ok = true; };
    std::vector<std::pair<Node*, Node*>> sva_items_;
    std::string sva_decl_, sva_init_, sva_tick_, sva_actions_, sva_observe_, sva_final_;

    // Action-only NBA targets must be known before partition storage is named.
    // Discard preliminary code just as for the design's first emission pass.
    void discover_sva_writes() {
        if (!opts_.assertions || !compat()) return;
        Node* saved = cur_scope_;
        for (size_t i = 0; i < sva_items_.size(); ++i) {
            auto [a, scope] = sva_items_[i];
            cur_scope_ = scope;
            std::string scratch;
            if (auto* s = ref1(a, "Stmt")) gen_stmt(s, scratch, 0, false);
            if (auto* s = ref1(a, "Else_stmt")) gen_stmt(s, scratch, 0, false);
        }
        cur_scope_ = saved;
    }
    SvaCtx* sva_ctx_ = nullptr;

    int sva_const(Node* n, int dflt) {
        if (!n) return dflt;
        if (n->object_type() == OT::Constant && n->get_field_string("VpiValue") == "STRING:$") return 100000;
        ConstVal cv = parse_const(n);
        return cv.ok ? static_cast<int>(cv.v()) : dflt;
    }
    int sva_leaf(Node* e) {
        SW sw = self(e);
        sva_ctx_->leaves.push_back("[this]() -> bool { return " + nz(gen(e, std::max<uint32_t>(sw.w, 1), false), std::max<uint32_t>(sw.w, 1)) + "; }");
        return static_cast<int>(sva_ctx_->leaves.size()) - 1;
    }
#include "cpp_codegen_sequences.inc"
    // Flattens a sequence expression into steps; (pmin,pmax) is the delay owed before its first step.
    void sva_seq(Node* n, std::vector<SvaStep>& steps, int pmin, int pmax) {
        if (!n) { sva_ctx_->ok = false; return; }
        if (requires_paths(n)) { compose_sequence(n, steps); return; }
        if (n->object_type() == OT::Operation) {
            const int64_t t = n->get_field_int("VpiOpType");
            auto ops = lst(n, "Operands");
            if (t == V::VpiCycleDelayOp) {
                Node *lhs = nullptr, *rng = nullptr, *rhs = nullptr;
                if (ops.size() == 3) { lhs = ops[0]; rng = ops[1]; rhs = ops[2]; }
                else if (ops.size() == 2) { rng = ops[0]; rhs = ops[1]; }
                else { err("unsupported SVA delay form"); sva_ctx_->ok = false; return; }
                const int lo = sva_const(ref1(rng, "Left_expr"), 1), hi = sva_const(ref1(rng, "Right_expr"), lo);
                if (lhs) { sva_seq(lhs, steps, pmin, pmax); sva_seq(rhs, steps, lo, hi); }
                else sva_seq(rhs, steps, lo, hi);
                return;
            }
            if (t == V::VpiConsecRepeatOp) {
                if (ops.size() != 2) { err("unsupported SVA repetition form"); sva_ctx_->ok = false; return; }
                const int lo = sva_const(ref1(ops[1], "Left_expr"), 1), hi = sva_const(ref1(ops[1], "Right_expr"), lo);
                steps.push_back({pmin, pmax, sva_leaf(ops[0]), lo, hi});
                return;
            }
            if (t == V::VpiGotoRepeatOp || t == V::VpiNonConsecRepeatOp) {
                err("unsupported SVA repetition ([->N] / [=N])"); sva_ctx_->ok = false; return;
            }
        }
        steps.push_back({pmin, pmax, sva_leaf(n), 1, 1});
    }
    // For unbounded strong eventually of a single Boolean sample,
    // every outstanding attempt has the same future success condition.
    // Store the multiplicity so each attempt still runs its own action.
    bool gen_eventually(Node* a, Node* pe, const std::string& clk, int edge,
                        const std::string& clk_iff, const std::string& dis, int idx) {
        if (!pe || pe->object_type() != OT::Operation ||
            pe->get_field_int("VpiOpType") != V::VpiSEventuallyOp) return false;
        auto args = lst(pe, "Operands");
        if (args.size() != 1 || !args[0] || opts_.four_state ||
            a->object_type() == OT::Cover || a->object_type() == OT::Assume ||
            has_attr(a, "vfe.assume.1")) {
            unsupported(pe, "strong eventually needs an unbounded two-state assertion");
            return true;
        }
        const auto I = std::to_string(idx);
        const auto p = "_eventual" + I;
        const auto prev = p + "_prev";
        const auto sample = p + "_sample";
        const auto hit = p + "_hit";
        const auto ready = p + "_ready";
        const auto disabled = dis == "nullptr" ? std::string("false") : "(" + dis + ")()";
        const auto sw = self(args[0]);
        const auto expr = nz(gen(args[0], std::max(1u, sw.w), false), std::max(1u, sw.w));
        if (!sva_ctx_->hist.empty()) {
            unsupported(pe, "sample history inside strong eventually");
            return true;
        }
        std::string pass, fail;
        if (auto* stmt = ref1(a, "Stmt")) gen_stmt(stmt, pass, 4, false);
        if (auto* stmt = ref1(a, "Else_stmt")) gen_stmt(stmt, fail, 4, false);
        else {
            const auto label = a->name().empty() ? "assert" + I : a->name();
            fail = "        std::fputs(\"VSIM_SVA_UNFINISHED " + cstr(label) + "\\n\", stderr); "
                   "_aborted = _finished = true; _ctx->recordError(); _ctx->gotFinish(true);\n";
        }
        sva_decl_ += "  uint64_t " + p + " = 0, " + ready + " = 0; bool " + prev +
                     " = false, " + sample + " = false, " + hit + " = false;\n";
        sva_init_ += "    " + prev + " = " + clk + ";\n";
        const auto transition = "(" + std::string(edge == 1 ? "!" + prev + " && c" : prev + " && !c") + ")" +
                                (clk_iff.empty() ? std::string() : " && (" + clk_iff + ")");
        sva_tick_ += "    { const bool c = " + clk + "; " + sample + " = _ctx->assertOn() && " +
                     transition + "; " + prev + " = c; " + hit + " = " + sample + " && (" + expr + "); }\n";
        // disable iff is unsampled. Observe it after the design NBA batch,
        // including evaluations at which no property clock fired.
        sva_observe_ += "    if (" + disabled + ") " + p + " = 0; else if (" + sample + ") {\n"
                        "      ++" + p + "; if (" + hit + ") { " + ready + " = " + p +
                        "; " + p + " = 0; _sva_pending = true; }\n    }\n";
        sva_actions_ += "    while (" + ready + ") { --" + ready + "; ++_sva_pass_count;\n" + pass + "    }\n";
        // A finish is not another sample. Outstanding strong attempts fail
        // even when the final value would have satisfied the expression.
        sva_final_ += "    while (" + p + ") { --" + p + "; ++_sva_fail_count;\n" + fail + "    }\n";
        return true;
    }

    static bool has_temporal_op(Node* n) {
        if (!n) return false;
        if (n->object_type() == OT::ClockedProperty) return true;
        if (n->object_type() == OT::Operation) {
            switch (n->get_field_int("VpiOpType")) {
                case V::VpiAlwaysOp:
                case V::VpiSAlwaysOp:
                case V::VpiEventuallyOp:
                case V::VpiSEventuallyOp:
                case V::VpiUntilOp:
                case V::VpiSUntilOp:
                case V::VpiUntilWithOp:
                case V::VpiSUntilWithOp:
                case V::VpiNexttimeOp:
                case V::VpiSNexttimeOp:
                case V::VpiOverlapImplyOp:
                case V::VpiNonOverlapImplyOp:
                case V::VpiCycleDelayOp:
                case V::VpiOverlapFollowedByOp:
                case V::VpiNonOverlapFollowedByOp:
                    return true;
                default:
                    break;
            }
            for (Node* ch : lst(n, "Operands"))
                if (has_temporal_op(ch)) return true;
        }
        return false;
    }

    bool gen_until(Node* a, Node* pe, const std::string& clk, int edge,
                   const std::string& clk_iff, const std::string& dis, int idx) {
        if (!pe || pe->object_type() != OT::Operation) return false;
        bool nonov = false;
        Node* ante_node = nullptr;
        Node* core = pe;
        {
            const int64_t pt = core->get_field_int("VpiOpType");
            auto pops = lst(core, "Operands");
            if ((pt == V::VpiOverlapImplyOp || pt == V::VpiNonOverlapImplyOp) && pops.size() == 2) {
                nonov = (pt == V::VpiNonOverlapImplyOp);
                ante_node = pops[0];
                core = pops[1];
                while (core && core->object_type() == OT::ClockedProperty)
                    core = ref1(core, "VpiPropertyExpr");
            }
        }
        if (!core || core->object_type() != OT::Operation) return false;
        const int64_t ct = core->get_field_int("VpiOpType");
        auto cops = lst(core, "Operands");
        const bool is_until = (ct == V::VpiUntilOp || ct == V::VpiSUntilOp ||
                               ct == V::VpiUntilWithOp || ct == V::VpiSUntilWithOp) && cops.size() == 2;
        const bool is_imply_always = (ante_node != nullptr && ct == V::VpiAlwaysOp && cops.size() == 1);
        if (!is_until && !is_imply_always) return false;

        if (opts_.four_state || a->object_type() == OT::Cover) {
            unsupported(pe, "until property requires two-state assertion or assumption");
            return true;
        }
        Node* lhs_p = cops[0];
        Node* rhs_q = is_until ? cops[1] : nullptr;
        if ((ante_node && has_temporal_op(ante_node)) || !lhs_p || has_temporal_op(lhs_p) ||
            (rhs_q && has_temporal_op(rhs_q))) {
            unsupported(pe, "nested temporal operator inside until property");
            return true;
        }
        auto bool_expr = [&](Node* e) -> std::string {
            SW sw = self(e);
            uint32_t W = std::max(1u, sw.w);
            return nz(gen(e, W, false), W);
        };
        const std::string ante_expr = ante_node ? bool_expr(ante_node) : std::string("true");
        const std::string p_expr = bool_expr(lhs_p);
        const std::string q_expr = rhs_q ? bool_expr(rhs_q) : std::string("false");
        if (!sva_ctx_->hist.empty()) {
            unsupported(pe, "sample history inside until property");
            return true;
        }

        const auto I = std::to_string(idx);
        const auto p = "_svu" + I;
        const auto act = p + "_act", nxt = p + "_next", pcnt = p + "_pass", fcnt = p + "_fail";
        const auto prev = p + "_prev", sample = p + "_sample";
        const auto va = p + "_ante", vp = p + "_p", vq = p + "_q";
        const auto disabled = dis == "nullptr" ? std::string("false") : "(" + dis + ")()";
        const bool strong = (ct == V::VpiSUntilOp || ct == V::VpiSUntilWithOp);
        const bool with_op = (ct == V::VpiUntilWithOp || ct == V::VpiSUntilWithOp);

        std::string pass, fail;
        if (auto* stmt = ref1(a, "Stmt")) gen_stmt(stmt, pass, 4, false);
        if (auto* stmt = ref1(a, "Else_stmt")) gen_stmt(stmt, fail, 4, false);
        else {
            const auto label = a->name().empty() ? "assert" + I : a->name();
            fail = "        std::fputs(\"VSIM_SVA_FAIL " + cstr(label) + "\\n\", stderr); "
                   "_aborted = _finished = true; if (_ctx) { _ctx->recordError(); _ctx->gotFinish(true); }\n";
        }

        sva_decl_ += "  uint64_t " + act + " = 0, " + nxt + " = 0, " + pcnt + " = 0, " + fcnt + " = 0;\n"
                     "  bool " + prev + " = false, " + sample + " = false, " + va + " = false, " +
                     vp + " = false, " + vq + " = false;\n";
        sva_init_ += "    " + prev + " = " + clk + ";\n";
        const auto transition = "(" + std::string(edge == 1 ? "!" + prev + " && c" : prev + " && !c") + ")" +
                                (clk_iff.empty() ? std::string() : " && (" + clk_iff + ")");
        sva_tick_ += "    { const bool c = " + clk + "; " + sample + " = _ctx->assertOn() && " +
                     transition + "; " + prev + " = c; if (" + sample + ") { " +
                     va + " = (" + ante_expr + "); " + vp + " = (" + p_expr + "); " + vq + " = (" + q_expr + "); } }\n";

        std::string obs;
        obs += "    if (" + disabled + ") { " + act + " = 0; " + nxt + " = 0; } else if (" + sample + ") {\n";
        obs += "      " + act + " += " + nxt + "; " + nxt + " = 0;\n";
        if (!nonov) obs += "      if (" + va + ") ++" + act + ";\n";
        obs += "      if (" + act + ") {\n";
        if (with_op) {
            obs += "        if (!" + vp + ") { " + fcnt + " += " + act + "; " + act + " = 0; }\n"
                   "        else if (" + vq + ") { " + pcnt + " += " + act + "; " + act + " = 0; }\n";
        } else {
            obs += "        if (" + vq + ") { " + pcnt + " += " + act + "; " + act + " = 0; }\n"
                   "        else if (!" + vp + ") { " + fcnt + " += " + act + "; " + act + " = 0; }\n";
        }
        obs += "      }\n";
        if (nonov) obs += "      if (" + va + ") ++" + nxt + ";\n";
        obs += "      if (" + pcnt + " || " + fcnt + ") _sva_pending = true;\n";
        obs += "    }\n";
        sva_observe_ += obs;

        sva_actions_ += "    while (" + pcnt + ") { --" + pcnt + "; ++_sva_pass_count;\n" + pass + "    }\n";
        sva_actions_ += "    while (" + fcnt + ") { --" + fcnt + "; ++_sva_fail_count;\n" + fail + "    }\n";
        if (strong) {
            sva_final_ += "    { auto _rem = " + act + " + " + nxt + "; " + act + " = 0; " + nxt +
                          " = 0; while (_rem) { --_rem; ++_sva_fail_count;\n" + fail + "    } }\n";
        }
        return true;
    }

    void gen_sva() {
        if (!opts_.assertions) return;
        if (!compat()) {
            if (!sva_items_.empty()) unsupported(sva_items_.front().first, "concurrent assertion requires compatible host");
            return;
        }
        int idx = 0;
        for (auto& [a, scope] : sva_items_) {
            cur_scope_ = scope;
            cur_rw_ = nullptr;
            SvaCtx cx; cx.idx = idx; sva_ctx_ = &cx;
            Node* pspec = ref1(a, "VpiProperty");
            if (!pspec) { err("assertion without a property"); continue; }
            std::string clk, clk_iff; int edge = 0;
            Node* ev = ref1(pspec, "VpiClockingEvent");
            if (!ev) ev = ref1(a, "Clocking_event");
            Node* pe = ref1(pspec, "VpiPropertyExpr");
            while (pe && pe->object_type() == OT::ClockedProperty) {
                if (!ev) ev = ref1(pe, "VpiClockingEvent");
                pe = ref1(pe, "VpiPropertyExpr");
            }
            while (pe && pe->object_type() == OT::Operation &&
                   pe->get_field_int("VpiOpType") == V::VpiAlwaysOp && lst(pe, "Operands").size() == 1) {
                pe = lst(pe, "Operands")[0];
            }
            if (ev) {
                Node* cond = ref1(ev, "VpiCondition");
                Node* iff_node = nullptr;
                if (cond && cond->object_type() == OT::Operation &&
                    cond->get_field_int("VpiOpType") == V::VpiIffOp) {
                    auto iops = lst(cond, "Operands");
                    if (iops.size() >= 2) {
                        cond = iops[0];
                        iff_node = iops[1];
                    }
                }
                if (cond && cond->object_type() == OT::Operation) {
                    const int64_t t = cond->get_field_int("VpiOpType");
                    auto ops = lst(cond, "Operands");
                    if (!ops.empty() && (t == V::VpiPosedgeOp || t == V::VpiNegedgeOp)) {
                        SW sw = self(ops[0]);
                        clk = "(static_cast<uint64_t>(" + gen(ops[0], std::max<uint32_t>(sw.w, 1), false) + ") & 1ULL)";
                        edge = t == V::VpiPosedgeOp ? 1 : 2;
                        if (!iff_node && ops.size() > 1) iff_node = ops[1];
                    }
                }
                if (iff_node) {
                    SW isw = self(iff_node);
                    clk_iff = nz(gen(iff_node, std::max<uint32_t>(isw.w, 1), false), std::max<uint32_t>(isw.w, 1));
                }
            }
            if (clk.empty()) { err("unsupported SVA clocking event (need @(posedge/negedge sig))"); continue; }
            std::string dis = "nullptr";
            if (Node* dc = ref1(pspec, "VpiDisableCondition")) {
                SW sw = self(dc);
                dis = "[this]() -> bool { return " + nz(gen(dc, std::max<uint32_t>(sw.w, 1), false), std::max<uint32_t>(sw.w, 1)) + "; }";
            }
            if (gen_eventually(a, pe, clk, edge, clk_iff, dis, idx)) { ++idx; continue; }
            if (gen_until(a, pe, clk, edge, clk_iff, dis, idx)) { ++idx; continue; }
            bool has_ante = false, nonov = false, neg = false;
            if (pe && pe->object_type() == OT::Operation) {
                const int64_t t = pe->get_field_int("VpiOpType");
                auto ops = lst(pe, "Operands");
                if ((t == V::VpiOverlapImplyOp || t == V::VpiNonOverlapImplyOp) && ops.size() == 2) {
                    has_ante = true; nonov = t == V::VpiNonOverlapImplyOp;
                    sva_seq(ops[0], cx.ante, 0, 0);
                    sva_seq(ops[1], cx.cons, 0, 0);
                } else if (t == V::VpiNotOp && ops.size() == 1) {
                    neg = true; sva_seq(ops[0], cx.cons, 0, 0);
                } else sva_seq(pe, cx.cons, 0, 0);
            } else sva_seq(pe, cx.cons, 0, 0);
            if (!cx.ok || cx.cons.empty()) { err("unsupported SVA property form"); continue; }
            const int kind = a->object_type() == OT::Cover ? 2 : ((a->object_type() == OT::Assume || has_attr(a, "vfe.assume.1")) ? 1 : 0);
            const std::string I = std::to_string(idx);
            std::string name = a->name().empty() ? (std::string("assert") + I) : a->name();
            sva_decl_ += "  vsim_rt::sva::Prop _sva" + I + ";\n  uint8_t _svaprev" + I + " = 0;\n";
            for (size_t k = 0; k < cx.hist.size(); ++k)
                sva_decl_ += "  uint64_t _svh" + I + "_" + std::to_string(k) + "[" + std::to_string(std::max(cx.hist[k].depth, 1)) + "] = {};\n";
            sva_init_ += "    {\n      auto& P = _sva" + I + ";\n      P.kind = " + std::to_string(kind) + "; P.name = \"" + cstr(name) + "\";\n";
            for (auto& l : cx.leaves) sva_init_ += "      P.leaf.push_back(" + l + ");\n";
            auto steps = [&](const char* nm, const std::vector<SvaStep>& v) {
                for (size_t i = 1; i < v.size(); ++i)
                    if (v[i - 1].terminal)
                        sva_init_ += std::string("      P.") + nm + ".alternatives.push_back(" + std::to_string(i) + ");\n";
                for (auto& s : v) sva_init_ += std::string("      P.") + nm + ".steps.push_back({" + std::to_string(s.dmin) + ", " + std::to_string(s.dmax) + ", " + std::to_string(s.leaf) + ", " + std::to_string(s.rmin) + ", " + std::to_string(s.rmax) + (s.terminal ? ", true" : "") + "});\n";
            };
            steps("ante", cx.ante); steps("cons", cx.cons);
            sva_init_ += std::string("      P.has_ante = ") + (has_ante ? "true" : "false") + "; P.nonoverlap = " + (nonov ? "true" : "false") + "; P.neg = " + (neg ? "true" : "false") + ";\n      P.disable = " + dis + ";\n      _svaprev" + I + " = static_cast<uint8_t>(" + clk + ");\n    }\n";
            std::string cond = (edge == 1 ? "(!_svaprev" + I + " && c)" : "(_svaprev" + I + " && !c)") +
                               (clk_iff.empty() ? std::string() : " && (" + clk_iff + ")");
            sva_tick_ += "    {\n      const uint8_t c = static_cast<uint8_t>(" + clk + ");\n      const bool edge = " + cond + ";\n      _svaprev" + I + " = c;\n      if (edge && _ctx->assertOn()) {\n        const bool f = _sva" + I + ".tick();\n";
            for (size_t k = 0; k < cx.hist.size(); ++k) {
                const std::string h = "_svh" + I + "_" + std::to_string(k);
                sva_tick_ += "        for (int j = " + std::to_string(std::max(cx.hist[k].depth, 1) - 1) + "; j > 0; --j) " + h + "[j] = " + h + "[j - 1];\n        " + h + "[0] = " + cx.hist[k].expr + ";\n";
            }
            sva_tick_ += "        (void)f;\n";
            {
                // User action blocks: `assert property (...) pass_stmt; else fail_stmt;`
                std::string pass_code, fail_code;
                if (Node* ps = ref1(a, "Stmt")) gen_stmt(ps, pass_code, 5, false);
                if (Node* es = ref1(a, "Else_stmt")) gen_stmt(es, fail_code, 5, false);
                // Property matching samples the pre-design state. Consume each completed
                // attempt once after the design commits, including overlapping attempts.
                auto defer = [&](const std::string& field, const std::string& code) {
                    const auto done = "_sva_done_" + field + I;
                    const auto count = "_sva" + I + "." + field;
                    sva_decl_ += "  uint64_t " + done + " = 0;\n";
                    sva_tick_ += "        if (" + done + " != " + count + ") _sva_pending = true;\n";
                    sva_actions_ += "    while (" + done + " != " + count + ") {\n      ++" + done + ";\n" + code + "    }\n";
                };
                if (kind != 2) {
                    if (fail_code.empty())
                        sva_tick_ += "        if (f) {\n          ++_sva_fail_count;\n          vsim_rt::sv_print(true, 'd', {vsim_rt::FmtArg::str(\"%%Error: SVA assertion '" + cstr(name) + "' failed\")}, _ctx ? _ctx->time() : 0ULL);\n          _aborted = true; _finished = true; if (_ctx) { _ctx->recordError(); _ctx->gotFinish(true); }\n        }\n";
                    else defer("fails", "      ++_sva_fail_count;\n" + fail_code);
                } else {
                    sva_tick_ += "        _sva_cover_count = _sva" + I + ".passes;\n";
                }
                if (!pass_code.empty()) defer("passes", pass_code);
            }
            sva_tick_ += "      }\n    }\n";
            ++idx;
        }
        sva_ctx_ = nullptr;
    }

    void gen_finit(Cls* c) {
        c->finit_code.clear();
        if (c->is_process || c->is_semaphore || c->is_mailbox) return;
        Cls* save_cls = cur_cls_;
        RW* save_rw = cur_rw_;
        Node* save_scope = cur_scope_;
        cur_cls_ = c;
        cur_rw_ = nullptr;
        std::string o;
        for (Sig* f : c->fields) {
            if (f->static_prop) continue;
            if (f->vkind == 5) {
                cur_scope_ = f->node ? f->node->parent : c->node;
                if (has_attr(f->node, "vfe.event.init_null.1")) {
                    o += "    " + f->cpp + " = vsim_rt::VEvent::null_event();\n";
                } else if (has_attr(f->node, "vfe.event.init.1")) {
                    const std::string src_nm = attr_val(f->node, "vfe.event.init.1");
                    std::string rhs;
                    if (Sig* cf = c->find_field(src_nm); cf && cf->vkind == 5) rhs = cf->cpp;
                    else if (Ref r = lookup_name(src_nm, cur_scope_); r.sig && r.sig->vkind == 5) rhs = rd(r.sig);
                    if (!rhs.empty()) o += "    " + f->cpp + " = " + rhs + ";\n";
                } else if (f->init) {
                    o += "    " + f->cpp + " = " + gen_event_expr(f->init) + ";\n";
                }
                continue;
            }
            if (!f->init) continue;
            cur_scope_ = f->node ? f->node->parent : c->node;
            if (f->vkind == 3 && f->cls) o += "    " + f->cpp + " = " + gen_cls_expr(f->init, f->cls) + ";\n";
            else if (f->vkind == 2) o += "    " + f->cpp + " = " + gen_str_expr(f->init) + ";\n";
            else if (f->vkind == 1) o += "    " + f->cpp + " = static_cast<" + stype(f->w) + ">(" + real_store_expr(f->is_shortreal, gen_real(f->init)) + ");\n";
            else if (f->vkind == 0) {
                SW sw = self(f->init);
                uint32_t W = std::max(f->w, sw.w);
                std::string val = gen(f->init, W, sw.s);
                if (W > f->w) val = fit(val, W, false, f->w);
                o += "    " + f->cpp + " = " + (f->w > 64 ? val : "static_cast<" + stype(f->w) + ">(" + val + ")") + ";\n";
            }
        }
        // Queue declaration concatenations are lists of elements, even
        // for a single element. Rebuild per instance, before the user body.
        for (auto* v:lst(c->node,"Variables")) {
            if (v->object_type()!=OT::ArrayVar || !ref1(v,"Expr")) continue;
            auto* a=c->find_arr_field(v->name());
            auto* init=ref1(v,"Expr");
            if (a && a->static_prop && a->akind==3) continue; // initialized once by gen_init_values
            const bool fixed=a && !a->akind && a->fixed_axes.empty() && a->axes.empty() &&
                !a->elem_cls && !a->elem_is_str && !a->elem_is_real && a->depth>0 && lst(v,"Ranges").size()==1;
            if (!a || a->static_prop || a->ew!=32 || (!fixed && (a->akind!=2 || !plain_sequence(a)))) {
                unsupported(v,"unsupported class array initializer");
                continue;
            }
            std::vector<Node*> values;
            if (init->object_type()==OT::Operation && init->get_field_int("VpiOpType")==V::VpiConcatOp)
                for (auto* elem:lst(init,"Operands")) values.push_back(elem);
            else values.push_back(init);
            if (fixed && int64_t(values.size())!=a->depth) {
                unsupported(v,"RAND_ARRAY_INIT: expected one value per declared element");
                continue;
            }
            for (size_t i=0;i<values.size();++i) {
                const auto value=interval_bound(values[i]);
                if (!value) unsupported(v,"array initializer requires decimal int elements");
                else if (!fixed) o+="    "+a->cpp+".push_back("+std::to_string(*value)+"U);\n";
                else {
                    // Pattern order follows the declaration. Storage is
                    // indexed relative to the low numerical subscript.
                    auto slot=a->left>a->right ? values.size()-1-i : i;
                    o+="    "+a->cpp+"["+std::to_string(slot)+"]="+std::to_string(*value)+"U;\n";
                }
            }
        }
        c->finit_code = std::move(o);
        cur_scope_ = c->node;
        if (!c->ctor && !c->is_interface) c->implicit_ctor = constructor_prologue(c);
        cur_cls_ = save_cls;
        cur_rw_ = save_rw;
        cur_scope_ = save_scope;
    }

    void gen_fn(Fn* f) {
        if (f->generated || f->in_progress) return;
        if (f->owner_cls && (f->owner_cls->is_process || f->owner_cls->is_semaphore || f->owner_cls->is_mailbox)) {
            f->generated = true;
            f->code.clear();
            return;
        }
        if (use_coro_ && coro_fns_.contains(f)) {
            gen_coro_fn(f);
            return;
        }
        f->in_progress = true;
        Fn* save_fn = cur_fn_;
        Cls* save_cls = cur_cls_;
        RW* save_rw = cur_rw_;
        Node* save_scope = cur_scope_;
        auto save_labels = std::move(loop_labels_);
        loop_labels_.clear();
        cur_fn_ = f;
        cur_cls_ = f->owner_cls;
        cur_rw_ = f->owner_cls ? nullptr : &f->rwset;
        cur_scope_ = f->node;
        Node* save_root = cur_root_stmt_;
        Node* fn_body = ref1(f->node, "Stmt");
        cur_root_stmt_ = fn_body;
        const auto prologue = f->is_ctor ? constructor_prologue(cur_cls_) : std::string{};
        std::string body;
        gen_stmt(fn_body, body, 1, false);
        cur_root_stmt_ = save_root;
        std::string rtype = f->is_task ? std::string("void")
                          : f->fixed_result ? local_storage(f->fixed_result)
                          : f->return_map ? map_storage(f->return_map)
                          : f->ret_akind ? ((f->ret_akind == 1 ? std::string("std::vector<") : std::string("std::deque<")) + (f->ret_estr ? std::string("std::string") : stype(f->ret_ew)) + ">")
                          : (f->ret_cls ? ("std::shared_ptr<" + f->ret_cls->cpp + ">")
                          : (f->ret_str ? std::string("std::string")
                          : ((f->ret && f->ret->vkind == 5) ? std::string("vsim_rt::VEvent") : ty(f->rw))));
        // A hidden nonvirtual SV method stays bound to its declaring
        // class. C++ already inherits virtual dispatch from a virtual base.
        std::string vkw;
        if (f->owner_cls && !f->is_ctor) {
            if (f->is_static) vkw="static ";
            else if (f->is_virtual || f->owner_cls->is_interface) vkw="virtual ";
        }
        // A static function's implicit result variable belongs to this
        // model instance. A C++ function-local static would cross instances.
        bool static_result=false;
        if (!f->is_task && !f->owner_cls && !f->ret_akind)
            for (auto* attr:lst(ref1(f->node,"Return"),"Attributes"))
                if (attr->name()=="vfe.static_result.1") static_result=true;
        const std::string slot=f->cpp+"_result";
        std::string c = static_result ? "  "+rtype+" "+slot+"{};\n" : "";
        c += "  " + vkw + rtype + " " + f->cpp + "(";
        for (size_t i = 0, emitted = 0; i < f->params.size(); ++i) {
            if (f->bindings.contains(f->params[i])) continue;
            if (emitted++) c += ", ";
            const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
            const std::string pt = sig_cpp_type(f->params[i], false);
            if (Arr* pa = f->params[i]->parr) {
                const std::string et = arr_elem_cpp_type(pa);
                c += (pa->akind == 1 ? "std::vector<" + et + ">" : pa->akind == 2 ? "std::deque<" + et + ">" :
                      map_storage(pa)) + (dir != 1 ? "& " : " ") + f->params[i]->cpp;
            } else if (dir != 1) c += pt + "& " + f->params[i]->cpp;
            // Wide inputs are passed by value: SV functions may assign to their input formals.
            else c += ((f->params[i]->vkind == 3 || f->params[i]->vkind == 2) ? "const " + pt + "& " : pt + " ") + f->params[i]->cpp;
        }
        // Prototypes never execute or produce default values.
        const bool pure = f->pure_method || (f->owner_cls && f->owner_cls->is_interface);
        if (pure) f->code = c + ") = 0;\n";
        c += ") {\n";
        if (!f->is_task && f->ret_akind) c += "    " + rtype + " f_retarr{}; " + rtype + "& _ret = f_retarr;\n";
        else if (static_result) c += "    auto& _ret = "+slot+";\n";
        else if (!f->is_task) c += "    " + rtype + " _ret{};\n";
        c += prologue;
        for (Arr* a : f->automatic_containers) {
            c += "    " + local_storage(a) + " " + a->cpp + "{};\n";
        }
        for (Sig* l : f->locals) {
            if (l->blk_init) {
                c += "    " + sig_cpp_type(l, false) + " " + l->cpp +
                     ((l->vkind == 3 || l->vkind == 2 || l->vkind == 5) ? ";\n" : "{};\n");
            } else if (l->vkind == 5 && has_attr(l->node, "vfe.event.init_null.1")) {
                c += "    vsim_rt::VEvent " + l->cpp + " = vsim_rt::VEvent::null_event();\n";
            } else if (l->vkind == 5 && l->init) {
                c += "    vsim_rt::VEvent " + l->cpp + " = " + gen_event_expr(l->init) + ";\n";
            } else if (l->vkind == 5) {
                c += "    vsim_rt::VEvent " + l->cpp + ";\n";
            } else if (l->init && l->vkind == 3 && l->cls) {
                c += "    " + sig_cpp_type(l, false) + " " + l->cpp + " = " + gen_cls_expr(l->init, l->cls) + ";\n";
            } else if (l->init && l->vkind == 2) {
                c += "    std::string " + l->cpp + " = " + gen_str_expr(l->init) + ";\n";
            } else if (l->init && l->vkind == 1) {
                c += "    " + sig_cpp_type(l, false) + " " + l->cpp + " = " + real_store_expr(l->is_shortreal, gen_real(l->init)) + ";\n";
            } else if (l->init) {
                SW sw = self(l->init);
                uint32_t W = std::max(l->w, sw.w);
                std::string val = gen(l->init, W, sw.s);
                if (W > l->w) val = fit(val, W, false, l->w);
                c += "    " + sig_cpp_type(l, false) + " " + l->cpp + " = " + val + ";\n";
            } else {
                c += "    " + sig_cpp_type(l, false) + " " + l->cpp + "{};\n";
            }
        }
        for (Arr* a : f->automatic_containers) {
            if (!a->axes.empty() && a->init)
                c += "    " + a->cpp + " = " + sequence_value(a,a->init,0) + ";\n";
            else if (a->akind == 3 && a->init && !emit_map_value(a, a->init, a->cpp, c, "    "))
                unsupported(a->init, "automatic map initializer");
        }
        for (Arr* la : f->local_arr_inits) {
            if (!emit_sequence_pattern(la, la->init, acc_arr(la), c, "    ") &&
                !emit_text_locator(la, acc_arr(la), la->init, true, c, "    ") &&
                !emit_projection(la->init, acc_arr(la), c, "    ") &&
                !emit_array_call(la, la->init, acc_arr(la), c, "    "))
                unsupported(la->init, "automatic array initializer");
        }
        c += body;
        if (!f->is_task) c += "    return _ret;\n";
        c += "  }\n";
        if (!pure) f->code = std::move(c);
        f->generated = true;
        f->in_progress = false;
        cur_fn_ = save_fn;
        cur_cls_ = save_cls;
        cur_rw_ = save_rw;
        cur_scope_ = save_scope;
        loop_labels_ = std::move(save_labels);
    }

    // ---------------- items ----------------
    int edge_id(Node* expr, Node* scope) {
        Node* save = cur_scope_;
        cur_scope_ = scope;
        SW s = self(expr);
        std::string c = gen(expr, s.w, false);
        cur_scope_ = save;
        std::string e = "static_cast<uint8_t>(" + to64(c, s.w) + " & 1u)";
        PartInfo& p = parts_[static_cast<size_t>(cur_part_)];
        auto it = p.edge_ids.find(e);
        if (it != p.edge_ids.end()) return it->second;
        int id = static_cast<int>(p.edge_code.size());
        p.edge_code.push_back(e);
        p.edge_ids[e] = id;
        return id;
    }

    int chg_id(Node* expr, Node* scope) {
        Node* save = cur_scope_;
        cur_scope_ = scope;
        bool is_s = is_str_expr(expr);
        SW s = is_s ? SW{1, false} : self(expr);
        std::string c = is_s ? gen_str_expr(expr) : gen(expr, s.w, s.s);
        std::string t = is_s ? "std::string" : stype(s.w);
        cur_scope_ = save;
        std::string key = t + ":" + c;
        PartInfo& p = parts_[static_cast<size_t>(cur_part_)];
        auto it = p.chg_ids.find(key);
        if (it != p.chg_ids.end()) return it->second;
        int id = static_cast<int>(p.chg_code.size());
        p.chg_code.push_back(std::move(c));
        p.chg_types.push_back(std::move(t));
        p.chg_ids[key] = id;
        return id;
    }

    // An initialized declaration delays its own driver. An uninitialized
    // delayed net instead filters the result of its continuous assignment,
    // so an explicit assignment delay can introduce a second stage.
    struct InertialStage { std::string name, target; };
    std::vector<InertialStage> inertial_;
    std::unordered_map<Node*, Node*> net_controls_;
    std::unordered_set<Node*> initialized_nets_, consumed_net_controls_;

    bool lower_inertial(Item& it) {
        Node* ca = it.continuous;
        if (!ca) return false;
        Node* driver = ref1(ca, "Delay");
        Node* actual = it.lhs ? ref1(it.lhs, "Actual_group") : nullptr;
        auto found = net_controls_.find(actual);
        Node* declaration = found == net_controls_.end() ? nullptr : found->second;
        if (!driver && !declaration) return false;
        if (declaration) consumed_net_controls_.insert(actual);
        Node* net = initialized_nets_.contains(actual) && !ca->get_field_bool("VpiNetDeclAssign")
            ? nullptr : declaration;
        Node* loc = driver ? driver : declaration;
        Sig* dest = it.lhs && it.lhs->object_type() == OT::RefObj ? resolve_ref(it.lhs).sig : nullptr;
        if (!dest || dest->w > 64 || dest->vkind || dest->nba || dest->forced ||
            opts_.four_state || opts_.threads != 1 || !compat() || !opts_.allow_delays ||
            !opts_.uniform_timescale || mixed_clock_scope_ || opts_.emit_vpi || is_real_expr(it.rhs)) {
            unsupported(loc, "inertial delay requires direct integral two-state uniform single-thread timing");
            return true;
        }
        SW rs = self(it.rhs);
        auto w = std::max(dest->w, rs.w);
        auto value = gen(it.rhs, w, rs.s);
        if (w > dest->w) value = fit(value, w, false, dest->w);
        it.rw.writes.insert(dest->id);
        // A separate undelayed driver of an initialized net writes
        // only on input change. Replaying it at every settle would erase
        // a delayed declaration update on an unrelated calendar tick.
        if (!driver && !net) {
            auto id = "_inertial" + std::to_string(inertial_.size());
            inertial_.push_back({id, ""});
            it.code += "    if (" + id + ".changed(" + value + ")) " + dest->cpp +
                       " = " + id + ".value;\n";
        }
        for (Node* control : {driver, net}) {
            if (!control) continue;
            uint64_t ticks = 0;
            if (!edge_ticks(control, ticks)) {
                unsupported(control, "inertial delay requires a positive constant precision interval");
                return true;
            }
            auto id = "_inertial" + std::to_string(inertial_.size());
            // Store the intermediate value privately until the last stage.
            inertial_.push_back({id, control == driver && net ? "" : dest->cpp});
            it.code += "    if (!" + id + ".schedule(" + value + ", _ctx->time(), " +
                       std::to_string(ticks) + "ULL)) { _osc_error(); return; }\n";
            value = id + ".value";
        }
        return true;
    }

    void gen_item(Item& it) {
        it.code.clear();
        it.rw = RW{};
        it.edge_use.clear();
        it.chg_use.clear();
        it.delayed_edge = -1;
        cur_rw_ = &it.rw;
        cur_scope_ = it.lscope;
        cur_fn_ = nullptr;
        cur_part_ = it.part < 0 ? 0 : it.part;
        chg_ = "_chg" + std::to_string(cur_part_);
        loop_labels_.clear();
        Node* save_root = cur_root_stmt_;
        cur_root_stmt_ = it.body;
        auto restore_root = [&]() { cur_root_stmt_ = save_root; };
        switch (it.k) {
            case IK::Cont:
                if (lower_inertial(it)) break;
                [[fallthrough]];
            case IK::Bind:
                gen_assign(it.lhs, it.rhs, true, true, it.code, 2, it.lscope, it.rscope);
                break;
            case IK::Comb:
                it.code += "    {\n";
                gen_stmt(it.body, it.code, 3, true);
                it.code += "    }\n";
                break;
            case IK::Seq:
                for (auto& e : it.edges) it.edge_use.emplace_back(edge_id(e.second, it.lscope), e.first);
                for (Node* cn : it.chg_nodes) it.chg_use.push_back(chg_id(cn, it.lscope));
                if (it.wait_process >= 0) {
                    Sig* signal = resolve_ref(it.edges.front().second).sig;
                    if (!signal || signal->w != 1 || signal->vkind) {
                        unsupported(it.body, "initial wait requires a one-bit signal");
                        break;
                    }
                    const auto id = std::to_string(it.wait_process);
                    if (it.wait_count > 1)
                        it.code += "    if (++_wait_n" + id + " < " + std::to_string(it.wait_count) +
                                   "ULL) return;\n    _wait_n" + id + " = 0;\n";
                    it.code += "    ++_wait_pc" + id + ";\n";
                    for (auto* stmt : it.segment) gen_stmt(stmt, it.code, 2, false);
                    if (it.arm_signal) it.code += arm_wait(it);
                    break;
                }
                if (lower_delayed_edge(it)) break;
                if (it.iff) {
                    SW gs = self(it.iff);
                    it.code += "      if (" + nz(gen(it.iff, std::max<uint32_t>(gs.w, 1), false), std::max<uint32_t>(gs.w, 1)) + ") {\n";
                    gen_stmt(it.body, it.code, 3, false);
                    it.code += "      }\n";
                } else gen_stmt(it.body, it.code, 2, false);
                break;
            case IK::Periodic:
                if (use_coro_) { emit_coro_item(it); break; }
                lower_oscillator(it);
                break;
            case IK::Initial:
                if (use_coro_) { emit_coro_item(it); break; }
                // gen_item already selected the instance's lexical scope.
                // Share only the calendar, never the instance's storage.
                if (opts_.require_executable_timing && compat()) {
                    if (it.wait_process >= 0) {
                        wait_prefix_ = true;
                        lower_startup(it);
                        wait_prefix_ = false;
                    } else lower_startup(it);
                    break;
                }
                [[fallthrough]];
            case IK::Final:
                gen_stmt(it.body, it.code, 2, false);
                break;
        }
        restore_root();
        cur_rw_ = nullptr;
    }

    // A finite timed process can drive a sampled edge without a periodic
    // oscillator. Admit only scalar startup drivers and their direct port
    // copies. An external pin or an arbitrary expression needs a separate
    // host/event-region contract.
    bool startup_edges_ = false;
    void classify_startup_edges() {
        startup_edges_ = false;
        if (!has_delay_ || !oscillators_.empty() || opts_.four_state ||
            !conditional_.empty() || !inertial_.empty() || delayed_edges_) return;
        for (const auto& [slot, bodies] : startup_)
            if (slot.second) return; // inactive regions require another wakeup boundary
        auto driven = delayed_writes_;
        for (bool changed = true; changed;) {
            changed = false;
            for (const auto& it : items_) {
                if (it->k != IK::Bind || it->rw.reads.size() != 1 || it->rw.writes.size() != 1) continue;
                // An arrayed clock port may copy one fixed bit of a timed
                // packed driver. It has the same wakeup as a direct copy.
                // Exclude dynamic indices and combinations of drivers.
                auto* rhs = it->rhs;
                if (rhs->object_type() != OT::RefObj) {
                    if (rhs->object_type() != OT::PartSelect || rhs->get_field_int("VpiSize") != 1)
                        continue;
                    auto* base = ref1(rhs, "Actual_group");
                    auto* left = ref1(rhs, "Left_range");
                    auto* right = ref1(rhs, "Right_range");
                    if (!base || base->object_type() != OT::RefObj ||
                        !left || !right || left->object_type() != OT::Constant ||
                        right->object_type() != OT::Constant || parse_const(left).v() != parse_const(right).v())
                        continue;
                }
                if (driven.contains(*it->rw.reads.begin()))
                    changed |= driven.insert(*it->rw.writes.begin()).second;
            }
        }
        auto internal = [&](Node* expr, Node* scope) {
            if (!expr || expr->object_type() != OT::RefObj) return false;
            auto* saved = cur_scope_;
            cur_scope_ = scope;
            auto* sig = resolve_ref(expr).sig;
            cur_scope_ = saved;
            return sig && sig->w == 1 && !sig->vkind && !sig->forced &&
                   (!sig->top_port || sig->dir == 2) && driven.contains(sig->id);
        };
        for (const auto& it : items_) {
            if (it->k != IK::Seq) continue;
            for (const auto& edge : it->edges)
                if (!internal(edge.second, it->lscope)) return;
        }
        // A one-bit change control observes both polarities. Restore the
        // original sequential block before partitioning, rather than running
        // individual statements on every combinational settle.
        std::set<int> restored;
        for (auto& it : items_) {
            if (it->k != IK::Comb || !it->change_event || it->gidx ||
                !internal(it->change_event, it->lscope)) continue;
            if (it->grp >= 0) restored.insert(it->grp);
            it->grp = -1;
            it->k = IK::Seq;
            it->body = it->change_body;
            it->edges = {{true, it->change_event}, {false, it->change_event}};
            --res_.stats.comb_procs;
            ++res_.stats.seq_procs;
            gen_item(*it);
        }
        if (!restored.empty())
            std::erase_if(items_, [&](const auto& it) { return restored.contains(it->grp); });
        startup_edges_ = res_.stats.seq_procs != 0;
    }

    void gen_all() {
        startup_.clear();
        conditional_.clear();
        delayed_writes_.clear();
        oscillators_.clear();
        inertial_.clear();
        consumed_net_controls_.clear();
        delayed_edges_ = 0;
        has_delay_ = false;
        for (auto& p : parts_) {
            p.edge_code.clear();
            p.edge_ids.clear();
            p.chg_code.clear();
            p.chg_types.clear();
            p.chg_ids.clear();
        }
        for (auto& it : items_) gen_item(*it);
        for (const auto& osc : oscillators_) {
            if (delayed_writes_.contains(osc.target->id) || opts_.threads != 1 || opts_.emit_vpi || !opts_.allow_delays ||
                mixed_clock_scope_ || !opts_.uniform_timescale || osc.target->forced || osc.target->nba)
                unsupported(osc.item->body, "oscillator requires single-thread uniform timing without VPI, force, delayed or NBA clock writes");
            for (const auto& other : items_)
                if (other.get() != osc.item && other->k != IK::Initial && other->rw.writes.contains(osc.target->id))
                    unsupported(osc.item->body, "multiple oscillator drivers");
        }
        for (const auto& [net, control] : net_controls_)
            if (!consumed_net_controls_.contains(net))
                unsupported(control, "inertial net delay needs a direct continuous driver");
        if (!inertial_.empty() && !conditional_.empty())
            unsupported(top_node_, "inertial delay with conditional waits");
        classify_startup_edges();
        if (delayed_edges_ && oscillators_.empty())
            unsupported(top_node_, "delayed edge requires an internal periodic clock");
        if (!conditional_.empty() && (!oscillators_.empty() || opts_.four_state))
            unsupported(conditional_.front().front().node, "conditional wait with periodic clocks or four-state scheduling");
        if (has_delay_) {
            if (mixed_clock_scope_)
                unsupported(mixed_clock_scope_, "mixed scope timescales");
            if (!opts_.allow_delays || !opts_.uniform_timescale)
                unsupported(top_node_, "disabled timing or mixed source timescales");
            if (opts_.threads != 1 || opts_.emit_vpi || (res_.stats.seq_procs != 0 && oscillators_.empty() && !startup_edges_))
                unsupported(top_node_, "timed startup with workers, VPI or external-only edge processes");
        }
        if (unsupported_live_force_)
            unsupported(unsupported_live_force_, "live force requires a whole integral target and literal or equal-width variable");
        if (has_delay_ || !force_links_.empty()) {
            if (!force_links_.empty() && opts_.threads != 1)
                unsupported(top_node_, "live force across worker partitions");
            // Discovery and final emission both visit this block.
            force_order_.clear();
            // Sort the union of potential bindings once. Every active subset
            // then settles in one pass, even when IDs run opposite to data flow.
            std::map<int, size_t> pending;
            std::map<int, std::vector<int>> consumers;
            std::queue<int> ready;
            for (const auto& [target, links] : force_links_) {
                auto& count = pending[target];
                for (const auto& [id, link] : links) {
                    if (force_links_.contains(id)) {
                        consumers[id].push_back(target);
                        ++count;
                    }
                    for (const auto& item : items_)
                        if (item->k != IK::Initial && item->rw.writes.contains(id))
                            unsupported(link.second->node, "live force from non-startup driver");
                }
                if (!count) ready.push(target);
            }
            while (!ready.empty()) {
                const int id = ready.front();
                ready.pop();
                force_order_.push_back(id);
                for (int target : consumers[id])
                    if (!--pending.at(target)) ready.push(target);
            }
            for (const auto& [id, count] : pending) {
                if (count) {
                    unsupported(force_links_.at(id).begin()->second.first->node, "potential cycle in live force bindings");
                    break;
                }
            }
        }
    }

    // Straight-line initial blocks have statically known resume points. Group
    // statements by precision tick and inactive iteration at compile time.
    // Runtime-dependent branches and calls retain the ordinary rejection path.
    using StartupSlot = std::pair<uint64_t, size_t>;
    // Preserve process boundaries so the qualification host can distinguish
    // a normal finish from a same-region race with another ready process.
    std::map<StartupSlot, std::vector<std::string>> startup_;
    std::set<int> delayed_writes_;
    Node* mixed_clock_scope_ = nullptr;
    // The scheduler, context and VCD header must agree on the same tick.
    bool set_time_scale(Node* top) {
        top_tunit_ = opts_.time_unit_exponent;
        top_tprec_ = opts_.time_precision_exponent;
        if (const int64_t tu = top->get_field_int("VpiTimeUnit"); tu != 0) top_tunit_ = static_cast<int>(tu);
        if (const int64_t tp = top->get_field_int("VpiTimePrecision"); tp != 0) top_tprec_ = static_cast<int>(tp);
        if (top_tprec_ < -15 || top_tunit_ > 2 || top_tprec_ > top_tunit_) {
            unsupported(top, "invalid timing exponents");
            return false;
        }
        return true;
    }

    bool has_delay_ = false;
    bool timed_masks_ = false; // Fixed after discovery, before emitting any method.

    uint64_t ticks_per_unit() const {
        uint64_t scale = 1;
        for (int exponent = top_tprec_; exponent < top_tunit_; ++exponent) scale *= 10;
        return scale;
    }

    // Place the decimal point directly in precision ticks. Retain the first
    // discarded digit for half-up rounding, even when the explicit unit is
    // smaller than one tick. UINT64_MAX is reserved by the host calendar.
    bool literal_ticks(Node* delay, uint64_t& ticks) const {
        const auto text = delay->get_field_string("VpiDelay");
        std::string_view value(text);
        if (!value.starts_with('#')) return false;
        value.remove_prefix(1);
        if (value.size()>=2 && value.front()=='(' && value.back()==')')
            value = value.substr(1,value.size()-2);
        int unit = top_tunit_;
        const auto suffix = value.find_first_not_of("0123456789.");
        if (suffix!=std::string_view::npos) {
            const auto parsed = vfe::numeric::parse_time_unit(value.substr(suffix));
            if (!parsed) return false;
            unit = -3 * static_cast<int>(*parsed);
            value = value.substr(0,suffix);
        }
        const auto dot = value.find('.');
        if (value.empty() || dot==0 || value.back()=='.' ||
            (dot!=std::string_view::npos && value.find('.',dot+1)!=std::string_view::npos)) return false;
        const auto whole = dot==std::string_view::npos ? value.size() : dot;
        const auto count = value.size() - (dot!=std::string_view::npos);
        const auto cut = static_cast<int64_t>(whole) + unit - top_tprec_;
        auto digit = [&](size_t index) -> unsigned {
            if (index>=count) return 0;
            return value[index + (index>=whole)] - '0';
        };
        uint64_t result = 0;
        for (int64_t i=0; i<cut; ++i) {
            const unsigned d = digit(static_cast<size_t>(i));
            if (result > (UINT64_MAX-1-d)/10) return false;
            result = result*10 + d;
        }
        if (cut>=0 && digit(static_cast<size_t>(cut))>=5) ++result;
        if (result==UINT64_MAX) return false;
        ticks = result;
        return true;
    }

    bool advance_startup(Node* delay, StartupSlot& slot) {
        uint64_t ticks = 0;
        if (!literal_ticks(delay,ticks)) return false;
        if (!ticks) {
            ++slot.second;
            return true;
        }
        if (ticks >= UINT64_MAX - slot.first) return false;
        slot = {slot.first + ticks, 0};
        return true;
    }

    // A periodic self-inversion has one live deadline. Only accept forms
    // whose target and operand resolve to the same one-bit storage.
    struct Oscillator { Item* item; Sig* target; uint64_t period; };
    std::vector<Oscillator> oscillators_;

    // Edge and inertial continuations cannot resume in an inactive slot.
    bool edge_ticks(Node* delay, uint64_t& ticks) const {
        return literal_ticks(delay,ticks) && ticks!=0;
    }
    // A delayed always process is not listening for edges while suspended.
    // Each stage reads live storage only when due. The existing active/NBA
    // dispatch snapshots it with the other processes ready at that tick.
    size_t delayed_edges_ = 0;
    bool lower_delayed_edge(Item& it) {
        if (!compat() || !opts_.require_executable_timing || opts_.four_state || !it.body || it.iff)
            return false;
        std::vector<Node*> body;
        if (it.body->object_type() == OT::Begin && lst(it.body, "Variables").empty()) {
            auto stmts = lst(it.body, "Stmts");
            body.assign(stmts.begin(), stmts.end());
        } else body.push_back(it.body);
        if (std::none_of(body.begin(), body.end(), [](Node* s) {
                return s && s->object_type() == OT::DelayControl;
            })) return false;

        it.delayed_edge = static_cast<int>(delayed_edges_++);
        const auto id = std::to_string(it.delayed_edge);
        const auto pc = "_edge_pc" + id;
        const auto due = "_edge_due" + id;
        it.code = "    switch (" + pc + ") {\n    case 0: {\n";
        unsigned stage = 0;
        for (Node* stmt : body) {
            while (stmt && stmt->object_type() == OT::DelayControl) {
                uint64_t ticks = 0;
                if (!edge_ticks(stmt, ticks)) {
                    unsupported(stmt, "edge delay requires a positive decimal literal at simulation precision");
                    return true;
                }
                const auto delta = std::to_string(ticks) + "ULL";
                const auto next = std::to_string(++stage);
                it.code += "      if (_ctx->time() >= ~0ULL - " + delta + ") { _osc_error(); return; }\n"
                           "      " + due + " = _ctx->time() + " + delta + "; " + pc + " = " + next +
                           "; return;\n    }\n    case " + next + ": {\n";
                stmt = ref1(stmt, "Stmt");
            }
            if (stmt && stmt->object_type() != OT::NullStmt) gen_stmt(stmt, it.code, 3, false);
        }
        it.code += "      " + pc + " = 0; " + due + " = ~0ULL; return;\n    }\n    }\n";
        return true;
    }

    void lower_oscillator(Item& it) {
        StartupSlot slot{};
        Node* stmt = ref1(it.body, "Stmt");
        Node* lhs = stmt && stmt->object_type() == OT::Assignment ? ref1(stmt, "Lhs") : nullptr;
        Node* rhs = lhs ? ref1(stmt, "Rhs") : nullptr;
        Sig* target = lhs && lhs->object_type() == OT::RefObj ? resolve_ref(lhs).sig : nullptr;
        Sig* source = nullptr;
        if (rhs && rhs->object_type() == OT::Operation) {
            const auto op = rhs->get_field_int("VpiOpType");
            auto args = lst(rhs, "Operands");
            if ((op == V::VpiBitNegOp || op == V::VpiNotOp) && args.size() == 1 &&
                args[0] && args[0]->object_type() == OT::RefObj)
                source = resolve_ref(args[0]).sig;
        }
        if (!target || target != source || target->w != 1 || target->vkind || target->is_net ||
            target->dir == 1 || target->dir == 3 || !stmt->get_field_bool("VpiBlocking") ||
            !advance_startup(it.body, slot) || !slot.first) {
            unsupported(it.body, "periodic process requires positive literal delay and blocking scalar self-inversion");
            return;
        }
        oscillators_.push_back({&it, target, slot.first});
        gen_stmt(stmt, it.code, 3, false);
    }

    // Expose the earliest precision tick through the existing host API.
    // Update coincident clocks together before combinational settling and
    // edge sampling. No runtime allocation or polling on intervening ticks.
    std::string oscillator_members() const {
        std::string code, minimum, updates;
        if (!inertial_.empty()) {
            // Re-evaluation with the same pending value must not postpone
            // its deadline. Returning to the committed value cancels a pulse.
            code += R"CPP(  struct _Inertial {
    uint64_t value = 0, pending = 0, due = ~0ULL;
    bool valid = false;
    bool changed(uint64_t input) {
      if (valid && input == value) return false;
      valid = true;
      value = input;
      return true;
    }
    bool schedule(uint64_t input, uint64_t now, uint64_t ticks) {
      if (valid && input == value) due = ~0ULL;
      else if (due == ~0ULL || input != pending) {
        if (now >= ~0ULL - ticks) return false;
        pending = input;
        due = now + ticks;
      }
      return true;
    }
    uint64_t commit() {
      due = ~0ULL;
      valid = true;
      return value = pending;
    }
  };
)CPP";
            for (const auto& stage : inertial_) {
                const auto& name = stage.name;
                code += "  _Inertial " + name + ";\n";
                minimum += "    if (" + name + ".due < next) next = " + name + ".due;\n";
                updates += "    if (now == " + name + ".due) " +
                           (stage.target.empty() ? "" : stage.target + " = ") + name + ".commit();\n";
            }
        }
        if (has_delay_) minimum += "    if (_deadlines[_slot] < next) next = _deadlines[_slot];\n";
        for (size_t i = 0; i < delayed_edges_; ++i) {
            const auto id = std::to_string(i);
            code += "  uint64_t _edge_due" + id + " = ~0ULL; unsigned _edge_pc" + id + " = 0;\n";
            minimum += "    if (_edge_due" + id + " < next) next = _edge_due" + id + ";\n";
        }
        for (size_t i = 0; i < oscillators_.size(); ++i) {
            const auto& osc = oscillators_[i];
            const auto at = "_osc_at" + std::to_string(i);
            const auto period = std::to_string(osc.period) + "ULL";
            code += "  uint64_t " + at + " = " + period + ";\n";
            minimum += "    if (" + at + " < next) next = " + at + ";\n";
            updates += "    if (now == " + at + ") {\n" + osc.item->code +
                       "      if (now >= ~0ULL - " + period + ") { _osc_error(); return; }\n"
                       "      " + at + " += " + period + ";\n    }\n";
        }
        return code + "  bool eventsPending() const { return nextTimeSlot() != ~0ULL; }\n"
               "  uint64_t nextTimeSlot() const {\n    if (_finished) return ~0ULL;\n"
               "    uint64_t next = ~0ULL;\n" + minimum + "    return next;\n  }\n"
               "  void _osc_error() { std::fputs(\"VSIM_OSCILLATOR_DEADLINE\\n\", stderr); "
               "_aborted = _finished = true; _ctx->recordError(); _ctx->gotFinish(true); }\n"
               "  void _osc_tick() {\n    const auto now = _ctx->time(), due = nextTimeSlot();\n"
               "    if (now < due) return;\n    if (now > due) { _osc_error(); return; }\n" +
               updates + "    eval_comb0();\n  }\n";
    }

    // A finite initial continuation advances monotonically. A blocked
    // predicate must not consume its statement or restart earlier stages.
    struct WaitStage {
        Node* node;
        std::string predicate, body;
        uint64_t delay = 0; // Positive precision ticks for a timed continuation.
    };
    std::vector<std::vector<WaitStage>> conditional_;

    bool wait_predicate(Node* n) {
        if (!n) return false;
        switch (n->object_type()) {
            case OT::Constant:
            case OT::RefObj: return true;
            case OT::BitSelect: {
                const Ref base = base_of(n);
                return (base.sig || base.arr) && wait_predicate(ref1(n, "VpiIndex"));
            }
            case OT::Operation: {
                // Polling a predicate must not perform a write, including
                // one hidden in a select index or a nested expression.
                const auto op = n->get_field_int("VpiOpType");
                if (op == V::VpiAssignmentOp || op == V::VpiPostIncOp || op == V::VpiPostDecOp ||
                    op == V::VpiPreIncOp || op == V::VpiPreDecOp) return false;
                for (auto* operand : lst(n, "Operands"))
                    if (!wait_predicate(operand)) return false;
                return true;
            }
            case OT::MethodFuncCall:
                return n->name() == "size" && lst(n, "Tf_call_args").empty() &&
                       wait_predicate(ref1(n, "Prefix"));
            default: return false;
        }
    }

    std::string wait_members() const {
        std::string code, calls, minimum;
        for (size_t i = 0; i < conditional_.size(); ++i) {
            const auto id = std::to_string(i);
            const auto pc = "_condition_pc" + id;
            const auto due = "_condition_due" + id;
            if (std::any_of(conditional_[i].begin(), conditional_[i].end(),
                            [](const WaitStage& s) { return s.delay != 0; })) {
                code += "  uint64_t " + due + " = ~0ULL;\n";
                minimum += "    if (" + due + " < next) next = " + due + ";\n";
            }
            code += "  unsigned " + pc + " = 0;\n  bool _resume_condition" + id +
                    "() {\n    bool advanced = false;\n";
            unsigned step = 0;
            for (const auto& stage : conditional_[i]) {
                code += "    if (" + pc + " == " + std::to_string(++step) + ") {\n";
                if (stage.delay) {
                    // Arm exactly once on arrival, not at elaboration or on
                    // subsequent polls. The all-ones tick is reserved.
                    const auto ticks = std::to_string(stage.delay) + "ULL";
                    code += "      if (" + due + " == ~0ULL) {\n"
                            "        if (_ctx->time() >= ~0ULL - " + ticks + ") {\n"
                            "          std::fputs(\"VSIM_WAIT_DEADLINE_OVERFLOW\\n\", stderr);\n"
                            "          _record_task(true, true);\n        }\n"
                            "        " + due + " = _ctx->time() + " + ticks + ";\n      }\n"
                            "      if (_ctx->time() < " + due + ") return advanced;\n"
                            "      " + due + " = ~0ULL;\n";
                } else code += "      if (!(" + stage.predicate + ")) return advanced;\n";
                code += "      ++" + pc + "; advanced = true;\n" + stage.body + "    }\n";
            }
            code += "    return advanced;\n  }\n";
            calls += "      if (_resume_condition" + id + "()) { progressed = true; eval_comb0(); }\n";
        }
        // Revisit earlier processes if a later one released them. Every
        // successful pass permanently consumes at least one wait.
        code += "  uint64_t _next_condition_slot() const {\n    uint64_t next = _deadlines[_slot];\n" +
                minimum + "    return next;\n  }\n";
        return code + "  bool _wake_conditions() {\n    bool any = false;\n"
                      "    eval_comb0();\n    for (;;) {\n      bool progressed = false;\n" +
               calls + "      if (!progressed) return any;\n      any = true;\n    }\n  }\n"
                       "  void _settle_conditions() {\n    snap0();\n"
                       "    while (_wake_conditions()) { commit0(); snap0(); }\n  }\n";
    }

    // Each suspension has a private baseline. A blocking write earlier in
    // the same process must not retroactively satisfy the newly armed wait.
    std::string arm_wait(const Item& it) {
        auto id = std::to_string(it.wait_process);
        std::string arm = "      _wait_last" + id + " = (" + gen(it.arm_signal, 1, false) + " & 1u);\n";
        if (it.k == IK::Initial) arm += "      _wait_pc" + id + " = 0;\n";
        return arm;
    }

    void lower_startup(Item& it) {
        if (persistent_startup_block(it.body)) {
            auto* saved = cur_scope_;
            for (auto* v : lst(it.body,"Variables"))
                if (startup_inits_.contains(v)) emit_scalar_init(v,it.code);
            cur_scope_ = saved;
        }
        StartupSlot slot{};
        StartupSlot last_emitted{};
        std::vector<WaitStage>* stages = nullptr;
        bool saw_fork = false;
        // A direct timed task without frame storage can share its caller's
        // calendar cursor. Each activation expands independently, including
        // simultaneous fork children. Never expand recursive or unbounded DAGs.
        std::unordered_set<Fn*> active_tasks;
        size_t expanded = 0;
        std::function<void(Node*,bool)> append = [&](Node* stmt, bool child) {
            while (!stages && stmt && stmt->object_type() == OT::DelayControl) {
                has_delay_ = true;
                if (!advance_startup(stmt, slot)) {
                    unsupported(stmt, "nonliteral or overflowing procedural delay context=" + delay_context(stmt));
                    return;
                }
                stmt = ref1(stmt, "Stmt");
            }
            if (!stages && stmt && stmt->object_type()==OT::Begin &&
                lst(stmt,"Variables").empty() && (child || !active_tasks.empty())) {
                for (auto* part : lst(stmt,"Stmts")) append(part,child);
                return;
            }
            if (!stages && !it.arm_signal && stmt && stmt->object_type()==OT::TaskCall &&
                lst(stmt,"Tf_call_args").empty()) {
                auto* task = resolve_fn(stmt);
                if (!task) return;
                auto* body = ref1(task->node,"Stmt");
                if (task->is_task && !task->owner_cls && task->params.empty() &&
                    task->locals.empty() && task->automatic_containers.empty() &&
                    task->local_arr_inits.empty() && lst(task->node,"Variables").empty() && body) {
                    bool timed = body->object_type()==OT::DelayControl;
                    if (body->object_type()==OT::Begin && lst(body,"Variables").empty())
                        for (auto* part : lst(body,"Stmts"))
                            timed |= part && part->object_type()==OT::DelayControl;
                    if (timed) {
                        if (active_tasks.size()>=128 || ++expanded>4096 || !active_tasks.insert(task).second) {
                            unsupported(stmt,"recursive or excessive timed task expansion");
                            return;
                        }
                        auto* saved = cur_scope_;
                        cur_scope_ = task->node;
                        append(body,child);
                        cur_scope_ = saved;
                        active_tasks.erase(task);
                        return;
                    }
                }
            }
            if (!active_tasks.empty() && stmt && stmt->object_type()==OT::WaitStmt) {
                unsupported(stmt,"conditional wait in a timed task requires a runtime frame");
                return;
            }
            // A do/while with a literal false condition executes exactly
            // once. Keep its body and any embedded assertion intact.
            bool once = false;
            if (child && stmt && stmt->object_type() == OT::DoWhile) {
                auto* condition = ref1(stmt, "VpiCondition");
                if (condition && condition->object_type() == OT::Constant) {
                    const auto value = parse_const(condition);
                    once = value.ok && value.w && value.w <= 64 && !value.v() &&
                           std::none_of(value.b4.begin(), value.b4.end(), [](auto bits) { return bits != 0; });
                }
            }
            if (child && stmt && !once && stmt->object_type() != OT::TaskCall &&
                stmt->object_type() != OT::Assignment &&
                stmt->object_type() != OT::NullStmt && stmt->object_type() != OT::SysTaskCall &&
                stmt->object_type() != OT::IfStmt && stmt->object_type() != OT::IfElse) {
                unsupported(stmt, "fork child requires straight-line statements and constant delays");
                return;
            }
            std::string body;
            // Keep time-zero clock initialization legal, but identify later
            // drivers even if that signal was already written at time zero.
            RW delayed;
            auto* process = cur_rw_;
            if (slot != StartupSlot{}) cur_rw_ = &delayed;
            if (!child && stmt && stmt->object_type() == OT::WaitStmt) {
                auto* condition = ref1(stmt, "VpiCondition");
                if (saw_fork || !wait_predicate(condition)) {
                    unsupported(stmt, "conditional wait requires a pure predicate and no fork in this process");
                    cur_rw_ = process;
                    return;
                }
                if (!stages) {
                    const auto id = std::to_string(conditional_.size());
                    stages = &conditional_.emplace_back();
                    has_delay_ = true;
                    body = "      _condition_pc" + id + " = 1; _resume_condition" + id + "();\n";
                }
                const auto width = self(condition).w;
                stages->push_back({stmt, nz(gen(condition, width, false), width), {}});
                stmt = ref1(stmt, "VpiStmt");
            }
            if (stages) {
                while (stmt && stmt->object_type() == OT::DelayControl) {
                    StartupSlot relative{};
                    if (!advance_startup(stmt, relative) || !relative.first) {
                        unsupported(stmt, "delay after wait requires a positive literal tick interval");
                        cur_rw_ = process;
                        return;
                    }
                    stages->push_back({stmt, {}, {}, relative.first});
                    stmt = ref1(stmt, "Stmt");
                }
                gen_stmt(stmt, stages->back().body, 3, false);
            } else if (!stmt && it.arm_signal) body = arm_wait(it);
            else gen_stmt(stmt, body, 3, false);
            cur_rw_ = process;
            delayed_writes_.insert(delayed.writes.begin(), delayed.writes.end());
            process->writes.merge(delayed.writes);
            process->reads.merge(delayed.reads);
            if (slot == StartupSlot{}) it.code += body;
            else {
                auto& ready = startup_[slot];
                if (!body.empty()) {
                    if (last_emitted != slot) ready.emplace_back();
                    ready.back() += "      {\n" + body + "      }\n";
                    last_emitted = slot;
                }
            }
        };
        auto launch = [&](Node* stmt) {
            // Each child inherits the same (tick, inactive iteration). The
            // barrier is the latest child completion, not the sum of delays.
            const auto entry = slot;
            auto barrier = entry;
            for (auto* branch : lst(stmt, "Stmts")) {
                slot = entry;
                last_emitted = {};
                if (process_type_ && entry==StartupSlot{} && opts_.require_executable_timing &&
                    opts_.threads==1 && !opts_.four_state) {
                    // Child process identity and engine must agree throughout
                    // method calls, including constructors and exceptional exit.
                    // gen_stmt rejects any suspension inside this frame.
                    it.code+="      {\n"
                             "        struct Restore { decltype(_current)& slot; decltype(_current) parent;\n"
                             "          ~Restore() { slot=parent; } } _restore{_current,_current};\n"
                             "        _current=std::make_shared<"+process_type_->cpp+">();\n"
                             "        _current->_rng.seed(vsim_rt::sv_rand());\n"
                             "        vsim_rt::ProcessRngScope _child_rng(_current->_rng);\n";
                    gen_stmt(branch,it.code,4,false);
                    it.code+="      }\n";
                } else if (branch && branch->object_type() == OT::Begin && lst(branch, "Variables").empty()) {
                    for (auto* part : lst(branch, "Stmts")) append(part, true);
                } else append(branch, true);
                barrier = std::max(barrier, slot);
            }
            slot = entry;
            last_emitted = {};
            return barrier;
        };
        // Detached children become runnable when the parent suspends or
        // terminates. Keep their latest completion for a later wait fork.
        std::vector<Node*> deferred;
        Node* pending_case=nullptr;
        bool used_queue=false;
        StartupSlot children_done{};
        auto release = [&]() {
            if (pending_case) {
                // Capture a seed per dynamic activation, then evaluate
                // weights and assignments only when the parent suspends.
                it.code+="      for (auto seed:_fork_seeds) {\n"
                         "        std::mt19937_64 engine(seed);\n"
                         "        vsim_rt::ProcessRngScope _child_rng(engine);\n";
                gen_stmt(pending_case,it.code,4,false);
                it.code+="      }\n";
                pending_case=nullptr;
            }
            for (auto* fork : deferred)
                children_done = std::max(children_done, launch(fork));
            deferred.clear();
        };
        auto dispatch = [&](Node* stmt) {
            if (!stmt) return;
            const auto kind = stmt->object_type();
#if defined(VFE_UHDM_FORK_JOIN_MODES) && defined(VFE_UHDM_FORK_CONTROLS)
            if (kind==OT::ForStmt && !used_queue && !saw_fork && !stages && !process_type_ &&
                slot==StartupSlot{} && opts_.require_executable_timing && opts_.threads==1 && !opts_.four_state) {
                auto* body=ref1(stmt,"VpiStmt");
                if (body && body->object_type()==OT::Begin && lst(body,"Variables").empty() &&
                    lst(body,"Stmts").size()==1) body=lst(body,"Stmts").front();
                if (body && body->object_type()==OT::ForkStmt && body->get_field_int("VpiJoinType")==V::VpiJoinNone &&
                    lst(body,"Variables").empty() && lst(body,"Stmts").size()==1 &&
                    detached_case(lst(body,"Stmts").front())) {
                    used_queue=saw_fork=true;
                    pending_case=lst(body,"Stmts").front();
                    it.code+="      std::vector<uint64_t> _fork_seeds;\n";
                    detached_site_=body;
                    append(stmt,false);
                    detached_site_=nullptr;
                    return;
                }
            }
#endif
            if (kind == OT::ForkStmt || kind == OT::NamedFork) {
                if (is_synchronous_fork(stmt)) {
                    if (stmt->get_field_int("VpiJoinType") != V::VpiJoinNone) release();
                    append(stmt, false);
                    return;
                }
                if (kind == OT::ForkStmt) direct_fork_ = true;
            }
            if (kind == OT::ForkStmt || kind == OT::NamedFork || kind == OT::WaitFork) {
                saw_fork = true;
                if (stages) {
                    unsupported(stmt, "fork control after conditional wait");
                    return;
                }
            }
            if (kind == OT::DisableFork) {
                unsupported(stmt, "disable fork requires cancellable children");
                return;
            }
            if (kind == OT::WaitFork) {
                release();
                if (method_fork_site_) it.code+="      _release_children();\n";
                slot = std::max(slot, children_done);
                return;
            }
            if (kind != OT::ForkStmt && kind != OT::NamedFork) {
                if (kind == OT::DelayControl) release();
                append(stmt, false);
                return;
            }
            if (kind == OT::NamedFork && contains_disable_of(stmt, stmt)) {
                unsupported(stmt, "FORK_FRAME: timed named fork disable requires cancellable runtime");
                return;
            }
#if defined(VFE_UHDM_FORK_JOIN_MODES) && defined(VFE_UHDM_FORK_CONTROLS)
            const auto mode = stmt->get_field_int("VpiJoinType");
            if (!lst(stmt, "Variables").empty() || (mode != V::VpiJoin && mode != V::VpiJoinNone)) {
                unsupported(stmt, "fork requires join or join_none without local storage");
            } else if (mode == V::VpiJoinNone) {
                deferred.push_back(stmt);
            } else {
                release();
                slot = launch(stmt);
            }
#else
            unsupported(stmt, "fork requires frontend with join modes and child controls");
#endif
        };
        if (it.arm_signal) {
            // The prefix was flattened at statement boundaries. Its delay
            // markers share the normal calendar with other initial blocks.
            for (auto* stmt : it.segment) {
                if (stmt->object_type() == OT::DelayControl) {
                    has_delay_ = true;
                    if (!advance_startup(stmt, slot) || slot.second)
                        unsupported(stmt, "edge wait prefix requires a positive constant delay");
                } else if (stmt->object_type() == OT::WaitStmt || stmt->object_type() == OT::ForkStmt || stmt->object_type() == OT::NamedFork) {
                    unsupported(stmt, "conditional or fork prefix before event control");
                } else append(stmt, false);
            }
            append(nullptr, false);
        } else if (persistent_startup_block(it.body)) {
            for (Node* stmt : lst(it.body, "Stmts")) dispatch(stmt);
        } else dispatch(it.body);
        release();
    }

    // Drain inactive work before committing sampled assignments. Deadline
    // checks prevent a host from silently executing a skipped slot late.
    std::string startup_members() const {
        std::string code;
        if (!opts_.four_state) {
            for (Sig* s : parts_[0].nba_sigs)
                code += "  uint64_t _pending" + std::to_string(s->id) + " = 0;\n";
        }
        code += "  bool _startup_peer_pending = false;\n";
        code += "  unsigned _slot = 0;\n  static constexpr uint64_t _deadlines[] = {0ULL";
        uint64_t previous = 0;
        for (const auto& [key, body] : startup_) {
            if (key.first != previous) code += ", " + std::to_string(key.first) + "ULL";
            previous = key.first;
        }
        code += ", ~0ULL};\n";
        const bool waiting = !conditional_.empty();
        if (oscillators_.empty() && inertial_.empty()) {
            const std::string next = waiting ? "_next_condition_slot()" : "_deadlines[_slot]";
            code += "  bool eventsPending() const { return nextTimeSlot() != ~0ULL; }\n"
                    "  uint64_t nextTimeSlot() const { return _finished ? ~0ULL : " + next + "; }\n";
        }
        if (waiting) code += wait_members();
        code += "  void resume_initial() {\n    if (_finished) return;\n"
                "    const auto due = _deadlines[_slot];\n";
        // Host pin changes may release a wait between deadlines, or when
        // every timed process is exhausted. No calendar slot is consumed.
        if (waiting)
            code += "    if (_ctx->time() > _next_condition_slot()) {\n"
                    "      std::fputs(\"VSIM_MISSED_DEADLINE\\n\", stderr); _record_task(true, true);\n    }\n"
                    "    if (due == ~0ULL || _ctx->time() < due) { _settle_conditions(); return; }\n";
        else code += "    if (due == ~0ULL || _ctx->time() < due) return;\n";
        code += "    if (_ctx->time() != due) { std::fputs(\"VSIM_MISSED_DEADLINE\\n\", stderr); "
                "_aborted = _finished = true; _ctx->gotFinish(true); return; }\n";
        code += opts_.four_state ? "    snap();\n" : "    snap0();\n";
        code += "    try { _run_startup_slot();\n";
        if (waiting) {
            // Active wakeups precede NBA. A commit may in turn release
            // another blocked process, requiring a fresh NBA snapshot.
            code += "      _wake_conditions();\n"
                    "      commit0(); _settle_conditions();\n";
        } else if (opts_.four_state) {
            code += "      if (!_finished) { commit(); settle(); }\n";
        } else if (startup_edges_) {
            // Blocking clock changes wake readers before the pending NBA
            // writes commit. The first active pass shares this slot's snapshot.
            code += "      eval_comb0(); eval_p0(true);\n";
        } else code += "      if (!_finished) { commit0(); eval_comb0(); }\n";
        code += "    } catch (const ModelExit&) {}\n  }\n"
                "  void _run_startup_slot() {\n    switch (_slot++) {\n    case 0: {\n";
        // ModelExit leaves the flag set only when a later peer in the
        // same active/inactive iteration has not had its turn.
        size_t pending = 0;
        for (const auto& item : items_)
            if (item->k == IK::Initial && !item->code.empty()) ++pending;
        for (const auto& item : items_) {
            if (item->k != IK::Initial || item->code.empty()) continue;
            code += --pending ? "    _startup_peer_pending = true;\n" : "    _startup_peer_pending = false;\n";
            code += "    {\n" + item->code + "    }\n";
        }
        unsigned index = 0;
        previous = 0;
        for (const auto& [key, body] : startup_) {
            if (key.first != previous) {
                code += "    break; }\n    case " + std::to_string(++index) + ": {\n";
                previous = key.first;
            } else code += waiting ? "      _wake_conditions();\n" : "      eval_comb0();\n";
            for (size_t i = 0; i < body.size(); ++i) {
                code += i + 1 < body.size() ? "      _startup_peer_pending = true;\n" :
                                              "      _startup_peer_pending = false;\n";
                code += body[i];
            }
        }
        return code + "    break; }\n    }\n  }\n";
    }

    // Initial calls may nest through functions and class methods. Unwind only
    // to the startup boundary, leaving model construction and host cleanup intact.
    std::string initial_code() const {
        std::string code = "    try {\n";
        for (const auto& it : items_)
            if (it->k == IK::Initial) {
                code += "    {\n";
                // A task or constructor called by this initial shares its engine.
                if (process_type_) code+="      _current=std::make_shared<"+process_type_->cpp+">();\n"
                                          "      vsim_rt::ProcessRngScope _bind(_current->_rng);\n";
                if (method_fork_site_) code+=
                    "      _ChildList jobs; _children=&jobs;\n"
                    "      struct ResetChildren { _ChildList*& slot; ~ResetChildren(){ slot=nullptr; } } reset{_children};\n";
                code += it->code;
                if (method_fork_site_) code+="      _release_children();\n";
                code += "    }\n";
            }
        return code + "    } catch (const ModelExit&) {}\n";
    }

    std::string final_code() const {
        std::string code = compat()
            ? "  struct ModelExit : vsim_rt::VModelExit {};\n  bool _finalized = false;\n"
            : "  struct ModelExit {};\n  bool _finalized = false;\n";
        code += "  void final() {\n    if (_finalized) return;\n    _finalized = true;\n";
        if (any_oop_) code += "    _Owner _owner(this);\n";
        // Termination tasks can also be called from final.
        code += "    try {\n" + sva_final_;
        for (const auto& it : items_)
            if (it->k == IK::Final) code += "    {\n" + it->code + "    }\n";
        code += "    } catch (const ModelExit&) {}\n";
        return code + "  }\n";
    }

    // ---- Phase D: C++20 coroutine lowering (two-state single-thread compat) ----
    template<class FnCb>
    void walk_coro_ast(Node* s, FnCb&& cb, unsigned depth = 0) const {
        if (!s || depth > 256) return;
        cb(s);
        switch (s->object_type()) {
            case OT::Begin:
            case OT::NamedBegin:
            case OT::ForkStmt:
            case OT::NamedFork:
                for (Node* c : lst(s, "Stmts")) walk_coro_ast(c, cb, depth + 1);
                break;
            case OT::IfStmt:
            case OT::IfElse:
                walk_coro_ast(ref1(s, "VpiStmt"), cb, depth + 1);
                walk_coro_ast(ref1(s, "VpiElseStmt"), cb, depth + 1);
                break;
            case OT::CaseStmt:
                for (Node* ci : lst(s, "Case_items")) walk_coro_ast(ref1(ci, "Stmt"), cb, depth + 1);
                break;
            case OT::ForStmt:
                for (Node* i0 : lst(s, "VpiForInitStmts")) walk_coro_ast(i0, cb, depth + 1);
                for (Node* i1 : lst(s, "VpiForIncStmts")) walk_coro_ast(i1, cb, depth + 1);
                walk_coro_ast(ref1(s, "VpiStmt"), cb, depth + 1);
                break;
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::ForeverStmt:
            case OT::WaitStmt:
                walk_coro_ast(ref1(s, "VpiStmt"), cb, depth + 1);
                break;
            case OT::DelayControl:
            case OT::EventControl:
                walk_coro_ast(ref1(s, "Stmt"), cb, depth + 1);
                break;
            case OT::ImmediateAssert:
            case OT::ImmediateAssume:
            case OT::ImmediateCover:
                walk_coro_ast(ref1(s, "Stmt"), cb, depth + 1);
                walk_coro_ast(ref1(s, "Else_stmt"), cb, depth + 1);
                break;
            default:
                break;
        }
    }

    Fn* resolve_coro_call(Node* s, Cls* owner_hint) {
        if (!s) return nullptr;
        Cls* saved = cur_cls_;
        Node* saved_sc = cur_scope_;
        cur_cls_ = owner_hint;
        cur_scope_ = s;
        Fn* res = nullptr;
        if (s->object_type() == OT::MethodTaskCall && !resolve_scope_fn(s)) {
            Node* pfx = ref1(s, "Prefix");
            Cls* pc = nullptr;
            if (pfx && pfx->object_type() == OT::RefObj && pfx->name() == "super") {
                pc = owner_hint ? owner_hint->base : nullptr;
            } else {
                pc = infer_cls(pfx);
            }
            if (pc) res = pc->find_method(s->name());
        } else if (s->object_type() == OT::TaskCall || s->object_type() == OT::MethodTaskCall) {
            res = resolve_fn(s);
        }
        cur_scope_ = saved_sc;
        cur_cls_ = saved;
        return res;
    }

    bool stmt_has_coro_op(Node* root) {
        if (!root) return false;
        bool found = false;
        walk_coro_ast(root, [&](Node* s) {
            if (found) return;
            switch (s->object_type()) {
                case OT::DelayControl:
                case OT::EventControl:
                case OT::WaitStmt:
                case OT::WaitFork:
                case OT::DisableFork:
                case OT::ForkStmt:
                case OT::NamedFork:
                case OT::EventStmt:
                    found = true;
                    break;
                case OT::Disable:
                    found = true;
                    break;
                case OT::SysTaskCall:
                    if (s->name() == "vfe.event.trigger" || s->name() == "vfe.event.nbtrigger" ||
                        s->name() == "vfe.event.nbtrigger_ev" || s->name() == "vfe.event.wait_order")
                        found = true;
                    break;
                case OT::IfStmt:
                case OT::IfElse:
                    if (Node* wc = ref1(s, "VpiCondition"); wc && wc->object_type() == OT::SysFuncCall &&
                        wc->name() == "vfe.event.wait_order")
                        found = true;
                    break;
                case OT::TaskCall:
                case OT::MethodTaskCall:
                    if (Node* tn = ref1(s, "Task")) {
                        for (const Fn* cf : coro_fns_)
                            if (cf->node == tn) { found = true; break; }
                    }
                    if (!found) {
                        if (Fn* callee = resolve_coro_call(s, cur_cls_)) {
                            if (coro_fns_.contains(callee) ||
                                (callee->owner_cls && callee->owner_cls->is_process &&
                                 callee->node->name() == "suspend"))
                                found = true;
                        }
                    }
                    break;
                default:
                    break;
            }
        });
        return found;
    }

    bool stmt_has_any_timing_or_fork(Node* root) const {
        bool found = false;
        walk_coro_ast(root, [&](Node* s) {
            if (found) return;
            switch (s->object_type()) {
                case OT::DelayControl:
                case OT::EventControl:
                case OT::WaitStmt:
                case OT::WaitFork:
                case OT::DisableFork:
                case OT::ForkStmt:
                case OT::NamedFork:
                    found = true;
                    break;
                default:
                    break;
            }
        });
        return found;
    }

    void reset_coro_emit() {
        coro_helpers_.clear();
        coro_cls_helpers_.clear();
        coro_init_launches_.clear();
        coro_trigs_.clear();
        coro_trig_map_.clear();
        coro_helper_id_ = 0;
        coro_has_wait_ = false;
        coro_has_nba_ = false;
    }

    void detect_coro_mode() {
        use_coro_ = false;
        coro_fns_.clear();
        disabled_targets_.clear();
        coro_dq_ids_.clear();
        non_coro_blocks_.clear();
        coro_dyn_scopes_.clear();
        coro_dyn_scope_order_.clear();
        coro_promoted_locals_.clear();
        active_dyn_scopes_.clear();

        // Always record non-coroutine blocks (always @(edge), always_comb, assign)
        // so illegal disable targeting them always emits DISABLE_TARGET.
        for (const auto& itp : items_) {
            if (itp->k == IK::Seq || itp->k == IK::Comb) {
                walk_coro_ast(itp->body, [&](Node* s) {
                    if (s->object_type() == OT::NamedBegin || s->object_type() == OT::NamedFork)
                        non_coro_blocks_.insert(s);
                });
            }
        }

        if (!opts_.enable_coroutines || opts_.four_state || opts_.threads != 1 || vpi() || !compat() ||
            !opts_.require_executable_timing || !opts_.allow_delays ||
            !opts_.uniform_timescale || mixed_clock_scope_ ||
            !net_controls_.empty()) {
            return;
        }

        // Preserve existing non-coroutine paths for force/release, non-task forks, randcase forks, and Seq/Comb forks.
        bool abort_coro = false;
        auto check_disqualifiers = [&](Node* root, const Fn* owner_fn, bool is_seq_or_comb) {
            walk_coro_ast(root, [&](Node* s) {
                if (abort_coro) return;
                if (s->object_type() == OT::Force || s->object_type() == OT::Release) {
                    abort_coro = true;
                    return;
                }
                if (s->object_type() == OT::ForkStmt || s->object_type() == OT::NamedFork) {
                    if (is_seq_or_comb || (owner_fn && !owner_fn->is_task)) {
                        abort_coro = true;
                        return;
                    }
                    walk_coro_ast(s, [&](Node* inner) {
                        if (inner->object_type() == OT::CaseStmt && inner->get_field_int("VpiRandType") == 2)
                            abort_coro = true;
                    });
                }
            });
        };
        for (const auto& itp : items_)
            check_disqualifiers(itp->body, nullptr, itp->k == IK::Seq || itp->k == IK::Comb);
        for (const auto& fp : fns_)
            check_disqualifiers(ref1(fp->node, "Stmt"), fp.get(), false);
        for (const auto& cp : classes_)
            for (Fn* m : cp->methods)
                check_disqualifiers(ref1(m->node, "Stmt"), m, false);
        if (abort_coro) return;

        // Collect all tasks for fixed-point analysis.
        std::vector<Fn*> all_tasks;
        for (const auto& fp : fns_) if (fp->is_task) all_tasks.push_back(fp.get());
        for (const auto& cp : classes_)
            for (Fn* m : cp->methods) if (m->is_task) all_tasks.push_back(m);

        // Pre-seed builtin blocking IPC methods into coro_fns_.
        for (const auto& cp : classes_) {
            if (cp->is_process) {
                if (Fn* m = cp->find_method("await")) coro_fns_.insert(m);
            } else if (cp->is_semaphore) {
                if (Fn* m = cp->find_method("get")) coro_fns_.insert(m);
            } else if (cp->is_mailbox) {
                for (const char* mn : {"put", "get", "peek"})
                    if (Fn* m = cp->find_method(mn)) coro_fns_.insert(m);
            }
        }

        // Collect all disable targets in Initial/Periodic/Task trees.
        auto scan_disables = [&](Node* root, const Fn* cur_f) {
            walk_coro_ast(root, [&](Node* s) {
                if (s->object_type() != OT::Disable) return;
                Node* ref = ref1(s, "VpiExpr");
                Node* tgt = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                if (!tgt || non_coro_blocks_.contains(tgt)) return;
                if (tgt->object_type() == OT::NamedBegin || tgt->object_type() == OT::NamedFork ||
                    tgt->object_type() == OT::Task) {
                    (void)cur_f;
                    disabled_targets_.insert(tgt);
                }
            });
        };
        for (const auto& itp : items_)
            if (itp->k == IK::Initial || itp->k == IK::Periodic) scan_disables(itp->body, nullptr);
        for (Fn* t : all_tasks) scan_disables(ref1(t->node, "Stmt"), t);

        // Fixed-point mark tasks needing coroutine lowering.
        std::unordered_map<const Node*, Fn*> task_by_node;
        for (Fn* t : all_tasks) task_by_node[t->node] = t;

        bool changed = true;
        while (changed) {
            changed = false;
            for (Fn* t : all_tasks) {
                if (coro_fns_.contains(t)) continue;
                bool need = false;
                Node* tbody = ref1(t->node, "Stmt");
                walk_coro_ast(tbody, [&](Node* s) {
                    if (need) return;
                    switch (s->object_type()) {
                        case OT::DelayControl:
                        case OT::EventControl:
                        case OT::WaitStmt:
                        case OT::WaitFork:
                        case OT::DisableFork:
                            need = true;
                            break;
                        case OT::SysTaskCall:
                            if (s->name() == "vfe.event.nbtrigger_ev" || s->name() == "vfe.event.wait_order")
                                need = true;
                            break;
                        case OT::IfStmt:
                        case OT::IfElse:
                            if (Node* wc = ref1(s, "VpiCondition"); wc && wc->object_type() == OT::SysFuncCall &&
                                wc->name() == "vfe.event.wait_order")
                                need = true;
                            break;
                        case OT::ForkStmt:
                        case OT::NamedFork:
                            if (!is_synchronous_fork(s) || stmt_has_any_timing_or_fork(s)) need = true;
                            break;
                        case OT::Disable: {
                            Node* ref = ref1(s, "VpiExpr");
                            Node* tgt = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                            // Any cross-task/cross-process disable or non-trivial block disable marks task coro.
                            if (tgt && tgt != t->node && !non_coro_blocks_.contains(tgt)) {
                                if (tgt->object_type() == OT::Task ||
                                    (tgt->object_type() == OT::NamedFork && !is_synchronous_fork(tgt)) ||
                                    !stmt_contains_node(tbody, tgt) || stmt_has_any_timing_or_fork(tbody))
                                    need = true;
                            }
                            break;
                        }
                        case OT::TaskCall:
                        case OT::MethodTaskCall:
                            if (Fn* callee = resolve_coro_call(s, t->owner_cls)) {
                                if (coro_fns_.contains(callee) ||
                                    (callee->owner_cls && callee->owner_cls->is_process &&
                                     callee->node->name() == "suspend"))
                                    need = true;
                            }
                            break;
                        default:
                            break;
                    }
                });
                // Check if task itself is disabled asynchronously/cross-process (outside plain self-disable in sync code)
                if (!need && disabled_targets_.contains(t->node)) {
                    // Check if any Disable referencing this task lies outside this task or in timed/forked context
                    auto has_ext_disable = [&](Node* root, const Fn* fowner) {
                        bool ext = false;
                        walk_coro_ast(root, [&](Node* s) {
                            if (ext || s->object_type() != OT::Disable) return;
                            Node* ref = ref1(s, "VpiExpr");
                            Node* tgt = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                            if (tgt == t->node && (fowner != t || stmt_has_any_timing_or_fork(root))) ext = true;
                        });
                        return ext;
                    };
                    for (const auto& itp : items_)
                        if ((itp->k == IK::Initial || itp->k == IK::Periodic) && has_ext_disable(itp->body, nullptr)) need = true;
                    for (Fn* ot : all_tasks)
                        if (has_ext_disable(ref1(ot->node, "Stmt"), ot)) need = true;
                }
                if (need) {
                    coro_fns_.insert(t);
                    changed = true;
                }
            }
            // Propagate coroutine signature across class inheritance / virtual overrides.
            for (const auto& cp : classes_) {
                for (Fn* m : cp->methods) {
                    if (!m->is_task) continue;
                    for (Cls* b = cp->base; b; b = b->base) {
                        if (Fn* bm = b->find_method(m->node->name()); bm && bm->is_task) {
                            if (coro_fns_.contains(m) && !coro_fns_.contains(bm)) { coro_fns_.insert(bm); changed = true; }
                            if (coro_fns_.contains(bm) && !coro_fns_.contains(m)) { coro_fns_.insert(m); changed = true; }
                        }
                    }
                    for (Cls* iface : cp->interfaces) {
                        if (Fn* im = iface->find_method(m->node->name()); im && im->is_task) {
                            if (coro_fns_.contains(m) && !coro_fns_.contains(im)) { coro_fns_.insert(im); changed = true; }
                            if (coro_fns_.contains(im) && !coro_fns_.contains(m)) { coro_fns_.insert(m); changed = true; }
                        }
                    }
                }
            }
        }

        // Check activation triggers: activate coroutine backend when non-trivial fork/disable/timed/event/IPC constructs exist.
        bool trigger = has_named_events_ || has_ipc_;
        auto expr_uses_proc_ctrl = [&](Node* root_e) -> bool {
            if (!process_type_ || !root_e) return false;
            bool hit = false;
            auto walk_e = [&](auto&& self_e, Node* e) -> void {
                if (!e || hit) return;
                if (e->object_type() == OT::MethodFuncCall && e->name() == "status") {
                    if (Cls* pc = infer_cls(ref1(e, "Prefix")); pc && pc->is_process) {
                        hit = true;
                        return;
                    }
                }
                static const char* const sf[] = {"Lhs", "Rhs", "Prefix", "VpiIndex", "VpiCondition", "Left_expr", "Right_expr"};
                for (const char* f : sf) if (Node* ch = ref1(e, f)) self_e(self_e, ch);
                static const char* const lf[] = {"Operands", "Tf_call_args", "Indexs", "Exprs"};
                for (const char* f : lf) for (Node* ch : lst(e, f)) self_e(self_e, ch);
            };
            walk_e(walk_e, root_e);
            return hit;
        };
        auto is_simple_osc = [](Node* b) -> bool {
            if (!b || b->object_type() != OT::DelayControl) return false;
            Node* st = ref1(b, "Stmt");
            if (!st || st->object_type() != OT::Assignment || !st->get_field_bool("VpiBlocking")) return false;
            Node* lhs = ref1(st, "Lhs");
            Node* rhs = ref1(st, "Rhs");
            if (!lhs || lhs->object_type() != OT::RefObj || !rhs || rhs->object_type() != OT::Operation) return false;
            const auto op = rhs->get_field_int("VpiOpType");
            auto args = lst(rhs, "Operands");
            return (op == V::VpiBitNegOp || op == V::VpiNotOp) && args.size() == 1 && args[0] && args[0]->object_type() == OT::RefObj;
        };
        auto check_trigger = [&](Node* root, Fn* cur_f) {
            Node* saved_sc = cur_scope_;
            Cls* saved_cls = cur_cls_;
            if (cur_f) cur_cls_ = cur_f->owner_cls;
            walk_coro_ast(root, [&](Node* s) {
                if (trigger) return;
                cur_scope_ = s;
                switch (s->object_type()) {
                    case OT::WaitFork:
                    case OT::DisableFork:
                    case OT::EventStmt:
                        trigger = true;
                        break;
                    case OT::SysTaskCall:
                        if (s->name().rfind("vfe.event.", 0) == 0 ||
                            (process_type_ && expr_uses_proc_ctrl(s)))
                            trigger = true;
                        break;
                    case OT::ForkStmt:
                    case OT::NamedFork:
                        if (!is_synchronous_fork(s) || stmt_has_any_timing_or_fork(s))
                            trigger = true;
                        break;
                    case OT::Disable: {
                        Node* ref = ref1(s, "VpiExpr");
                        Node* tgt = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                        if (tgt) {
                            if (non_coro_blocks_.contains(tgt) ||
                                (tgt->object_type() == OT::NamedFork && !is_synchronous_fork(tgt)) ||
                                (!cur_f && !stmt_contains_node(root, tgt)) ||
                                (cur_f && tgt != cur_f->node && !stmt_contains_node(root, tgt)) ||
                                stmt_has_any_timing_or_fork(root))
                                trigger = true;
                        }
                        break;
                    }
                    case OT::IfStmt:
                    case OT::IfElse:
                        if (Node* wc = ref1(s, "VpiCondition")) {
                            if ((wc->object_type() == OT::SysFuncCall && wc->name() == "vfe.event.wait_order") ||
                                expr_uses_proc_ctrl(wc))
                                trigger = true;
                        }
                        break;
                    case OT::Assignment:
                        if (expr_uses_proc_ctrl(ref1(s, "Rhs"))) trigger = true;
                        break;
                    case OT::CaseStmt:
                    case OT::WhileStmt:
                    case OT::DoWhile:
                    case OT::ReturnStmt:
                    case OT::ImmediateAssert:
                    case OT::ImmediateAssume:
                    case OT::ImmediateCover:
                        if (expr_uses_proc_ctrl(ref1(s, "VpiCondition"))) trigger = true;
                        break;
                    case OT::TaskCall:
                    case OT::MethodTaskCall:
                        if (Fn* callee = resolve_coro_call(s, cur_f ? cur_f->owner_cls : nullptr)) {
                            if (coro_fns_.contains(callee) ||
                                (callee->owner_cls && callee->owner_cls->is_process &&
                                 (callee->node->name() == "kill" || callee->node->name() == "suspend" ||
                                  callee->node->name() == "resume" || callee->node->name() == "await")))
                                trigger = true;
                        }
                        break;
                    default:
                        break;
                }
            });
            cur_scope_ = saved_sc;
            cur_cls_ = saved_cls;
        };
        for (const auto& itp : items_) {
            if (itp->k == IK::Initial) check_trigger(itp->body, nullptr);
            else if (itp->k == IK::Periodic) {
                if (!is_simple_osc(itp->body)) trigger = true;
                else check_trigger(itp->body, nullptr);
            }
        }
        for (Fn* t : all_tasks) {
            if (t->owner_cls && (t->owner_cls->is_process || t->owner_cls->is_semaphore || t->owner_cls->is_mailbox))
                continue;
            if (coro_fns_.contains(t)) { trigger = true; break; }
            check_trigger(ref1(t->node, "Stmt"), t);
        }
        // Also check non-trivial loops with timing inside Initial (e.g. for/while/repeat/forever/if containing @ or # when non-linear)
        if (!trigger) {
            for (const auto& itp : items_) {
                if (itp->k != IK::Initial) continue;
                walk_coro_ast(itp->body, [&](Node* s) {
                    if (trigger) return;
                    if (s->object_type() == OT::WaitStmt) { trigger = true; return; }
                    if (s->object_type() == OT::ForStmt || s->object_type() == OT::WhileStmt ||
                        s->object_type() == OT::DoWhile || s->object_type() == OT::IfStmt ||
                        s->object_type() == OT::IfElse || s->object_type() == OT::CaseStmt ||
                        s->object_type() == OT::Repeat || s->object_type() == OT::ForeverStmt) {
                        bool has_t = false;
                        walk_coro_ast(s, [&](Node* k) {
                            if (k->object_type() == OT::DelayControl || k->object_type() == OT::EventControl ||
                                k->object_type() == OT::WaitStmt) has_t = true;
                        });
                        if (has_t) {
                            // Keep straight-line repeat(const) @(edge); on existing fast path unless fork/disable present
                            if (s->object_type() == OT::Repeat && ref1(s, "VpiStmt") &&
                                ref1(s, "VpiStmt")->object_type() == OT::EventControl) return;
                            trigger = true;
                        }
                    } else if (s->object_type() == OT::EventControl) {
                        Node* c = ref1(s, "VpiCondition");
                        if (c && (is_event_expr(c) ||
                                  (c->object_type() == OT::Operation &&
                                   (c->get_field_int("VpiOpType") == V::VpiIffOp ||
                                    c->get_field_int("VpiOpType") == V::VpiEventOrOp)))) {
                            trigger = true;
                        }
                    }
                });
            }
        }

        if (!trigger) {
            coro_fns_.clear();
            disabled_targets_.clear();
            return;
        }
        use_coro_ = true;

        // Recompute disabled_targets_ cleanly in deterministic encounter order: include every NamedBegin,
        // NamedFork, or Task actually referenced by OT::Disable inside coroutine trees.
        disabled_targets_.clear();
        auto collect_disabled = [&](Node* root) {
            walk_coro_ast(root, [&](Node* s) {
                if (s->object_type() != OT::Disable) return;
                Node* ref = ref1(s, "VpiExpr");
                Node* tgt = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                if (!tgt || non_coro_blocks_.contains(tgt)) return;
                if (tgt->object_type() == OT::NamedBegin || tgt->object_type() == OT::NamedFork ||
                    tgt->object_type() == OT::Task) {
                    if (disabled_targets_.insert(tgt).second) {
                        int id = static_cast<int>(coro_dq_ids_.size());
                        coro_dq_ids_[tgt] = id;
                    }
                }
            });
        };
        for (const auto& itp : items_)
            if (itp->k == IK::Initial || itp->k == IK::Periodic) collect_disabled(itp->body);
        for (Fn* t : all_tasks) collect_disabled(ref1(t->node, "Stmt"));

        // Capture analysis & VDynScope creation across Initial/Periodic/coro Tasks.
        std::unordered_set<const Sig*> captured_sigs;
        std::unordered_set<const Arr*> captured_arrs;
        std::unordered_set<const Sig*> declared_in_nested_coro_block;
        std::unordered_map<const Node*, Node*> node_decl_scope; // var node -> owning scope node
        std::unordered_map<Node*, std::vector<Node*>> scope_vars; // scope node -> vars belonging to it

        auto analyze_tree = [&](Node* root_scope, Node* body, Fn* owner_fn) {
            struct Frame { Node* scope; bool is_boundary; };
            std::vector<Frame> stack;

            auto record_var = [&](Node* sc, Node* v) {
                if (!v || node_decl_scope.count(v)) return;
                if (auto it = sig_by_node_.find(v); it != sig_by_node_.end()) {
                    Sig* s = it->second;
                    if (s->top_port) return;
                    bool is_dyn = (sc == root_scope && owner_fn)
                        ? s->local
                        : (s->local || s->blk_init || v->get_field_bool("VpiAutomatic"));
                    if (!is_dyn) return;
                    node_decl_scope[v] = sc;
                    scope_vars[sc].push_back(v);
                    if (!(sc == root_scope && owner_fn)) declared_in_nested_coro_block.insert(s);
                } else if (auto ait = arr_by_node_.find(v); ait != arr_by_node_.end()) {
                    Arr* a = ait->second;
                    if (a->function_local || a->block_array) {
                        node_decl_scope[v] = sc;
                        scope_vars[sc].push_back(v);
                    }
                }
            };

            if (owner_fn) {
                for (Sig* p : owner_fn->params) if (p->node) record_var(owner_fn->node, p->node);
                for (Node* v : lst(owner_fn->node, "Variables")) record_var(owner_fn->node, v);
                for (Node* ev : lst(owner_fn->node, "Named_events")) record_var(owner_fn->node, ev);
                stack.push_back({owner_fn->node, false});
            }

            auto scan_expr_refs = [&](auto&& self_e, Node* e) -> void {
                if (!e) return;
                if (e->object_type() == OT::RefObj) {
                    Node* ag = ref1(e, "Actual_group");
                    if (ag) {
                        if (auto dit = node_decl_scope.find(ag); dit != node_decl_scope.end()) {
                            Node* decl_sc = dit->second;
                            // Check if any boundary frame lies strictly inside decl_sc on stack
                            bool seen_decl = false;
                            bool crossed = false;
                            for (const Frame& fr : stack) {
                                if (fr.scope == decl_sc) { seen_decl = true; continue; }
                                if (seen_decl && fr.is_boundary) { crossed = true; break; }
                            }
                            if (crossed) {
                                if (auto sit = sig_by_node_.find(ag); sit != sig_by_node_.end())
                                    captured_sigs.insert(sit->second);
                                else if (auto ait = arr_by_node_.find(ag); ait != arr_by_node_.end())
                                    captured_arrs.insert(ait->second);
                            }
                        }
                    }
                }
                // Walk child refs on expression AST generically
                static const char* const single_fields[] = {
                    "Lhs", "Rhs", "Prefix", "VpiIndex", "VpiCondition", "VpiLeftRange", "VpiRightRange",
                    "Left_expr", "Right_expr", "With", "Delay"
                };
                for (const char* f : single_fields)
                    if (Node* ch = ref1(e, f)) self_e(self_e, ch);
                static const char* const list_fields[] = {
                    "Operands", "Path_elems", "Bit_selects", "Part_selects", "Tf_call_args", "Indexs", "Exprs"
                };
                for (const char* lf : list_fields)
                    for (Node* ch : lst(e, lf)) self_e(self_e, ch);
            };

            auto walk_stmt = [&](auto&& self_s, Node* s) -> void {
                if (!s) return;
                const auto ot = s->object_type();
                const bool is_scope = (ot == OT::Begin || ot == OT::NamedBegin ||
                                       ot == OT::ForkStmt || ot == OT::NamedFork || ot == OT::ForStmt);
                const bool is_disabled_nb = (ot == OT::NamedBegin && disabled_targets_.contains(s));
                if (is_scope) {
                    if (is_disabled_nb) stack.push_back({s, true});
                    for (Node* v : lst(s, "Variables")) {
                        record_var(s, v);
                        // Also scan initializer expressions inside current scope before crossing into boundaries
                        if (auto it = sig_by_node_.find(v); it != sig_by_node_.end() && it->second->init)
                            scan_expr_refs(scan_expr_refs, it->second->init);
                        else if (auto ait = arr_by_node_.find(v); ait != arr_by_node_.end() && ait->second->init)
                            scan_expr_refs(scan_expr_refs, ait->second->init);
                    }
                    for (Node* ev : lst(s, "Named_events")) {
                        record_var(s, ev);
                        if (auto it = sig_by_node_.find(ev); it != sig_by_node_.end() && it->second->init)
                            scan_expr_refs(scan_expr_refs, it->second->init);
                    }
                    if (!is_disabled_nb) stack.push_back({s, false});
                }
                switch (ot) {
                    case OT::Begin:
                    case OT::NamedBegin:
                        for (Node* c : lst(s, "Stmts")) self_s(self_s, c);
                        break;
                    case OT::ForkStmt:
                    case OT::NamedFork:
                        stack.push_back({nullptr, true});
                        for (Node* c : lst(s, "Stmts")) self_s(self_s, c);
                        stack.pop_back();
                        break;
                    case OT::IfStmt:
                    case OT::IfElse:
                        scan_expr_refs(scan_expr_refs, ref1(s, "VpiCondition"));
                        self_s(self_s, ref1(s, "VpiStmt"));
                        self_s(self_s, ref1(s, "VpiElseStmt"));
                        break;
                    case OT::CaseStmt:
                        scan_expr_refs(scan_expr_refs, ref1(s, "VpiCondition"));
                        for (Node* ci : lst(s, "Case_items")) {
                            for (Node* e : lst(ci, "VpiExprs")) scan_expr_refs(scan_expr_refs, e);
                            self_s(self_s, ref1(ci, "Stmt"));
                        }
                        break;
                    case OT::ForStmt:
                        for (Node* i0 : lst(s, "VpiForInitStmts")) self_s(self_s, i0);
                        scan_expr_refs(scan_expr_refs, ref1(s, "VpiCondition"));
                        for (Node* i1 : lst(s, "VpiForIncStmts")) self_s(self_s, i1);
                        self_s(self_s, ref1(s, "VpiStmt"));
                        break;
                    case OT::WhileStmt:
                    case OT::DoWhile:
                    case OT::Repeat:
                    case OT::WaitStmt:
                        scan_expr_refs(scan_expr_refs, ref1(s, "VpiCondition"));
                        self_s(self_s, ref1(s, "VpiStmt"));
                        break;
                    case OT::ForeverStmt:
                        self_s(self_s, ref1(s, "VpiStmt"));
                        break;
                    case OT::DelayControl:
                        scan_expr_refs(scan_expr_refs, ref1(s, "Delay"));
                        self_s(self_s, ref1(s, "Stmt"));
                        break;
                    case OT::EventControl:
                        scan_expr_refs(scan_expr_refs, ref1(s, "VpiCondition"));
                        self_s(self_s, ref1(s, "Stmt"));
                        break;
                    case OT::Assignment:
                        scan_expr_refs(scan_expr_refs, ref1(s, "Lhs"));
                        scan_expr_refs(scan_expr_refs, ref1(s, "Rhs"));
                        break;
                    case OT::ReturnStmt:
                        scan_expr_refs(scan_expr_refs, ref1(s, "VpiCondition"));
                        break;
                    case OT::ImmediateAssert:
                    case OT::ImmediateAssume:
                    case OT::ImmediateCover:
                        scan_expr_refs(scan_expr_refs, ref1(s, "VpiCondition"));
                        self_s(self_s, ref1(s, "Stmt"));
                        self_s(self_s, ref1(s, "Else_stmt"));
                        break;
                    case OT::EventStmt: {
                        if (Node* ne = ref1(s, "Named_event")) {
                            if (auto dit = node_decl_scope.find(ne); dit != node_decl_scope.end()) {
                                Node* decl_sc = dit->second;
                                bool seen_decl = false, crossed = false;
                                for (const Frame& fr : stack) {
                                    if (fr.scope == decl_sc) { seen_decl = true; continue; }
                                    if (seen_decl && fr.is_boundary) { crossed = true; break; }
                                }
                                if (crossed) {
                                    if (auto sit = sig_by_node_.find(ne); sit != sig_by_node_.end())
                                        captured_sigs.insert(sit->second);
                                }
                            }
                        }
                        break;
                    }
                    case OT::TaskCall:
                    case OT::MethodTaskCall:
                    case OT::FuncCall:
                    case OT::MethodFuncCall:
                    case OT::SysTaskCall:
                    case OT::SysFuncCall:
                        scan_expr_refs(scan_expr_refs, s);
                        break;
                    default:
                        break;
                }
                if (is_scope) stack.pop_back();
            };
            walk_stmt(walk_stmt, body);
        };

        for (const auto& itp : items_) {
            if (itp->k == IK::Initial || itp->k == IK::Periodic)
                analyze_tree(itp->body, itp->body, nullptr);
        }
        for (Fn* t : all_tasks) {
            if (coro_fns_.contains(t))
                analyze_tree(t->node, ref1(t->node, "Stmt"), t);
        }

        // Materialize CoroDynScope for scopes owning captured variables/arrays.
        auto get_or_make_scope = [&](Node* sc) -> CoroDynScope* {
            auto it = coro_dyn_scopes_.find(sc);
            if (it != coro_dyn_scopes_.end()) return it->second.get();
            auto ds = std::make_unique<CoroDynScope>();
            ds->id = static_cast<int>(coro_dyn_scope_order_.size());
            ds->owner = sc;
            ds->struct_name = "_VScope" + std::to_string(ds->id);
            ds->var_name = "_vs" + std::to_string(ds->id);
            CoroDynScope* p = ds.get();
            coro_dyn_scope_order_.push_back(p);
            coro_dyn_scopes_[sc] = std::move(ds);
            return p;
        };

        for (auto& [sc, vars] : scope_vars) {
            for (Node* v : vars) {
                if (auto it = sig_by_node_.find(v); it != sig_by_node_.end()) {
                    Sig* s = it->second;
                    if (captured_sigs.contains(s)) {
                        CoroDynScope* ds = get_or_make_scope(sc);
                        std::string fname = "f_" + std::to_string(s->id) + "_" + sanitize(s->sv_name.empty() ? v->name() : s->sv_name);
                        ds->sigs.push_back(s);
                        ds->sig_fields[s] = fname;
                        s->local = true;
                        s->blk_init = false;
                        s->cpp = ds->var_name + "->" + fname;
                    } else if (declared_in_nested_coro_block.contains(s)) {
                        s->local = true;
                        s->blk_init = false;
                        coro_promoted_locals_.insert(s);
                    }
                } else if (auto ait = arr_by_node_.find(v); ait != arr_by_node_.end()) {
                    Arr* a = ait->second;
                    if (captured_arrs.contains(a)) {
                        CoroDynScope* ds = get_or_make_scope(sc);
                        std::string fname = "a_" + std::to_string(a->id) + "_" + sanitize(a->sv_name.empty() ? v->name() : a->sv_name);
                        ds->arrs.push_back(a);
                        ds->arr_fields[a] = fname;
                        a->function_local = true;
                        a->block_array = false;
                        a->cpp = ds->var_name + "->" + fname;
                    }
                }
            }
        }
    }

    int add_coro_trig(Node* cond, Node* scope) {
        if (!cond) {
            unsupported(top_node_, "empty event control in coroutine");
            return -1;
        }
        std::vector<std::pair<bool, Node*>> edges;
        bool level = false, iff_conflict = false;
        Node* iff = nullptr;
        collect_edges(cond, edges, level, &iff, &iff_conflict);
        if (iff_conflict) {
            unsupported(cond, "conflicting iff guards in coroutine event control");
            return -1;
        }

        std::vector<Node*> level_nodes;
        if (level) {
            auto split_level = [&](auto&& self_l, Node* n) -> void {
                if (!n) return;
                if (n->object_type() == OT::Operation) {
                    int64_t t = n->get_field_int("VpiOpType");
                    auto ops = lst(n, "Operands");
                    if (t == V::VpiEventOrOp) {
                        for (Node* op : ops) self_l(self_l, op);
                        return;
                    }
                    if (t == V::VpiIffOp && !ops.empty()) {
                        self_l(self_l, ops[0]);
                        return;
                    }
                    if (t == V::VpiPosedgeOp || t == V::VpiNegedgeOp) return;
                }
                level_nodes.push_back(n);
            };
            split_level(split_level, cond);
        }

        // Render edge/level expressions in Vt scope (cur_cls_ = nullptr) so _coro_check_triggers compiles in Vt.
        Cls* save_cls = cur_cls_;
        RW* save_rw = cur_rw_;
        Node* save_scope = cur_scope_;
        cur_cls_ = nullptr;
        cur_rw_ = nullptr;
        cur_scope_ = scope;

        std::string key;
        std::vector<std::string> edge_exprs;
        for (auto& [pos, en] : edges) {
            if (!en) {
                unsupported(cond, "event edge expression in coroutine");
                cur_cls_ = save_cls; cur_rw_ = save_rw; cur_scope_ = save_scope;
                return -1;
            }
            SW esw = self(en);
            std::string expr = "(static_cast<uint64_t>(" + gen(en, std::max<uint32_t>(esw.w, 1), false) + ") & 1ULL)";
            key += (pos ? "P:" : "N:") + expr + ";";
            edge_exprs.push_back(std::move(expr));
        }
        std::vector<std::string> lvl_exprs;
        std::vector<std::string> lvl_types;
        for (Node* ln : level_nodes) {
            if (is_event_expr(ln)) {
                std::string expr = "(" + gen_event_expr(ln) + ").gen()";
                key += "L:uint64_t:" + expr + ";";
                lvl_types.push_back("uint64_t");
                lvl_exprs.push_back(std::move(expr));
                continue;
            }
            SW lsw = self(ln);
            bool is_s = is_str_expr(ln);
            std::string lt = is_s ? "std::string" : stype(lsw.w);
            std::string expr = is_s ? gen_str_expr(ln) : gen(ln, lsw.w, lsw.s);
            key += "L:" + lt + ":" + expr + ";";
            lvl_types.push_back(std::move(lt));
            lvl_exprs.push_back(std::move(expr));
        }
        std::string iff_expr;
        if (iff) {
            SW isw = self(iff);
            iff_expr = nz(gen(iff, std::max<uint32_t>(isw.w, 1), false), std::max<uint32_t>(isw.w, 1));
            key += "I:" + iff_expr + ";";
        }
        // Validate that no expression captured local/dynscope names unreachable on Vt
        if (key.find("_vs") != std::string::npos || key.find("f_") == 0) {
            // Note: check actual _vs prefix: _vs<digit>-> is not valid in Vt::_coro_check_triggers
        }

        cur_cls_ = save_cls;
        cur_rw_ = save_rw;
        cur_scope_ = save_scope;

        if (auto it = coro_trig_map_.find(key); it != coro_trig_map_.end())
            return it->second;

        CoroTrig tr;
        tr.id = static_cast<int>(coro_trigs_.size());
        tr.cond = cond;
        tr.scope = scope;
        tr.edges = std::move(edges);
        tr.level_nodes = std::move(level_nodes);
        tr.level_types = std::move(lvl_types);
        tr.iff = iff;
        tr.key = key;

        const std::string I = std::to_string(tr.id);
        tr.decl_code = "  vsim_rt::VTriggerSched _ctrig_" + I + ";\n";
        for (size_t i = 0; i < edge_exprs.size(); ++i) {
            const std::string pv = "_cprev_" + I + "_e" + std::to_string(i);
            tr.decl_code += "  uint8_t " + pv + " = 0;\n";
            tr.sample_init_code += "    " + pv + " = static_cast<uint8_t>(" + edge_exprs[i] + ");\n";
        }
        for (size_t i = 0; i < lvl_exprs.size(); ++i) {
            const std::string pv = "_cprev_" + I + "_l" + std::to_string(i);
            tr.decl_code += "  " + tr.level_types[i] + " " + pv + "{};\n";
            tr.sample_init_code += "    " + pv + " = " + lvl_exprs[i] + ";\n";
        }

        tr.check_code += "    {\n      bool _hit = false;\n";
        for (size_t i = 0; i < edge_exprs.size(); ++i) {
            const std::string pv = "_cprev_" + I + "_e" + std::to_string(i);
            const std::string cv = "_cur_e" + std::to_string(i);
            tr.check_code += "      const uint8_t " + cv + " = static_cast<uint8_t>(" + edge_exprs[i] + ");\n";
            tr.check_code += "      if (" + std::string(tr.edges[i].first ? ("!" + pv + " && " + cv) : (pv + " && !" + cv)) + ") _hit = true;\n";
            tr.check_code += "      " + pv + " = " + cv + ";\n";
        }
        for (size_t i = 0; i < lvl_exprs.size(); ++i) {
            const std::string pv = "_cprev_" + I + "_l" + std::to_string(i);
            const std::string cv = "_cur_l" + std::to_string(i);
            tr.check_code += "      const auto " + cv + " = " + lvl_exprs[i] + ";\n";
            tr.check_code += "      if (!(" + cv + " == " + pv + ")) _hit = true;\n";
            tr.check_code += "      " + pv + " = " + cv + ";\n";
        }
        if (!iff_expr.empty()) tr.check_code += "      if (_hit && (" + iff_expr + ")) _ctrig_" + I + ".fire();\n    }\n";
        else tr.check_code += "      if (_hit) _ctrig_" + I + ".fire();\n    }\n";

        int tid = tr.id;
        coro_trig_map_[key] = tid;
        coro_trigs_.push_back(std::move(tr));
        return tid;
    }

    bool emit_coro_dyn_poll(Node* cond, std::string& o, int in) {
        if (!cond) return false;
        std::vector<std::pair<bool, Node*>> edges;
        bool level = false, iff_conflict = false;
        Node* iff = nullptr;
        collect_edges(cond, edges, level, &iff, &iff_conflict);
        if (iff_conflict) return false;

        std::vector<Node*> level_nodes;
        if (level) {
            auto split_level = [&](auto&& self_l, Node* n) -> void {
                if (!n) return;
                if (n->object_type() == OT::Operation) {
                    int64_t t = n->get_field_int("VpiOpType");
                    auto ops = lst(n, "Operands");
                    if (t == V::VpiEventOrOp) { for (Node* op : ops) self_l(self_l, op); return; }
                    if (t == V::VpiIffOp && !ops.empty()) { self_l(self_l, ops[0]); return; }
                    if (t == V::VpiPosedgeOp || t == V::VpiNegedgeOp) return;
                }
                level_nodes.push_back(n);
            };
            split_level(split_level, cond);
        }

        std::vector<std::string> edge_exprs, lvl_exprs, lvl_types;
        for (auto& [pos, en] : edges) {
            (void)pos;
            if (!en) return false;
            SW esw = self(en);
            edge_exprs.push_back("(static_cast<uint64_t>(" + gen(en, std::max<uint32_t>(esw.w, 1), false) + ") & 1ULL)");
        }
        for (Node* ln : level_nodes) {
            if (is_event_expr(ln)) {
                lvl_types.push_back("uint64_t");
                lvl_exprs.push_back("(" + gen_event_expr(ln) + ").gen()");
                continue;
            }
            SW lsw = self(ln);
            bool is_s = is_str_expr(ln);
            lvl_types.push_back(is_s ? "std::string" : stype(lsw.w));
            lvl_exprs.push_back(is_s ? gen_str_expr(ln) : gen(ln, lsw.w, lsw.s));
        }
        std::string iff_expr;
        if (iff) {
            SW isw = self(iff);
            iff_expr = nz(gen(iff, std::max<uint32_t>(isw.w, 1), false), std::max<uint32_t>(isw.w, 1));
        }

        std::vector<CoroDynScope*> used_ds;
        auto scan_ds = [&](const std::string& expr) {
            for (CoroDynScope* ds : active_dyn_scopes_) {
                if (expr.find(ds->var_name + "->") != std::string::npos &&
                    std::find(used_ds.begin(), used_ds.end(), ds) == used_ds.end())
                    used_ds.push_back(ds);
            }
        };
        for (const auto& e : edge_exprs) scan_ds(e);
        for (const auto& e : lvl_exprs) scan_ds(e);
        if (!iff_expr.empty()) scan_ds(iff_expr);

        std::vector<std::string> extra_caps;
        auto collect_local_ev = [&](auto&& self_c, Node* n) -> void {
            if (!n) return;
            if (n->object_type() == OT::RefObj) {
                Ref r = resolve_ref(n);
                if (r.sig && r.sig->local && r.sig->vkind == 5) {
                    bool in_ds = false;
                    for (CoroDynScope* ds : used_ds) {
                        if (ds->sig_fields.contains(r.sig)) { in_ds = true; break; }
                    }
                    if (!in_ds && std::find(extra_caps.begin(), extra_caps.end(), r.sig->cpp) == extra_caps.end())
                        extra_caps.push_back(r.sig->cpp);
                }
            }
            for (Node* ch : lst(n, "Operands")) self_c(self_c, ch);
        };
        collect_local_ev(collect_local_ev, cond);

        if (!cur_cls_ && used_ds.empty() && extra_caps.empty()) return false;

        const std::string I = ind_s(in);
        const std::string top = cur_cls_ ? "_g_top->" : "";
        o += I + "{\n";
        o += I + "  " + top + "_coro_check_triggers();\n";
        o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
        for (size_t i = 0; i < edge_exprs.size(); ++i)
            o += I + "  const uint8_t _dpe" + std::to_string(i) + " = static_cast<uint8_t>(" + edge_exprs[i] + ");\n";
        for (size_t i = 0; i < lvl_exprs.size(); ++i)
            o += I + "  " + lvl_types[i] + " _dpl" + std::to_string(i) + " = " + lvl_exprs[i] + ";\n";
        std::string cap = cur_cls_ ? "this, _wp = this->weak_from_this()" : "this";
        auto add_cap = [&](const std::string& item) {
            if (!cap.empty()) cap += ", ";
            cap += item;
        };
        for (CoroDynScope* ds : used_ds) add_cap(ds->var_name);
        for (const auto& ec_var : extra_caps) add_cap(ec_var);
        for (size_t i = 0; i < edge_exprs.size(); ++i) add_cap("_dpe" + std::to_string(i) + " = _dpe" + std::to_string(i));
        for (size_t i = 0; i < lvl_exprs.size(); ++i) add_cap("_dpl" + std::to_string(i) + " = std::move(_dpl" + std::to_string(i) + ")");
        o += I + "  auto _dpoll = [" + cap + "]() mutable -> bool {\n";
        if (cur_cls_) o += I + "    auto _self = _wp.lock(); if (!_self) return false;\n";
        o += I + "    bool _hit = false;\n";
        for (size_t i = 0; i < edge_exprs.size(); ++i) {
            const std::string si = std::to_string(i);
            o += I + "    const uint8_t _dce" + si + " = static_cast<uint8_t>(" + edge_exprs[i] + ");\n";
            o += I + "    if (" + (edges[i].first ? ("!_dpe" + si + " && _dce" + si) : ("_dpe" + si + " && !_dce" + si)) + ") _hit = true;\n";
            o += I + "    _dpe" + si + " = _dce" + si + ";\n";
        }
        for (size_t i = 0; i < lvl_exprs.size(); ++i) {
            const std::string si = std::to_string(i);
            o += I + "    const auto _dcl" + si + " = " + lvl_exprs[i] + ";\n";
            o += I + "    if (!(_dcl" + si + " == _dpl" + si + ")) _hit = true;\n";
            o += I + "    _dpl" + si + " = _dcl" + si + ";\n";
        }
        o += I + "    return _hit" + (iff_expr.empty() ? std::string() : " && (" + iff_expr + ")") + ";\n";
        o += I + "  };\n";
        o += I + "  co_await " + top + "_coro_sched.await_dyn_trigger(_proc, std::move(_dpoll));\n";
        o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
        o += I + "}\n";
        return true;
    }

    bool emit_coro_dyn_trig(Node* ec, std::string& o, int in) {
        Node* cond = ref1(ec, "VpiCondition");
        if (!emit_coro_dyn_poll(cond, o, in)) return false;
        gen_coro_stmt(ref1(ec, "Stmt"), o, in);
        return true;
    }

    void emit_coro_sig_init(Sig* l, Node* scope, std::string& o, const std::string& pad, bool declare_local) {
        if (!l) return;
        const std::string lcpp = (cur_cls_ && !l->local) ? ("_g_top->" + l->cpp) : l->cpp;
        if (declare_local) {
            if (l->vkind == 3 || l->vkind == 2 || l->vkind == 5) o += pad + sig_cpp_type(l, false) + " " + lcpp + ";\n";
            else o += pad + sig_cpp_type(l, false) + " " + lcpp + "{};\n";
        }
        Node* saved_scope = cur_scope_;
        cur_scope_ = scope;
        if (l->vkind == 5) {
            if (has_attr(l->node, "vfe.event.init_null.1")) {
                o += pad + lcpp + " = vsim_rt::VEvent::null_event();\n";
            } else if (l->init) {
                o += pad + lcpp + " = " + gen_event_expr(l->init) + ";\n";
            } else if (!declare_local) {
                o += pad + lcpp + " = vsim_rt::VEvent{};\n";
            }
        } else if (!l->init) {
            if (!declare_local) o += pad + lcpp + " = {};\n";
        } else if (l->vkind == 3 && l->cls) {
            o += pad + lcpp + " = " + gen_cls_expr(l->init, l->cls) + ";\n";
        } else if (l->vkind == 2) {
            o += pad + lcpp + " = " + gen_str_expr(l->init) + ";\n";
        } else if (l->vkind == 1) {
            o += pad + lcpp + " = static_cast<" + sig_cpp_type(l, false) + ">(" +
                 real_store_expr(l->is_shortreal, gen_real(l->init)) + ");\n";
        } else {
            SW sw = self(l->init);
            uint32_t W = std::max(l->w, sw.w);
            std::string val = gen(l->init, W, sw.s);
            if (W > l->w) val = fit(val, W, false, l->w);
            o += pad + lcpp + " = " + (l->w > 64 ? val : "static_cast<" + sig_cpp_type(l, false) + ">(" + val + ")") + ";\n";
        }
        cur_scope_ = saved_scope;
    }

    void emit_coro_arr_init(Arr* map, Node* scope, std::string& o, const std::string& pad, bool declare_local) {
        if (!map) return;
        const std::string target = map->cpp;
        if (declare_local) o += pad + local_storage(map) + " " + target + "{};\n";
        if (map->akind == 0 && map->depth > 65536) {
            o += pad + target + ".assign(" + std::to_string(map->depth) + ", " + arr_elem_cpp_type(map) + "{});\n";
        }
        if (!map->init) return;
        Node* saved = cur_scope_;
        cur_scope_ = scope;
        if (!map->axes.empty()) {
            o += pad + target + " = " + sequence_value(map, map->init, 0) + ";\n";
        } else if (map->akind != 3) {
            bool emitted = false;
            if (map->akind == 1 && map->init->object_type() == OT::FuncCall &&
                map->init->name() == "__new_array__") {
                emit_dynamic_allocation(map, map->init, target, o, pad);
                emitted = true;
            } else {
                emitted = emit_array_call(map, map->init, target, o, pad) ||
                          emit_sequence_pattern(map, map->init, target, o, pad) ||
                          emit_text_locator(map, target, map->init, true, o, pad) ||
                          emit_projection(map->init, target, o, pad);
            }
            if (!emitted) unsupported(map->init, "automatic array initializer");
        } else if (!emit_map_value(map, map->init, target, o, pad)) {
            unsupported(map->init, "automatic map requires an assignment pattern");
        }
        cur_scope_ = saved;
    }

    std::string coro_helper_params_sig(bool with_self) const {
        std::string sig;
        if (with_self && cur_cls_) sig += "std::shared_ptr<" + cur_cls_->cpp + "> _self, ";
        sig += "std::shared_ptr<vsim_rt::VProc> _proc";
        for (const CoroDynScope* ds : active_dyn_scopes_)
            sig += ", std::shared_ptr<" + ds->struct_name + "> " + ds->var_name;
        return sig;
    }

    std::string coro_helper_params_args(const std::string& proc_expr, bool with_self) const {
        std::string args;
        if (with_self && cur_cls_)
            args += "std::dynamic_pointer_cast<" + cur_cls_->cpp + ">(this->shared_from_this()), ";
        args += proc_expr;
        for (const CoroDynScope* ds : active_dyn_scopes_)
            args += ", " + ds->var_name;
        return args;
    }

    void append_coro_helper(const std::string& code) {
        if (cur_cls_) coro_cls_helpers_[cur_cls_] += code;
        else coro_helpers_ += code;
    }

    void emit_coro_case(Node* s, std::string& o, int in) {
        const std::string I = ind_s(in);
        const int64_t ct = s->get_field_int("VpiCaseType");
        if (s->get_field_int("VpiRandType") == 2) {
            unsupported(s, "randcase inside coroutine is not supported");
            return;
        }
        const bool is_z = (ct == V::VpiCaseZ);
        const bool is_x = (ct == V::VpiCaseX);
        const bool inside = ct == V::VpiCaseInside;
        if (ct != V::VpiCaseExact && !is_z && !is_x && !inside) {
            unsupported(s, "case statement kind");
            return;
        }
        Node* c = ref1(s, "VpiCondition");
        SW sc = self(c);
        uint32_t W = sc.w;
        bool Sg = sc.s;
        for (Node* ci : lst(s, "Case_items"))
            for (Node* e : lst(ci, "VpiExprs")) {
                auto include = [&](Node* term) {
                    SW se = self(term);
                    W = std::max(W, se.w);
                    Sg = Sg && se.s;
                };
                if (inside && e->object_type() == OT::Range) {
                    Node* l = ref1(e, "Left_expr"), *r = ref1(e, "Right_expr");
                    if (!l || !r) { unsupported(e, "incomplete case inside range"); return; }
                    include(l);
                    include(r);
                } else include(e);
            }
        const std::string cv = tmp();
        o += I + "{\n" + I + "  const auto " + cv + " = " + gen(c, W, Sg) + ";\n";
        bool first = true;
        Node* def = nullptr;
        bool has_def = false;
        for (Node* ci : lst(s, "Case_items")) {
            auto es = lst(ci, "VpiExprs");
            if (es.empty()) {
                def = ref1(ci, "Stmt");
                has_def = true;
                continue;
            }
            std::string cond;
            for (Node* e : es) {
                if (!cond.empty()) cond += " || ";
                bool handled = false;
                if (inside && e->object_type() == OT::Range) {
                    auto bound = [&](bool lower) {
                        std::string x = gen(ref1(e, lower ? "Left_expr" : "Right_expr"), W, Sg);
                        if (W > 64) return cv + (Sg ? ".s" : ".u") + (lower ? "ge(" : "le(") + x + ")";
                        auto cast = [&](const std::string& v) {
                            return Sg ? "vsim_sext(" + v + ", " + std::to_string(W) + ")" : v;
                        };
                        return "(" + cast(cv) + (lower ? " >= " : " <= ") + cast(x) + ")";
                    };
                    cond += "(" + bound(true) + " && " + bound(false) + ")";
                    continue;
                }
                if (inside && W > 64 && e->object_type() == OT::Constant) {
                    const auto k = parse_const(e);
                    if (std::any_of(k.b4.begin(), k.b4.end(), [](auto v) { return v != 0; })) {
                        unsupported(e, "wide case inside wildcard"); return;
                    }
                }
                if ((is_z || is_x || inside) && W <= 64 && e->object_type() == OT::Constant) {
                    ConstVal k = parse_const(e);
                    if (k.ok && !k.fill) {
                        uint64_t a4 = k.a4.empty() ? 0 : k.a4[0];
                        uint64_t b4 = k.b4.empty() ? 0 : k.b4[0];
                        uint64_t dc = (is_x || inside) ? b4 : (b4 & ~a4);
                        if (inside && !dc) {
                            cond += "(" + cv + " == " + gen(e, W, Sg) + ")";
                            continue;
                        }
                        uint64_t care = (~dc) & maskv(W);
                        cond += "((" + cv + " & " + lit(care) + ") == " + lit(a4 & care) + ")";
                        handled = true;
                    }
                }
                if (!handled) cond += "(" + cv + " == " + gen(e, W, Sg) + ")";
            }
            o += I + "  " + (first ? "" : "else ") + "if (" + cond + ") {\n";
            gen_coro_stmt(ref1(ci, "Stmt"), o, in + 2);
            o += I + "  }\n";
            first = false;
        }
        if (has_def) {
            o += I + (first ? "  {\n" : "  else {\n");
            gen_coro_stmt(def, o, in + 2);
            o += I + "  }\n";
        }
        o += I + "}\n";
    }

    void emit_coro_block_scope_inits(Node* s, std::string& o, const std::string& pad, CoroDynScope*& pushed_ds) {
        Node* saved_sc = cur_scope_;
        cur_scope_ = s;
        if (auto it = coro_dyn_scopes_.find(s); it != coro_dyn_scopes_.end()) {
            CoroDynScope* ds = it->second.get();
            o += pad + "auto " + ds->var_name + " = std::make_shared<" + ds->struct_name + ">();\n";
            active_dyn_scopes_.push_back(ds);
            pushed_ds = ds;
        }
        auto init_sig = [&](Node* bv) {
            auto bit = sig_by_node_.find(bv);
            if (bit == sig_by_node_.end()) return;
            Sig* l = bit->second;
            if (pushed_ds && pushed_ds->sig_fields.contains(l)) {
                emit_coro_sig_init(l, s, o, pad, false);
            } else if (coro_promoted_locals_.contains(l)) {
                emit_coro_sig_init(l, s, o, pad, true);
            } else if (l->blk_init) {
                emit_coro_sig_init(l, s, o, pad, false);
            }
        };
        for (Node* bv : lst(s, "Variables")) {
            if (auto ait = arr_by_node_.find(bv); ait != arr_by_node_.end()) {
                Arr* map = ait->second;
                if (pushed_ds && pushed_ds->arr_fields.contains(map)) {
                    emit_coro_arr_init(map, s, o, pad, false);
                } else if (map->block_array) {
                    emit_coro_arr_init(map, s, o, pad, true);
                }
                continue;
            }
            init_sig(bv);
        }
        for (Node* ev : lst(s, "Named_events")) init_sig(ev);
        cur_scope_ = saved_sc;
    }

    void gen_coro_stmt(Node* s, std::string& o, int in) {
        if (!s) return;
        const std::string I = ind_s(in);
        const std::string top = cur_cls_ ? "_g_top->" : "";
        switch (s->object_type()) {
            case OT::NullStmt:
                return;
            case OT::Begin:
            case OT::NamedBegin: {
                if (s->object_type() == OT::NamedBegin && coro_dq_ids_.contains(s)) {
                    const int hid = coro_helper_id_++;
                    const std::string hname = "_coro_blk_" + std::to_string(hid);
                    const bool has_self = (cur_cls_ != nullptr && (!cur_fn_ || !cur_fn_->is_static));
                    const bool is_static_cls = (cur_cls_ != nullptr && cur_fn_ && cur_fn_->is_static);
                    std::string hb;
                    hb += "  " + std::string(is_static_cls ? "static " : "") + "vsim_rt::VCoro " + hname + "(" + coro_helper_params_sig(has_self) + ") {\n";
                    if (has_self) hb += "    (void)_self;\n";
                    hb += "    vsim_rt::VProcFinishGuard _fg{_proc};\n";
                    CoroDynScope* pushed_ds = nullptr;
                    emit_coro_block_scope_inits(s, hb, "    ", pushed_ds);
                    Node* saved_sc = cur_scope_;
                    cur_scope_ = s;
                    for (Node* c : lst(s, "Stmts")) gen_coro_stmt(c, hb, 2);
                    cur_scope_ = saved_sc;
                    if (pushed_ds) active_dyn_scopes_.pop_back();
                    hb += "    co_return;\n";
                    hb += "  }\n";
                    append_coro_helper(hb);

                    const int dqid = coro_dq_ids_.at(s);
                    o += I + "{\n";
                    o += I + "  auto _bp = vsim_rt::VProc::spawn(_proc);\n";
                    o += I + "  _bp->is_scope_wrapper = true;\n";
                    o += I + "  " + top + "_dq_" + std::to_string(dqid) + ".add(_bp);\n";
                    o += I + "  co_await " + hname + "(" + coro_helper_params_args("_bp", has_self) + ");\n";
                    o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    o += I + "}\n";
                    return;
                }
                o += I + "{\n";
                CoroDynScope* pushed_ds = nullptr;
                emit_coro_block_scope_inits(s, o, I + "  ", pushed_ds);
                Node* saved_sc = cur_scope_;
                cur_scope_ = s;
                for (Node* c : lst(s, "Stmts")) gen_coro_stmt(c, o, in + 1);
                cur_scope_ = saved_sc;
                if (pushed_ds) active_dyn_scopes_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::ForkStmt:
            case OT::NamedFork: {
                const int64_t mode = s->get_field_int("VpiJoinType");
                auto stmts = lst(s, "Stmts");
                o += I + "{\n";
                CoroDynScope* pushed_ds = nullptr;
                emit_coro_block_scope_inits(s, o, I + "  ", pushed_ds);
                const bool is_disabled_nf = (s->object_type() == OT::NamedFork && coro_dq_ids_.contains(s));
                std::string parent_proc = "_proc";
                if (is_disabled_nf) {
                    const int dqid = coro_dq_ids_.at(s);
                    o += I + "  auto _fp = vsim_rt::VProc::spawn(_proc);\n";
                    o += I + "  _fp->is_scope_wrapper = true;\n";
                    o += I + "  vsim_rt::VProcFinishGuard _ffg{_fp};\n";
                    o += I + "  " + top + "_dq_" + std::to_string(dqid) + ".add(_fp);\n";
                    parent_proc = "_fp";
                }
                if (!stmts.empty()) {
                    const bool has_self = (cur_cls_ != nullptr && (!cur_fn_ || !cur_fn_->is_static));
                    const bool is_static_cls = (cur_cls_ != nullptr && cur_fn_ && cur_fn_->is_static);
                    std::vector<std::string> bnames;
                    std::vector<std::string> cprocs;
                    Node* saved_sc = cur_scope_;
                    cur_scope_ = s;
                    for (size_t bi = 0; bi < stmts.size(); ++bi) {
                        const int hid = coro_helper_id_++;
                        const std::string hname = "_coro_fork_" + std::to_string(hid);
                        bnames.push_back(hname);
                        cprocs.push_back("_fc" + std::to_string(bi));
                        std::string hb;
                        hb += "  " + std::string(is_static_cls ? "static " : "") + "vsim_rt::VCoro " + hname + "(" + coro_helper_params_sig(has_self) + ") {\n";
                        if (has_self) hb += "    (void)_self;\n";
                        hb += "    vsim_rt::VProcFinishGuard _fg{_proc};\n";
                        hb += "    co_await " + top + "_coro_sched.defer_active(_proc);\n";
                        hb += "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                        gen_coro_stmt(stmts[bi], hb, 2);
                        hb += "    co_return;\n";
                        hb += "  }\n";
                        append_coro_helper(hb);
                    }
                    cur_scope_ = saved_sc;
                    const bool wait_join = (mode == V::VpiJoin || mode == V::VpiJoinAny);
                    if (wait_join) {
                        const size_t need = (mode == V::VpiJoin) ? stmts.size() : 1u;
                        o += I + "  vsim_rt::VForkSync _sync;\n";
                        o += I + "  _sync.init(" + std::to_string(need) + "u, _proc, &" + top + "_coro_sched);\n";
                    }
                    for (size_t bi = 0; bi < stmts.size(); ++bi) {
                        o += I + "  auto " + cprocs[bi] + " = vsim_rt::VProc::spawn(" + parent_proc + ");\n";
                        if (wait_join) o += I + "  _sync.watch(" + cprocs[bi] + ");\n";
                    }
                    for (size_t bi = 0; bi < stmts.size(); ++bi) {
                        o += I + "  { vsim_rt::VProcActiveGuard _ag(" + cprocs[bi] + "); (void)" + bnames[bi] + "(" + coro_helper_params_args("std::move(" + cprocs[bi] + ")", has_self) + "); }\n";
                    }
                    if (wait_join) {
                        o += I + "  co_await _sync.join(_proc);\n";
                        o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    }
                }
                if (pushed_ds) active_dyn_scopes_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::DelayControl: {
                uint64_t ticks = 0;
                if (literal_ticks(s, ticks)) {
                    o += I + "co_await " + top + "_coro_sched.delay(" + top + "_coro_now(), " +
                         std::to_string(ticks) + "ULL, _proc);\n";
                } else if (Node* de = ref1(s, "Delay")) {
                    SW dsw = self(de);
                    std::string dv = gen(de, std::max<uint32_t>(dsw.w, 1), dsw.s);
                    std::string tick_expr = (dsw.s && dsw.w <= 64)
                        ? ("static_cast<uint64_t>(std::max<int64_t>(0, " + as_i64(de) + "))")
                        : ("static_cast<uint64_t>(" + dv + ")");
                    o += I + "co_await " + top + "_coro_sched.delay(" + top + "_coro_now(), (" + tick_expr + ") * " +
                         std::to_string(ticks_per_unit()) + "ULL, _proc);\n";
                } else {
                    unsupported(s, "procedural delay in coroutine");
                    return;
                }
                o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                gen_coro_stmt(ref1(s, "Stmt"), o, in);
                return;
            }
            case OT::EventControl: {
                Node* cond = ref1(s, "VpiCondition");
                if (cond && is_event_expr(cond)) {
                    o += I + top + "_coro_check_triggers();\n";
                    o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    o += I + "co_await (" + gen_event_expr(cond) + ").await_trigger(_proc, &" + top + "_coro_sched);\n";
                    o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    gen_coro_stmt(ref1(s, "Stmt"), o, in);
                    return;
                }
                if (emit_coro_dyn_trig(s, o, in)) return;
                int tid = add_coro_trig(ref1(s, "VpiCondition"), cur_scope_);
                if (tid < 0) return;
                o += I + top + "_coro_check_triggers();\n";
                o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                o += I + "co_await " + top + "_ctrig_" + std::to_string(tid) + ".await_trigger(_proc);\n";
                o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                gen_coro_stmt(ref1(s, "Stmt"), o, in);
                return;
            }
            case OT::WaitStmt: {
                coro_has_wait_ = true;
                Node* cond = ref1(s, "VpiCondition");
                SW csw = self(cond);
                std::string ce = nz(gen(cond, std::max<uint32_t>(csw.w, 1), false), std::max<uint32_t>(csw.w, 1));
                o += I + "{\n";
                o += I + "  bool _waited = false;\n";
                o += I + "  while (!(" + ce + ")) {\n";
                o += I + "    _waited = true;\n";
                o += I + "    co_await " + top + "_coro_wait_sched.await_poll(_proc);\n";
                o += I + "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                o += I + "  }\n";
                o += I + "  if (_waited) " + top + "_coro_wait_advanced = true;\n";
                o += I + "}\n";
                gen_coro_stmt(ref1(s, "VpiStmt"), o, in);
                return;
            }
            case OT::WaitFork: {
                o += I + "{\n";
                o += I + "  std::vector<std::shared_ptr<vsim_rt::VProc>> _wf;\n";
                o += I + "  _proc->process_owner()->collect_fork_children_except(_proc.get(), _wf);\n";
                o += I + "  if (!_wf.empty()) {\n";
                o += I + "    vsim_rt::VForkSync _wsync;\n";
                o += I + "    _wsync.init(_wf.size(), _proc, &" + top + "_coro_sched);\n";
                o += I + "    for (auto& _c : _wf) _wsync.watch(_c);\n";
                o += I + "    co_await _wsync.join(_proc);\n";
                o += I + "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                o += I + "  }\n";
                o += I + "}\n";
                return;
            }
            case OT::DisableFork: {
                o += I + "_proc->process_owner()->kill_fork_children_except(_proc.get());\n";
                o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                return;
            }
            case OT::Disable: {
                Node* ref = ref1(s, "VpiExpr");
                Node* target = ref && ref->object_type() == OT::RefObj ? ref1(ref, "Actual_group") : nullptr;
                if (!target || non_coro_blocks_.contains(target) || !coro_dq_ids_.contains(target)) {
                    unsupported(s, "DISABLE_TARGET: expected enclosing synchronous block or task");
                    return;
                }
                const int dqid = coro_dq_ids_.at(target);
                o += I + top + "_dq_" + std::to_string(dqid) + ".disable_all();\n";
                o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                return;
            }
            case OT::IfStmt:
            case OT::IfElse: {
                if (Node* wc = ref1(s, "VpiCondition"); wc && wc->object_type() == OT::SysFuncCall &&
                    wc->name() == "vfe.event.wait_order") {
                    auto args = lst(wc, "Tf_call_args");
                    std::string evs;
                    for (size_t i = 0; i < args.size(); ++i) {
                        if (i) evs += ", ";
                        evs += gen_event_expr(args[i]);
                    }
                    const std::string wok = tmp();
                    o += I + "{\n";
                    o += I + "  bool " + wok + " = false;\n";
                    o += I + "  co_await vsim_rt::vsim_wait_order(_proc, &" + top + "_coro_sched, {" + evs + "}, " + wok + ");\n";
                    o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    o += I + "  if (" + wok + ") {\n";
                    gen_coro_stmt(ref1(s, "VpiStmt"), o, in + 2);
                    o += I + "  }";
                    if (Node* e = ref1(s, "VpiElseStmt")) {
                        o += " else {\n";
                        gen_coro_stmt(e, o, in + 2);
                        o += I + "  }";
                    }
                    o += "\n" + I + "}\n";
                    return;
                }
                if (emit_qualified_if(s, o, in, false, true)) return;
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "if (" + nz(gen(c, sc.w, false), sc.w) + ") {\n";
                gen_coro_stmt(ref1(s, "VpiStmt"), o, in + 1);
                o += I + "}";
                if (Node* e = ref1(s, "VpiElseStmt")) {
                    o += " else {\n";
                    gen_coro_stmt(e, o, in + 1);
                    o += I + "}";
                }
                o += "\n";
                return;
            }
            case OT::CaseStmt:
                emit_coro_case(s, o, in);
                return;
            case OT::ForStmt: {
                const std::string label = "_cont" + std::to_string(next_tmp_++);
                o += I + "{\n";
                CoroDynScope* pushed_ds = nullptr;
                if (auto it = coro_dyn_scopes_.find(s); it != coro_dyn_scopes_.end()) {
                    CoroDynScope* ds = it->second.get();
                    o += I + "  auto " + ds->var_name + " = std::make_shared<" + ds->struct_name + ">();\n";
                    active_dyn_scopes_.push_back(ds);
                    pushed_ds = ds;
                }
                for (Node* bv : lst(s, "Variables")) {
                    if (auto bit = sig_by_node_.find(bv); bit != sig_by_node_.end() && coro_promoted_locals_.contains(bit->second)) {
                        o += I + "  " + sig_cpp_type(bit->second, false) + " " + bit->second->cpp + "{};\n";
                    }
                }
                for (Node* i0 : lst(s, "VpiForInitStmts")) gen_coro_stmt(i0, o, in + 1);
                Node* c = ref1(s, "VpiCondition");
                o += I + "  for (;;) {\n";
                o += I + "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                if (c) {
                    SW sc = self(c);
                    o += I + "    if (!" + nz(gen(c, sc.w, false), sc.w) + ") break;\n";
                }
                loop_labels_.push_back(label);
                o += I + "    {\n";
                gen_coro_stmt(ref1(s, "VpiStmt"), o, in + 3);
                o += I + "    }\n";
                loop_labels_.pop_back();
                o += I + "    " + label + ":;\n";
                for (Node* i1 : lst(s, "VpiForIncStmts")) gen_coro_stmt(i1, o, in + 2);
                o += I + "  }\n";
                if (pushed_ds) active_dyn_scopes_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::WhileStmt: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "while (!(" + top + "_finished) && _proc->state != vsim_rt::VProc::KILLED && (" + nz(gen(c, sc.w, false), sc.w) + ")) {\n";
                loop_labels_.push_back("");
                gen_coro_stmt(ref1(s, "VpiStmt"), o, in + 1);
                loop_labels_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::DoWhile: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "do {\n";
                o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                loop_labels_.push_back("");
                gen_coro_stmt(ref1(s, "VpiStmt"), o, in + 1);
                loop_labels_.pop_back();
                o += I + "} while (!(" + top + "_finished) && _proc->state != vsim_rt::VProc::KILLED && (" + nz(gen(c, sc.w, false), sc.w) + "));\n";
                return;
            }
            case OT::Repeat: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                const std::string r = tmp(), n = tmp();
                const std::string cnt = (sc.s && sc.w <= 64)
                    ? "static_cast<uint64_t>(std::max<int64_t>(0, " + as_i64(c) + "))"
                    : to64(gen(c, sc.w, false), sc.w);
                o += I + "for (uint64_t " + r + " = 0, " + n + " = " + cnt + "; " + r + " < " + n + "; ++" + r + ") {\n";
                o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                loop_labels_.push_back("");
                gen_coro_stmt(ref1(s, "VpiStmt"), o, in + 1);
                loop_labels_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::ForeverStmt: {
                Node* body = ref1(s, "VpiStmt");
                if (!has_local_break(body) && !stmt_has_coro_op(body)) {
                    unsupported(s, "FOREVER_EXIT: expected a two-state procedural loop with a local break");
                    return;
                }
                o += I + "for (;;) {\n";
                o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                loop_labels_.push_back("");
                gen_coro_stmt(body, o, in + 1);
                loop_labels_.pop_back();
                o += I + "}\n";
                return;
            }
            case OT::BreakStmt:
                o += I + "break;\n";
                return;
            case OT::ContinueStmt:
                if (!loop_labels_.empty() && !loop_labels_.back().empty()) o += I + "goto " + loop_labels_.back() + ";\n";
                else o += I + "continue;\n";
                return;
            case OT::ReturnStmt:
                o += I + "goto _coro_task_ret;\n";
                return;
            case OT::MethodTaskCall: {
                if (!super_new(s) && !resolve_scope_fn(s)) {
                    Node* pfx = ref1(s, "Prefix");
                    const bool is_super = pfx && pfx->object_type() == OT::RefObj && pfx->name() == "super";
                    Cls* pc = is_super ? (cur_cls_ ? cur_cls_->base : nullptr) : infer_cls(pfx);
                    Fn* m = pc ? pc->find_method(s->name()) : nullptr;
                    if (m && coro_fns_.contains(m)) {
                        gen_fn(m);
                        auto args = lst(s, "Tf_call_args");
                        const bool untyped_mb = pc && pc->is_mailbox && pc->mb_elem_vkind == -1;
                        std::string pre, post, call;
                        if (is_super) {
                            call = "co_await " + pc->cpp + "::" + m->cpp + "(_proc";
                        } else if (m->is_static) {
                            call = "co_await " + pc->cpp + "::" + m->cpp + "(_proc";
                        } else {
                            const std::string recv = tmp();
                            pre += I + "  auto " + recv + " = " + checked_instance(s, gen_cls_expr(pfx)) + ";\n";
                            call = "co_await " + recv + "->" + m->cpp + "(_proc";
                        }
                        for (size_t i = 0; i < m->params.size(); ++i) {
                            if (m->bindings.contains(m->params[i])) continue;
                            call += ", ";
                            const uint32_t pw = m->params[i]->w;
                            const int dir = i < m->param_dirs.size() ? m->param_dirs[i] : 1;
                            if (sequence_input(m, i)) {
                                call += sequence_argument(s, m->params[i], i < args.size() ? args[i] : nullptr);
                                continue;
                            }
                            if (m->params[i]->parr && i < args.size()) call += arr_expr_cpp(args[i]);
                            else if (dir == 1) {
                                if (untyped_mb && i < args.size()) call += marshal_to_any(args[i]);
                                else call += gen_input_arg(m->params[i], i < args.size() ? args[i] : nullptr);
                            } else if (untyped_mb) {
                                const std::string tv = tmp();
                                pre += I + "  vsim_rt::VAnyVal " + tv + "{};\n";
                                call += tv;
                                if (i < args.size()) unmarshal_from_any(args[i], tv, post, in + 1, false);
                            } else if (m->params[i]->vkind == 3 || m->params[i]->vkind == 5) {
                                const std::string tv = tmp();
                                pre += I + "  " + sig_cpp_type(m->params[i], false) + " " + tv +
                                       (dir == 3 && i < args.size() ? (" = " + (m->params[i]->vkind == 5 ? gen_event_expr(args[i]) : gen_cls_expr(args[i], m->params[i]->cls))) : "") + ";\n";
                                call += tv;
                                if (i < args.size()) post += I + "  " + copy_object_output(args[i], m->params[i], tv) + "\n";
                            } else if (m->params[i]->vkind == 2) {
                                const std::string tv = tmp();
                                pre += I + "  std::string " + tv + (dir == 3 && i < args.size() ? (" = " + gen_str_expr(args[i])) : "") + ";\n";
                                call += tv;
                                if (i < args.size()) post += I + "  " + copy_object_output(args[i], m->params[i], tv) + "\n";
                            } else if (m->params[i]->vkind == 1) {
                                const std::string tv = tmp();
                                const std::string rtp = sig_cpp_type(m->params[i], false);
                                if (dir == 3 && i < args.size()) {
                                    pre += I + "  " + rtp + " " + tv + " = " + real_store_expr(m->params[i]->is_shortreal, gen_real(args[i])) + ";\n";
                                } else {
                                    pre += I + "  " + rtp + " " + tv + "{};\n";
                                }
                                call += tv;
                                if (i < args.size()) {
                                    const std::string dv = m->params[i]->is_shortreal
                                        ? ("vsim_rt::sv_bits_to_shortreal(" + tv + ")")
                                        : ("std::bit_cast<double>(" + tv + ")");
                                    if (args[i]->object_type() == OT::HierPath) {
                                        ClsAccess ca = resolve_cls_hier(args[i]);
                                        if (ca.ok && ca.field_sig) {
                                            const std::string rv = ca.field_sig->vkind == 1
                                                ? real_store_expr(ca.field_sig->is_shortreal, dv)
                                                : ("static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(std::llround(" + dv + "))");
                                            post += I + "  " + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" + rv + ");\n";
                                        }
                                    } else if (is_real_expr(args[i])) {
                                        LV lv = parse_lv(args[i]);
                                        emit_store(lv, real_store_expr(is_shortreal_expr(args[i]), dv), false, false, post, in + 1);
                                    } else {
                                        LV lv = parse_lv(args[i]);
                                        emit_store(lv, fit("static_cast<uint64_t>(std::llround(" + dv + "))", 64, true, lv.w), false, false, post, in + 1);
                                    }
                                }
                            } else {
                                const std::string tv = tmp();
                                if (dir == 3 && i < args.size()) {
                                    SW a = self(args[i]);
                                    uint32_t W = std::max(a.w, pw);
                                    pre += I + "  " + ty(pw) + " " + tv + " = " + fit(gen(args[i], W, a.s), W, false, pw) + ";\n";
                                } else {
                                    pre += I + "  " + ty(pw) + " " + tv + " = " + zeroc(pw) + ";\n";
                                }
                                call += tv;
                                if (i < args.size()) {
                                    if (args[i]->object_type() == OT::HierPath && resolve_cls_hier(args[i]).ok && resolve_cls_hier(args[i]).field_sig) {
                                        ClsAccess ca = resolve_cls_hier(args[i]);
                                        post += I + "  " + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" +
                                                fit(tv, pw, m->params[i]->sgn, ca.field_sig->w) + ");\n";
                                    } else {
                                        LV lv = parse_lv(args[i]);
                                        emit_store(lv, fit(tv, pw, m->params[i]->sgn, lv.w), false, false, post, in + 1);
                                    }
                                }
                            }
                        }
                        o += I + "{\n" + pre + I + "  " + call + ");\n";
                        o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                        o += post + I + "}\n";
                        return;
                    }
                    if (pc && pc->is_process && (s->name() == "suspend" || s->name() == "kill")) {
                        gen_stmt(s, o, in, false);
                        if (s->name() == "suspend") {
                            o += I + "if (_proc->process_owner()->state == vsim_rt::VProc::SUSPENDED) {\n";
                            o += I + "  co_await _proc->process_owner()->await_self_suspend(_proc);\n";
                            o += I + "}\n";
                        }
                        o += I + "if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                        return;
                    }
                }
                [[fallthrough]];
            }
            case OT::TaskCall: {
                if (s->object_type() == OT::TaskCall || resolve_scope_fn(s)) {
                    Fn* f = resolve_fn(s);
                    if (f && coro_fns_.contains(f)) {
                        gen_fn(f);
                        auto args = lst(s, "Tf_call_args");
                        std::string fcpp = f->owner_cls
                            ? (f->is_static && cur_cls_ != f->owner_cls ? (f->owner_cls->cpp + "::" + f->cpp) : f->cpp)
                            : (cur_cls_ ? ("_g_top->" + f->cpp) : f->cpp);
                        std::string pre, post, call = "co_await " + fcpp + "(_proc";
                        for (size_t i = 0; i < f->params.size(); ++i) {
                            if (f->bindings.contains(f->params[i])) continue;
                            call += ", ";
                            const uint32_t pw = f->params[i]->w;
                            const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
                            if (sequence_input(f, i)) {
                                call += sequence_argument(s, f->params[i], i < args.size() ? args[i] : nullptr);
                                continue;
                            }
                            if (f->params[i]->parr && i < args.size()) call += arr_expr_cpp(args[i]);
                            else if (dir == 1) call += gen_input_arg(f->params[i], i < args.size() ? args[i] : nullptr);
                            else if (f->params[i]->vkind == 3 || f->params[i]->vkind == 5) {
                                const std::string tv = tmp();
                                pre += I + "  " + sig_cpp_type(f->params[i], false) + " " + tv +
                                       (dir == 3 && i < args.size() ? (" = " + (f->params[i]->vkind == 5 ? gen_event_expr(args[i]) : gen_cls_expr(args[i], f->params[i]->cls))) : "") + ";\n";
                                call += tv;
                                if (i < args.size()) post += I + "  " + copy_object_output(args[i], f->params[i], tv) + "\n";
                            } else if (f->params[i]->vkind == 2) {
                                const std::string tv = tmp();
                                pre += I + "  std::string " + tv + (dir == 3 && i < args.size() ? (" = " + gen_str_expr(args[i])) : "") + ";\n";
                                call += tv;
                                if (i < args.size()) post += I + "  " + copy_object_output(args[i], f->params[i], tv) + "\n";
                            } else if (f->params[i]->vkind == 1) {
                                const std::string tv = tmp();
                                const std::string rtp = sig_cpp_type(f->params[i], false);
                                if (dir == 3 && i < args.size()) {
                                    pre += I + "  " + rtp + " " + tv + " = " + real_store_expr(f->params[i]->is_shortreal, gen_real(args[i])) + ";\n";
                                } else {
                                    pre += I + "  " + rtp + " " + tv + "{};\n";
                                }
                                call += tv;
                                if (i < args.size()) {
                                    const std::string dv = f->params[i]->is_shortreal
                                        ? ("vsim_rt::sv_bits_to_shortreal(" + tv + ")")
                                        : ("std::bit_cast<double>(" + tv + ")");
                                    if (args[i]->object_type() == OT::HierPath) {
                                        ClsAccess ca = resolve_cls_hier(args[i]);
                                        if (ca.ok && ca.field_sig) {
                                            const std::string rv = ca.field_sig->vkind == 1
                                                ? real_store_expr(ca.field_sig->is_shortreal, dv)
                                                : ("static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(std::llround(" + dv + "))");
                                            post += I + "  " + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" + rv + ");\n";
                                        }
                                    } else if (is_real_expr(args[i])) {
                                        LV lv = parse_lv(args[i]);
                                        emit_store(lv, real_store_expr(is_shortreal_expr(args[i]), dv), false, false, post, in + 1);
                                    } else {
                                        LV lv = parse_lv(args[i]);
                                        emit_store(lv, fit("static_cast<uint64_t>(std::llround(" + dv + "))", 64, true, lv.w), false, false, post, in + 1);
                                    }
                                }
                            } else {
                                const std::string tv = tmp();
                                if (dir == 3 && i < args.size()) {
                                    SW a = self(args[i]);
                                    uint32_t W = std::max(a.w, pw);
                                    pre += I + "  " + ty(pw) + " " + tv + " = " + fit(gen(args[i], W, a.s), W, false, pw) + ";\n";
                                } else {
                                    pre += I + "  " + ty(pw) + " " + tv + " = " + zeroc(pw) + ";\n";
                                }
                                call += tv;
                                if (i < args.size()) {
                                    if (args[i]->object_type() == OT::HierPath && resolve_cls_hier(args[i]).ok && resolve_cls_hier(args[i]).field_sig) {
                                        ClsAccess ca = resolve_cls_hier(args[i]);
                                        post += I + "  " + ca.expr + " = static_cast<" + sig_cpp_type(ca.field_sig, true) + ">(" +
                                                fit(tv, pw, f->params[i]->sgn, ca.field_sig->w) + ");\n";
                                    } else {
                                        LV lv = parse_lv(args[i]);
                                        emit_store(lv, fit(tv, pw, f->params[i]->sgn, lv.w), false, false, post, in + 1);
                                    }
                                }
                            }
                        }
                        o += I + "{\n" + pre + I + "  " + call + ");\n";
                        o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                        o += post + I + "}\n";
                        return;
                    }
                }
                gen_stmt(s, o, in, false);
                return;
            }
            case OT::EventStmt:
                gen_stmt(s, o, in, false);
                return;
            case OT::SysTaskCall: {
                const std::string nm = s->name();
                auto args = lst(s, "Tf_call_args");
                if (nm == "vfe.event.nbtrigger_ev" && args.size() >= 2 && args[0] && args[1]) {
                    const int hid = coro_helper_id_++;
                    const std::string hname = "_coro_nbev_" + std::to_string(hid);
                    const bool has_self = (cur_cls_ != nullptr && (!cur_fn_ || !cur_fn_->is_static));
                    const bool is_static_cls = (cur_cls_ != nullptr && cur_fn_ && cur_fn_->is_static);
                    const bool direct_ev = is_event_expr(args[1]);
                    std::string hb;
                    hb += "  " + std::string(is_static_cls ? "static " : "") + "vsim_rt::VCoro " + hname + "(" +
                          coro_helper_params_sig(has_self) + ", vsim_rt::VEvent _ev" +
                          (direct_ev ? ", vsim_rt::VEvent _cev" : "") + ") {\n";
                    if (has_self) hb += "    (void)_self;\n";
                    hb += "    vsim_rt::VProcFinishGuard _fg{_proc};\n";
                    hb += "    " + top + "_coro_check_triggers();\n";
                    hb += "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    if (direct_ev) {
                        hb += "    co_await _cev.await_trigger(_proc, &" + top + "_coro_sched);\n";
                    } else if (!emit_coro_dyn_poll(args[1], hb, 2)) {
                        int tid = add_coro_trig(args[1], cur_scope_);
                        if (tid >= 0) hb += "    co_await " + top + "_ctrig_" + std::to_string(tid) + ".await_trigger(_proc);\n";
                    }
                    hb += "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    hb += "    _ev.nbtrigger(" + top + "_coro_now(), 0ULL, &" + top + "_coro_sched);\n";
                    hb += "    co_return;\n  }\n";
                    append_coro_helper(hb);

                    const std::string ep = tmp();
                    o += I + "{\n";
                    o += I + "  auto " + ep + " = vsim_rt::VProc::spawn(nullptr, &" + top + "_coro_sched);\n";
                    o += I + "  " + top + "_coro_roots.push_back(" + ep + ");\n";
                    o += I + "  { vsim_rt::VProcActiveGuard _ag(" + ep + "); (void)" + hname + "(" +
                         coro_helper_params_args("std::move(" + ep + ")", has_self) + ", " + gen_event_expr(args[0]) +
                         (direct_ev ? (", " + gen_event_expr(args[1])) : "") + "); }\n";
                    o += I + "}\n";
                    return;
                }
                if (nm == "vfe.event.wait_order") {
                    std::string evs;
                    for (size_t i = 0; i < args.size(); ++i) {
                        if (i) evs += ", ";
                        evs += gen_event_expr(args[i]);
                    }
                    const std::string wok = tmp();
                    o += I + "{\n";
                    o += I + "  bool " + wok + " = false;\n";
                    o += I + "  co_await vsim_rt::vsim_wait_order(_proc, &" + top + "_coro_sched, {" + evs + "}, " + wok + ");\n";
                    o += I + "  if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
                    o += I + "  if (!" + wok + ") { std::fputs(\"%Error: wait_order events triggered out of order\\n\", stderr); " +
                         top + "_record_task(true, true); }\n";
                    o += I + "}\n";
                    return;
                }
                gen_stmt(s, o, in, false);
                return;
            }
            case OT::Assignment:
                if (!s->get_field_bool("VpiBlocking")) coro_has_nba_ = true;
                gen_stmt(s, o, in, false);
                if (!s->get_field_bool("VpiBlocking")) o += I + top + "_coro_nba_pending = true;\n";
                return;
            default:
                gen_stmt(s, o, in, false);
                return;
        }
    }

    void gen_coro_fn(Fn* f) {
        if (f->generated || f->in_progress) return;
        f->in_progress = true;
        Fn* save_fn = cur_fn_;
        Cls* save_cls = cur_cls_;
        RW* save_rw = cur_rw_;
        Node* save_scope = cur_scope_;
        auto save_labels = std::move(loop_labels_);
        auto save_dyn = std::move(active_dyn_scopes_);
        Node* save_root = cur_root_stmt_;
        loop_labels_.clear();
        active_dyn_scopes_.clear();
        cur_fn_ = f;
        cur_cls_ = f->owner_cls;
        cur_rw_ = f->owner_cls ? nullptr : &f->rwset;
        cur_scope_ = f->node;
        Node* fn_body = ref1(f->node, "Stmt");
        cur_root_stmt_ = fn_body;

        std::string vkw;
        if (f->owner_cls && !f->is_ctor) {
            if (f->is_static) vkw = "static ";
            else if (f->is_virtual || f->owner_cls->is_interface) vkw = "virtual ";
        }
        const std::string top = cur_cls_ ? "_g_top->" : "";
        CoroDynScope* fn_ds = nullptr;
        if (auto dit = coro_dyn_scopes_.find(f->node); dit != coro_dyn_scopes_.end()) fn_ds = dit->second.get();

        // Parameter list: pass all input params BY VALUE (never const&) across co_await boundaries!
        std::vector<std::string> arg_names;
        std::string sig = "  " + vkw + "vsim_rt::VCoro " + f->cpp + "(";
        const bool is_disabled_task = coro_dq_ids_.contains(f->node);
        sig += std::string("std::shared_ptr<vsim_rt::VProc> ") + (is_disabled_task ? "_caller_proc" : "_proc");
        for (size_t i = 0; i < f->params.size(); ++i) {
            Sig* p = f->params[i];
            if (f->bindings.contains(p)) {
                arg_names.push_back({});
                continue;
            }
            const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
            std::string aname = (fn_ds && fn_ds->sig_fields.contains(p)) ? ("_arg_" + std::to_string(i)) : p->cpp;
            arg_names.push_back(aname);
            sig += ", ";
            const std::string pt = sig_cpp_type(p, false);
            if (Arr* pa = p->parr) {
                const std::string et = arr_elem_cpp_type(pa);
                sig += (pa->akind == 1 ? "std::vector<" + et + ">" : pa->akind == 2 ? "std::deque<" + et + ">" :
                        map_storage(pa)) + (dir != 1 ? "& " : " ") + aname;
            } else if (dir != 1) {
                sig += pt + "& " + aname;
            } else {
                sig += pt + " " + aname;
            }
        }
        const bool pure = f->pure_method || (f->owner_cls && f->owner_cls->is_interface);
        if (pure) {
            f->code = sig + ") = 0;\n";
            f->generated = true;
            f->in_progress = false;
            cur_fn_ = save_fn; cur_cls_ = save_cls; cur_rw_ = save_rw; cur_scope_ = save_scope;
            cur_root_stmt_ = save_root; loop_labels_ = std::move(save_labels);
            active_dyn_scopes_ = std::move(save_dyn);
            return;
        }

        std::string c = sig + ") {\n";
        if (f->owner_cls && !f->is_static) {
            c += "    auto _self = std::dynamic_pointer_cast<" + f->owner_cls->cpp + ">(this->shared_from_this());\n";
            c += "    (void)_self;\n";
        }
        if (is_disabled_task) {
            const int dqid = coro_dq_ids_.at(f->node);
            c += "    auto _proc = vsim_rt::VProc::spawn(_caller_proc);\n";
            c += "    _proc->is_scope_wrapper = true;\n";
            c += "    vsim_rt::VProcFinishGuard _fg{_proc};\n";
            c += "    " + top + "_dq_" + std::to_string(dqid) + ".add(_proc);\n";
        }
        if (fn_ds) {
            c += "    auto " + fn_ds->var_name + " = std::make_shared<" + fn_ds->struct_name + ">();\n";
            active_dyn_scopes_.push_back(fn_ds);
            for (size_t i = 0; i < f->params.size(); ++i) {
                Sig* p = f->params[i];
                if (!fn_ds->sig_fields.contains(p) || arg_names[i].empty()) continue;
                const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
                if (dir == 1 || dir == 3) {
                    c += "    " + p->cpp + " = " + arg_names[i] + ";\n";
                }
            }
            for (Sig* l : f->locals) {
                if (!fn_ds->sig_fields.contains(l)) continue;
                emit_coro_sig_init(l, f->node, c, "    ", false);
            }
            for (Arr* a : fn_ds->arrs) {
                emit_coro_arr_init(a, f->node, c, "    ", false);
            }
        }
        for (Arr* a : f->automatic_containers) {
            if (a->block_array || (fn_ds && fn_ds->arr_fields.contains(a))) continue;
            c += "    " + local_storage(a) + " " + a->cpp + "{};\n";
            if (!a->axes.empty() && a->init)
                c += "    " + a->cpp + " = " + sequence_value(a, a->init, 0) + ";\n";
            else if (a->akind == 3 && a->init && !emit_map_value(a, a->init, a->cpp, c, "    "))
                unsupported(a->init, "automatic map initializer");
        }
        for (Arr* la : f->local_arr_inits) {
            if (la->block_array) continue;
            if (fn_ds && fn_ds->arr_fields.contains(la)) continue;
            if (!emit_sequence_pattern(la, la->init, acc_arr(la), c, "    ") &&
                !emit_text_locator(la, acc_arr(la), la->init, true, c, "    ") &&
                !emit_projection(la->init, acc_arr(la), c, "    ") &&
                !emit_array_call(la, la->init, acc_arr(la), c, "    "))
                unsupported(la->init, "automatic array initializer");
        }
        // Only declare top-of-task locals owned directly by f->node (not nested block/for vars).
        for (Sig* l : f->locals) {
            if (fn_ds && fn_ds->sig_fields.contains(l)) continue;
            if (coro_promoted_locals_.contains(l)) continue;
            // Check if l belongs to an inner dyn scope
            bool in_inner_ds = false;
            for (const CoroDynScope* ods : coro_dyn_scope_order_)
                if (ods != fn_ds && ods->sig_fields.contains(l)) { in_inner_ds = true; break; }
            if (in_inner_ds) continue;
            emit_coro_sig_init(l, f->node, c, "    ", true);
        }

        std::string body;
        gen_coro_stmt(fn_body, body, 2);
        c += body;
        c += "  _coro_task_ret:;\n";
        c += "    if (_proc->state == vsim_rt::VProc::KILLED || " + top + "_finished) co_return;\n";
        if (fn_ds) {
            for (size_t i = 0; i < f->params.size(); ++i) {
                Sig* p = f->params[i];
                if (!fn_ds->sig_fields.contains(p) || arg_names[i].empty()) continue;
                const int dir = i < f->param_dirs.size() ? f->param_dirs[i] : 1;
                if (dir != 1) {
                    c += "    " + arg_names[i] + " = " + p->cpp + ";\n";
                }
            }
        }
        c += "    co_return;\n";
        c += "  }\n";
        f->code = std::move(c);
        f->generated = true;
        f->in_progress = false;
        cur_fn_ = save_fn;
        cur_cls_ = save_cls;
        cur_rw_ = save_rw;
        cur_scope_ = save_scope;
        cur_root_stmt_ = save_root;
        loop_labels_ = std::move(save_labels);
        active_dyn_scopes_ = std::move(save_dyn);
    }

    void emit_coro_item(Item& it) {
        const int hid = coro_helper_id_++;
        const bool is_per = (it.k == IK::Periodic);
        const std::string hname = (is_per ? "_coro_per_" : "_coro_init_") + std::to_string(hid);
        auto save_dyn = std::move(active_dyn_scopes_);
        active_dyn_scopes_.clear();
        std::string h;
        h += "  vsim_rt::VCoro " + hname + "(std::shared_ptr<vsim_rt::VProc> _proc) {\n";
        h += "    vsim_rt::VProcFinishGuard _fg{_proc};\n";
        if (is_per) {
            h += "    for (;;) {\n";
            h += "      if (_proc->state == vsim_rt::VProc::KILLED || _finished) co_return;\n";
            gen_coro_stmt(it.body, h, 3);
            h += "    }\n";
        } else {
            gen_coro_stmt(it.body, h, 2);
        }
        h += "    co_return;\n";
        h += "  }\n";
        coro_helpers_ += h;
        active_dyn_scopes_ = std::move(save_dyn);
        coro_init_launches_.push_back(hname);
    }

    std::string coro_dyn_scope_defs() const {
        std::string o;
        for (const CoroDynScope* ds : coro_dyn_scope_order_) {
            o += "  struct " + ds->struct_name + " {\n";
            for (const Sig* s : ds->sigs) {
                const auto& fn = ds->sig_fields.at(s);
                if (s->vkind == 3 && s->cls) o += "    std::shared_ptr<" + s->cls->cpp + "> " + fn + ";\n";
                else if (s->vkind == 2) o += "    std::string " + fn + ";\n";
                else o += "    " + sig_cpp_type(s, false) + " " + fn + "{};\n";
            }
            for (const Arr* a : ds->arrs) {
                const auto& fn = ds->arr_fields.at(a);
                if (a->akind == 0 && a->depth > 65536)
                    o += "    std::vector<" + arr_elem_cpp_type(a) + "> " + fn + ";\n";
                else
                    o += "    " + local_storage(a) + " " + fn + "{};\n";
            }
            o += "  };\n";
        }
        return o;
    }

    std::string coro_members() const {
        std::string o;
        o += "  // ---- C++20 coroutine scheduler state ----\n";
        o += "  vsim_rt::VDelaySched _coro_sched;\n";
        if (coro_has_wait_) {
            o += "  vsim_rt::VWaitSched _coro_wait_sched;\n";
            o += "  bool _coro_wait_advanced = false;\n";
        }
        if (coro_has_nba_) {
            o += "  bool _coro_nba_pending = false;\n";
        }
        for (const auto& tr : coro_trigs_) o += tr.decl_code;
        for (size_t i = 0; i < coro_dq_ids_.size(); ++i)
            o += "  vsim_rt::VDisableQueue _dq_" + std::to_string(i) + ";\n";
        o += "  std::vector<std::shared_ptr<vsim_rt::VProc>> _coro_roots;\n";
        o += "  uint64_t _coro_now() const { return _ctx ? _ctx->time() : 0ULL; }\n";
        o += "  bool eventsPending() const { return nextTimeSlot() != ~0ULL; }\n";
        o += "  uint64_t nextTimeSlot() const { return _finished ? ~0ULL : _coro_sched.next_time(_coro_now()); }\n";
        o += "  void _coro_sample_init() {\n";
        for (const auto& tr : coro_trigs_) o += tr.sample_init_code;
        o += "  }\n";
        o += "  void _coro_check_triggers() {\n";
        o += "    if (_finished) return;\n";
        if (any_oop_) o += "    _Owner _own(this);\n";
        o += "    eval_comb0();\n";
        if (!coro_trigs_.empty()) {
            for (const auto& tr : coro_trigs_) o += tr.check_code;
        }
        o += "    _coro_sched.check_dyn_triggers();\n";
        o += "  }\n";
        o += "  bool _coro_resume_triggers() {\n";
        o += "    bool any = false;\n";
        for (const auto& tr : coro_trigs_)
            o += "    any |= _ctrig_" + std::to_string(tr.id) + ".resume_ready();\n";
        o += "    any |= _coro_sched.resume_dyn_triggers();\n";
        o += "    return any;\n  }\n";
        o += "  void _coro_settle() {\n";
        if (any_oop_) o += "    _Owner _own(this);\n";
        o += "    for (unsigned _it = 0; _it < 1000000u && !_finished; ++_it) {\n";
        o += "      bool _zero_or_wait = false;\n";
        o += "      for (unsigned _act = 0; _act < 1000000u && !_finished; ++_act) {\n";
        o += "        bool _s = false;\n";
        o += "        if (_coro_sched.resume_deferred()) _s = true;\n";
        o += "        _coro_check_triggers();\n";
        o += "        if (_coro_resume_triggers()) _s = true;\n";
        if (!sva_tick_.empty()) o += "        if (!_finished) _sva_tick();\n";
        o += "        if (!_finished) { eval_p0(); eval_comb0(); }\n";
        o += "        _coro_check_triggers();\n";
        o += "        if (_coro_resume_triggers()) _s = true;\n";
        o += "        if (!_s) break;\n";
        o += "      }\n";
        o += "      if (_finished) break;\n";
        if (coro_has_wait_) {
            o += "      if (!_coro_wait_sched.waiting.empty()) {\n";
            o += "        _coro_wait_advanced = false;\n";
            o += "        _coro_wait_sched.resume_all();\n";
            o += "        if (_coro_wait_advanced) { _zero_or_wait = true; }\n";
            o += "      }\n";
            o += "      if (_zero_or_wait) continue;\n";
        }
        o += "      if (_coro_sched.resume_zero()) { _zero_or_wait = true; }\n";
        o += "      if (_zero_or_wait) continue;\n";
        if (coro_has_nba_) {
            o += "      bool _nba_step = false;\n";
            o += "      if (_coro_nba_pending) {\n";
            o += "        _coro_nba_pending = false;\n";
            o += "        commit0();\n";
            o += "        snap0();\n";
            o += "        eval_comb0();\n";
            o += "        _nba_step = true;\n";
            o += "      }\n";
            o += "      if (_coro_sched.resume_nba_events()) _nba_step = true;\n";
            o += "      if (_nba_step) continue;\n";
        } else {
            o += "      if (_coro_sched.resume_nba_events()) continue;\n";
        }
        if (!sva_observe_.empty()) o += "      if (!_finished) _sva_observe();\n";
        if (!sva_actions_.empty()) o += "      if (!_finished && _sva_pending) { _sva_react(); continue; }\n";
        o += "      break;\n";
        o += "    }\n";
        o += "    if (_finished) _coro_clear();\n";
        o += "  }\n";
        o += "  void _coro_start() {\n";
        if (any_oop_) o += "    _Owner _own(this);\n";
        o += "    _coro_sample_init();\n";
        if (coro_has_nba_) o += "    snap0();\n";
        for (const std::string& hn : coro_init_launches_) {
            o += "    if (!_finished) {\n";
            o += "      auto _rp = vsim_rt::VProc::spawn(nullptr, &_coro_sched);\n";
            o += "      _coro_roots.push_back(_rp);\n";
            o += "      { vsim_rt::VProcActiveGuard _ag(_rp); (void)" + hn + "(std::move(_rp)); }\n";
            o += "      _coro_check_triggers();\n";
            o += "    }\n";
        }
        o += "    _coro_settle();\n";
        o += "    if (_finished) _coro_clear();\n";
        o += "  }\n";
        o += "  void _coro_clear() {\n";
        if (any_oop_) o += "    _Owner _own(this);\n";
        o += "    for (auto& _rp : _coro_roots) if (_rp) _rp->kill_tree();\n";
        o += "    _coro_roots.clear();\n";
        for (size_t i = 0; i < coro_dq_ids_.size(); ++i)
            o += "    _dq_" + std::to_string(i) + ".clear();\n";
        for (const auto& tr : coro_trigs_)
            o += "    _ctrig_" + std::to_string(tr.id) + ".clear();\n";
        if (coro_has_wait_) o += "    _coro_wait_sched.clear();\n";
        o += "    _coro_sched.clear();\n";
        o += "  }\n";
        return o;
    }

    void topo_order() {
        std::vector<int> comb;
        std::unordered_map<int, int> wcount;
        for (auto& itp : items_)
            if (itp->k != IK::Initial && itp->k != IK::Final)
                for (int w : itp->rw.writes) wcount[w]++;
        for (size_t i = 0; i < items_.size(); ++i) {
            Item& it = *items_[i];
            if (it.k == IK::Cont || it.k == IK::Bind || it.k == IK::Comb) {
                bool sole = true;
                for (int w : it.rw.writes)
                    if (wcount[w] > 1) sole = false;
                it.is_static = it.rw.reads.empty() && sole;
                if (it.is_static) res_.stats.static_items++;
                else comb.push_back(static_cast<int>(i));
            }
        }
        std::unordered_map<int, std::vector<int>> writers;
        for (int i : comb)
            for (int w : items_[static_cast<size_t>(i)]->rw.writes) writers[w].push_back(i);
        std::unordered_map<int, std::set<int>> succ;
        std::unordered_map<int, int> indeg;
        for (int i : comb) indeg[i] = 0;
        for (int j : comb) {
            for (int r : items_[static_cast<size_t>(j)]->rw.reads) {
                auto it = writers.find(r);
                if (it == writers.end()) continue;
                for (int i : it->second) {
                    if (i == j) continue;
                    {
                        // inside one split always_comb, a later statement never feeds an earlier one
                        const Item& wi = *items_[static_cast<size_t>(i)];
                        const Item& rj = *items_[static_cast<size_t>(j)];
                        if (wi.grp >= 0 && wi.grp == rj.grp && wi.gidx > rj.gidx) continue;
                    }
                    if (succ[i].insert(j).second) indeg[j]++;
                }
            }
        }
        {
            // keep original statement order for conflicting statements of one block (RAW/WAR/WAW)
            std::map<int, std::vector<int>> groups;
            for (int i : comb)
                if (items_[static_cast<size_t>(i)]->grp >= 0) groups[items_[static_cast<size_t>(i)]->grp].push_back(i);
            for (auto& [g, v] : groups) {
                (void)g;
                for (size_t a = 0; a < v.size(); ++a)
                    for (size_t b = a + 1; b < v.size(); ++b) {
                        const RW& x = items_[static_cast<size_t>(v[a])]->rw;
                        const RW& y = items_[static_cast<size_t>(v[b])]->rw;
                        bool conflict = false;
                        for (int w : x.writes)
                            if (y.reads.count(w) || y.writes.count(w)) { conflict = true; break; }
                        if (!conflict)
                            for (int r : x.reads)
                                if (y.writes.count(r)) { conflict = true; break; }
                        if (conflict && succ[v[a]].insert(v[b]).second) indeg[v[b]]++;
                    }
            }
        }
        std::priority_queue<int, std::vector<int>, std::greater<int>> ready;
        for (int i : comb)
            if (indeg[i] == 0) ready.push(i);
        order_.clear();
        std::unordered_set<int> done;
        while (!ready.empty()) {
            int i = ready.top();
            ready.pop();
            order_.push_back(i);
            done.insert(i);
            for (int j : succ[i])
                if (--indeg[j] == 0) ready.push(j);
        }
        for (int i : comb)
            if (!done.count(i)) {
                order_.push_back(i);
                cyclic_ = true;
                cyc_left_.insert(i);
            }
    }

    // ---- automatic partitioning of independent logic cones ----
    struct DSU {
        std::vector<int> p;
        explicit DSU(size_t n) : p(n) { std::iota(p.begin(), p.end(), 0); }
        int find(int x) { return p[static_cast<size_t>(x)] == x ? x : p[static_cast<size_t>(x)] = find(p[static_cast<size_t>(x)]); }
        void unite(int a, int b) { p[static_cast<size_t>(find(a))] = find(b); }
    };

    // Returns the partition count; fills Item::part (and epi_ / parts_). Falls back to one partition.
    void partition_items() {
        const size_t N = items_.size();
        std::vector<int> active; // non-static comb + seq
        for (size_t i = 0; i < N; ++i) {
            Item& it = *items_[i];
            it.part = 0;
            if (it.k == IK::Seq || ((it.k == IK::Cont || it.k == IK::Bind || it.k == IK::Comb) && !it.is_static)) active.push_back(static_cast<int>(i));
        }
        auto single = [&]() {
            parts_.assign(1, PartInfo{});
            epi_.clear();
            for (size_t i = 0; i < N; ++i) items_[i]->part = 0;
            res_.stats.partitions = 1;
        };
        if (opts_.threads <= 1 || active.empty()) {
            single();
            return;
        }
        // Greatest-fixpoint epilogue: comb items whose results nobody in the partitioned region needs.
        std::vector<char> epi(N, 0);
        for (int i : active) {
            IK k = items_[static_cast<size_t>(i)]->k;
            if (k != IK::Seq && !cyc_left_.count(i)) epi[static_cast<size_t>(i)] = 1;
        }
        std::unordered_map<int, std::vector<int>> readers, writers;
        for (int i : active) {
            for (int r : items_[static_cast<size_t>(i)]->rw.reads) readers[r].push_back(i);
            for (int w : items_[static_cast<size_t>(i)]->rw.writes) writers[w].push_back(i);
        }
        for (bool changed = true; changed;) {
            changed = false;
            for (int i : active) {
                if (!epi[static_cast<size_t>(i)]) continue;
                bool bad = false;
                for (int w : items_[static_cast<size_t>(i)]->rw.writes) {
                    for (int r : readers[w])
                        if (r != i && !epi[static_cast<size_t>(r)]) bad = true;
                    for (int o : writers[w])
                        if (o != i && !epi[static_cast<size_t>(o)]) bad = true;
                    if (bad) break;
                }
                if (bad) {
                    epi[static_cast<size_t>(i)] = 0;
                    changed = true;
                }
            }
        }
        DSU dsu(N);
        std::unordered_map<int, int> first_toucher;
        for (int i : active) {
            if (epi[static_cast<size_t>(i)]) continue;
            Item& it = *items_[static_cast<size_t>(i)];
            auto touch = [&](int r) {
                auto f = first_toucher.find(r);
                if (f == first_toucher.end()) first_toucher[r] = i;
                else dsu.unite(f->second, i);
            };
            // Only resources written by some partitioned item create sharing; read-only inputs do not.
            for (int w : it.rw.writes) touch(w);
            for (int r : it.rw.reads) {
                auto wr = writers.find(r);
                bool written = false;
                if (wr != writers.end())
                    for (int o : wr->second)
                        if (!epi[static_cast<size_t>(o)]) written = true;
                if (written) touch(r);
            }
        }
        std::map<int, int> comp_to_part;
        for (int i : active) {
            if (epi[static_cast<size_t>(i)]) continue;
            int root = dsu.find(i);
            if (!comp_to_part.count(root)) {
                int idx = static_cast<int>(comp_to_part.size());
                comp_to_part[root] = idx;
            }
        }
        if (comp_to_part.size() < 2) {
            single();
            return;
        }
        parts_.assign(comp_to_part.size(), PartInfo{});
        epi_.clear();
        for (int i : active) {
            Item& it = *items_[static_cast<size_t>(i)];
            if (epi[static_cast<size_t>(i)]) {
                it.part = -1;
            } else {
                it.part = comp_to_part[dsu.find(i)];
                parts_[static_cast<size_t>(it.part)].cost += it.code.size();
            }
        }
        // statics and initial blocks stay on partition 0 for naming purposes
        for (int i : order_) {
            Item& it = *items_[static_cast<size_t>(i)];
            if (it.part < 0) epi_.push_back(i);
        }
        res_.stats.partitions = parts_.size();
    }

    void finalize_parts() {
        const size_t P = parts_.size();
        for (auto& p : parts_) {
            p.comb.clear();
            p.seq.clear();
        }
        for (int i : order_) {
            Item& it = *items_[static_cast<size_t>(i)];
            if (it.part >= 0) parts_[static_cast<size_t>(it.part)].comb.push_back(i);
        }
        for (size_t i = 0; i < items_.size(); ++i)
            if (items_[i]->k == IK::Seq) parts_[static_cast<size_t>(items_[i]->part)].seq.push_back(static_cast<int>(i));
        (void)P;
        // Partition of every NBA resource = partition of the item that writes it.
        std::unordered_map<int, int> res_part;
        for (auto& it : items_)
            if (it->part >= 0 || P == 1)
                for (int w : it->rw.writes) res_part.emplace(w, std::max(it->part, 0));
        for (auto& s : sigs_) {
            if (s->local || !s->nba) continue;
            auto f = res_part.find(s->id);
            parts_[static_cast<size_t>(f == res_part.end() ? 0 : f->second)].nba_sigs.push_back(s.get());
        }
        for (auto& a : arrs_) {
            if (!a->nba) continue;
            auto f = res_part.find(a->id);
            parts_[static_cast<size_t>(f == res_part.end() ? 0 : f->second)].nba_arrs.push_back(a.get());
        }
        // Top-level inputs (never driven internally) that this partition's comb logic reads: comb is re-run only when they change.
        {
            std::unordered_set<int> written;
            for (auto& it : items_)
                for (int w : it->rw.writes) written.insert(w);
            std::unordered_map<int, Sig*> by_id;
            for (auto& s : sigs_)
                // With VPI/trace enabled, any never-written (externally driven) non-local signal behaves as an input.
                if (s->top_port || (vpi() && !s->local && !s->sv_name.empty() && !written.count(s->id))) by_id[s->id] = s.get();
            for (auto& p : parts_) {
                std::set<int> seen;
                for (int i : p.comb)
                    for (int r : items_[static_cast<size_t>(i)]->rw.reads) {
                        auto f = by_id.find(r);
                        if (f == by_id.end() || written.count(r) || !seen.insert(r).second) continue;
                        p.pins.push_back(f->second);
                    }
                // A force RHS is read by startup code, outside the comb list.
                // A change on this input alone must invalidate settled outputs.
                for (const auto& [target, links] : force_links_)
                    for (const auto& [id, link] : links)
                        if (by_id.contains(id) && !written.contains(id) && seen.insert(id).second)
                            p.pins.push_back(link.second);
            }
        }
        // Group NBA flip-flops of each partition into contiguous aligned blocks R<k> / N<k>.
        for (size_t k = 0; k < parts_.size(); ++k)
            for (Sig* s : parts_[k].nba_sigs) {
                if (s->top_port) continue;
                const std::string base = s->cpp;
                s->cpp = "R" + std::to_string(k) + "." + base;
                s->shadow = "N" + std::to_string(k) + "." + base;
            }
    }

    // ---------------- assembly ----------------
    static void emit_wide_runtime(std::string& o) {
        o += R"RT(
#if defined(__AVX2__)
#include <immintrin.h>
#endif
#if defined(_MSC_VER)
#include <intrin.h>
#endif
namespace vsim_rt {
static inline uint64_t mul64(uint64_t a, uint64_t b, uint64_t& hi) {
#if defined(_MSC_VER)
  return _umul128(a, b, &hi);
#else
  unsigned __int128 p = static_cast<unsigned __int128>(a) * b; hi = static_cast<uint64_t>(p >> 64); return static_cast<uint64_t>(p);
#endif
}
static inline int64_t sext64(uint64_t v, unsigned w) { return (w == 0u || w >= 64u) ? static_cast<int64_t>(v) : static_cast<int64_t>(v << (64u - w)) >> (64u - w); }
template <unsigned Bits> struct Wide {
  static_assert(Bits > 64, "Wide is for values wider than 64 bits");
  static constexpr unsigned Words = (Bits + 63u) / 64u;
  static constexpr unsigned VW = ((Words + 3u) / 4u) * 4u;
  static constexpr uint64_t Top = (Bits % 64u == 0u) ? ~0ULL : ((1ULL << (Bits % 64u)) - 1ULL);
  alignas(32) uint64_t w[VW] = {};
  void norm() { w[Words - 1] &= Top; }
  static Wide zero() { return Wide(); }
  static Wide ones() { Wide r; for (unsigned i = 0; i < Words; ++i) r.w[i] = ~0ULL; r.norm(); return r; }
  static Wide from_u64(uint64_t v) { Wide r; r.w[0] = v; return r; }
  static Wide from_sext(uint64_t v, unsigned sw) { const int64_t s = sext64(v, sw); Wide r; r.w[0] = static_cast<uint64_t>(s); if (s < 0) for (unsigned i = 1; i < Words; ++i) r.w[i] = ~0ULL; r.norm(); return r; }
  template <class... A> static Wide fromw(A... a) { Wide r; const uint64_t t[] = {static_cast<uint64_t>(a)...}; for (unsigned i = 0; i < sizeof...(A) && i < Words; ++i) r.w[i] = t[i]; r.norm(); return r; }
  uint64_t low64() const { return w[0]; }
  // The full unsigned RHS determines whether a shift exceeds the width.
  // Saturate high words instead of wrapping them to small host counts.
  uint64_t shift_amount() const {
    for (unsigned i = 1; i < Words; ++i) if (w[i]) return UINT64_MAX;
    return w[0];
  }
  // value conversion to/from IEEE double (IEEE 1800 6.12): `sgn` reads the vector as two's complement
  double to_double(bool sgn) const {
    Wide m = *this; bool neg = sgn && top_bit();
    if (neg) { uint64_t c = 1; for (unsigned i = 0; i < Words; ++i) { const uint64_t x = ~m.w[i] + c; c = (c && x == 0) ? 1 : 0; m.w[i] = x; } m.norm(); }
    double d = 0.0; for (unsigned i = Words; i-- > 0;) d = d * 18446744073709551616.0 + static_cast<double>(m.w[i]);
    return neg ? -d : d;
  }
  static Wide from_double(double d) {
    Wide r; const bool neg = d < 0; double a = neg ? -d : d; a = std::round(a);
    for (unsigned i = 0; i < Words; ++i) { const double q = std::floor(a / 18446744073709551616.0); r.w[i] = static_cast<uint64_t>(a - q * 18446744073709551616.0); a = q; }
    if (neg) { uint64_t c = 1; for (unsigned i = 0; i < Words; ++i) { const uint64_t x = ~r.w[i] + c; c = (c && x == 0) ? 1 : 0; r.w[i] = x; } }
    r.norm(); return r;
  }
  bool top_bit() const { return (w[(Bits - 1) >> 6] >> ((Bits - 1) & 63)) & 1ULL; }
  uint64_t bit(int64_t i) const { return (i >= 0 && i < static_cast<int64_t>(Bits)) ? ((w[i >> 6] >> (i & 63)) & 1ULL) : 0ULL; }
  template <unsigned B2> Wide<B2> resize(bool sign) const {
    if constexpr (B2 == Bits) { return *this; } else {
      Wide<B2> r; constexpr unsigned n = (Words < Wide<B2>::Words) ? Words : Wide<B2>::Words;
      for (unsigned i = 0; i < n; ++i) r.w[i] = w[i];
      if constexpr (B2 > Bits) {
        if (sign && top_bit()) { unsigned wi = Bits >> 6; const unsigned off = Bits & 63u; if (off) { r.w[wi] |= ~0ULL << off; ++wi; } for (; wi < Wide<B2>::Words; ++wi) r.w[wi] = ~0ULL; }
      }
      r.norm(); return r;
    }
  }
  friend Wide operator&(const Wide& a, const Wide& b) { Wide r;
#if defined(__AVX2__)
    for (unsigned i = 0; i < VW; i += 4) _mm256_store_si256(reinterpret_cast<__m256i*>(r.w + i), _mm256_and_si256(_mm256_load_si256(reinterpret_cast<const __m256i*>(a.w + i)), _mm256_load_si256(reinterpret_cast<const __m256i*>(b.w + i))));
#else
    for (unsigned i = 0; i < Words; ++i) r.w[i] = a.w[i] & b.w[i];
#endif
    return r; }
  friend Wide operator|(const Wide& a, const Wide& b) { Wide r;
#if defined(__AVX2__)
    for (unsigned i = 0; i < VW; i += 4) _mm256_store_si256(reinterpret_cast<__m256i*>(r.w + i), _mm256_or_si256(_mm256_load_si256(reinterpret_cast<const __m256i*>(a.w + i)), _mm256_load_si256(reinterpret_cast<const __m256i*>(b.w + i))));
#else
    for (unsigned i = 0; i < Words; ++i) r.w[i] = a.w[i] | b.w[i];
#endif
    return r; }
  friend Wide operator^(const Wide& a, const Wide& b) { Wide r;
#if defined(__AVX2__)
    for (unsigned i = 0; i < VW; i += 4) _mm256_store_si256(reinterpret_cast<__m256i*>(r.w + i), _mm256_xor_si256(_mm256_load_si256(reinterpret_cast<const __m256i*>(a.w + i)), _mm256_load_si256(reinterpret_cast<const __m256i*>(b.w + i))));
#else
    for (unsigned i = 0; i < Words; ++i) r.w[i] = a.w[i] ^ b.w[i];
#endif
    return r; }
  friend Wide operator~(const Wide& a) { Wide r; for (unsigned i = 0; i < Words; ++i) r.w[i] = ~a.w[i]; r.norm(); return r; }
  friend bool operator==(const Wide& a, const Wide& b) {
#if defined(__AVX2__)
    __m256i acc = _mm256_setzero_si256();
    for (unsigned i = 0; i < VW; i += 4) acc = _mm256_or_si256(acc, _mm256_xor_si256(_mm256_load_si256(reinterpret_cast<const __m256i*>(a.w + i)), _mm256_load_si256(reinterpret_cast<const __m256i*>(b.w + i))));
    return _mm256_testz_si256(acc, acc) != 0;
#else
    uint64_t d = 0; for (unsigned i = 0; i < Words; ++i) d |= a.w[i] ^ b.w[i]; return d == 0;
#endif
  }
  bool any() const {
#if defined(__AVX2__)
    __m256i acc = _mm256_setzero_si256();
    for (unsigned i = 0; i < VW; i += 4) acc = _mm256_or_si256(acc, _mm256_load_si256(reinterpret_cast<const __m256i*>(w + i)));
    return _mm256_testz_si256(acc, acc) == 0;
#else
    uint64_t d = 0; for (unsigned i = 0; i < Words; ++i) d |= w[i]; return d != 0;
#endif
  }
  bool all() const { return *this == ones(); }
  unsigned parity() const { uint64_t x = 0; for (unsigned i = 0; i < Words; ++i) x ^= w[i]; return static_cast<unsigned>(std::popcount(x) & 1); }
  unsigned popcnt() const { unsigned c = 0; for (unsigned i = 0; i < Words; ++i) c += static_cast<unsigned>(std::popcount(w[i])); return c; }
)RT";
        o += R"RT(
  friend Wide operator+(const Wide& a, const Wide& b) { Wide r; uint64_t c = 0; for (unsigned i = 0; i < Words; ++i) { const uint64_t x = a.w[i], s = x + b.w[i]; const uint64_t c1 = s < x; const uint64_t t = s + c; const uint64_t c2 = t < s; r.w[i] = t; c = c1 | c2; } r.norm(); return r; }
  friend Wide operator-(const Wide& a, const Wide& b) { Wide r; uint64_t br = 0; for (unsigned i = 0; i < Words; ++i) { const uint64_t x = a.w[i], y = b.w[i]; const uint64_t d = x - y; const uint64_t b1 = x < y; const uint64_t t = d - br; const uint64_t b2 = d < br; r.w[i] = t; br = b1 | b2; } r.norm(); return r; }
  friend Wide operator-(const Wide& a) { return Wide() - a; }
  friend Wide operator*(const Wide& a, const Wide& b) {
    Wide r;
    for (unsigned i = 0; i < Words; ++i) { uint64_t carry = 0;
      for (unsigned j = 0; i + j < Words; ++j) { uint64_t hi; const uint64_t lo = mul64(a.w[i], b.w[j], hi);
        const uint64_t t = r.w[i + j] + lo; const uint64_t c1 = t < lo; const uint64_t t2 = t + carry; const uint64_t c2 = t2 < t; r.w[i + j] = t2; carry = hi + c1 + c2; } }
    r.norm(); return r; }
  Wide shl(uint64_t s) const { if (s >= Bits) return Wide(); Wide r; const unsigned ws = static_cast<unsigned>(s >> 6), bs = static_cast<unsigned>(s & 63);
    for (unsigned i = ws; i < Words; ++i) { uint64_t v = w[i - ws] << bs; if (bs && i > ws) v |= w[i - ws - 1] >> (64 - bs); r.w[i] = v; } r.norm(); return r; }
  Wide shr(uint64_t s) const { if (s >= Bits) return Wide(); Wide r; const unsigned ws = static_cast<unsigned>(s >> 6), bs = static_cast<unsigned>(s & 63);
    for (unsigned i = 0; i + ws < Words; ++i) { uint64_t v = w[i + ws] >> bs; if (bs && i + ws + 1 < Words) v |= w[i + ws + 1] << (64 - bs); r.w[i] = v; } return r; }
  Wide sar(uint64_t s) const { const bool neg = top_bit(); if (s >= Bits) return neg ? ones() : Wide(); Wide r = shr(s); if (neg && s > 0) r = r | ones().shl(Bits - s); return r; }
  bool ult(const Wide& b) const { for (unsigned i = Words; i-- > 0;) if (w[i] != b.w[i]) return w[i] < b.w[i]; return false; }
  bool ule(const Wide& b) const { return !b.ult(*this); }
  bool ugt(const Wide& b) const { return b.ult(*this); }
  bool uge(const Wide& b) const { return !ult(b); }
  bool slt(const Wide& b) const { const bool sa = top_bit(), sb = b.top_bit(); if (sa != sb) return sa; return ult(b); }
  bool sle(const Wide& b) const { return !b.slt(*this); }
  bool sgt(const Wide& b) const { return b.slt(*this); }
  bool sge(const Wide& b) const { return !slt(b); }
  Wide udiv(const Wide& b) const { if (!b.any()) return Wide(); Wide q, r; for (unsigned i = Bits; i-- > 0;) { r = r.shl(1); r.w[0] |= bit(i); if (!r.ult(b)) { r = r - b; q.w[i >> 6] |= 1ULL << (i & 63); } } return q; }
  Wide umod(const Wide& b) const { if (!b.any()) return Wide(); Wide r; for (unsigned i = Bits; i-- > 0;) { r = r.shl(1); r.w[0] |= bit(i); if (!r.ult(b)) r = r - b; } return r; }
  Wide sdiv(const Wide& b) const { if (!b.any()) return Wide(); const bool na = top_bit(), nb = b.top_bit(); const Wide q = (na ? -*this : *this).udiv(nb ? -b : b); return (na != nb) ? -q : q; }
  Wide smod(const Wide& b) const { if (!b.any()) return Wide(); const bool na = top_bit(), nb = b.top_bit(); const Wide r = (na ? -*this : *this).umod(nb ? -b : b); return na ? -r : r; }
  uint64_t get64(int64_t pos) const { if (pos < 0 || pos >= static_cast<int64_t>(Bits)) return 0; const unsigned wi = static_cast<unsigned>(pos >> 6), off = static_cast<unsigned>(pos & 63); uint64_t v = w[wi] >> off; if (off && wi + 1 < Words) v |= w[wi + 1] << (64 - off); return v; }
  uint64_t extract_u64(int64_t lo, unsigned width) const { const uint64_t v = get64(lo); return width >= 64 ? v : (v & ((1ULL << width) - 1ULL)); }
  template <unsigned OB> Wide<OB> extract(int64_t lo) const { Wide<OB> r; for (unsigned k = 0; k < Wide<OB>::Words; ++k) r.w[k] = get64(lo + 64 * static_cast<int64_t>(k)); r.norm(); return r; }
  Wide put_bits(int64_t lo, unsigned width, uint64_t v) const { Wide r = *this; if (lo < 0 || lo >= static_cast<int64_t>(Bits)) return r;
    const unsigned wi = static_cast<unsigned>(lo >> 6), off = static_cast<unsigned>(lo & 63); const uint64_t m = width >= 64 ? ~0ULL : ((1ULL << width) - 1ULL); v &= m;
    r.w[wi] = (r.w[wi] & ~(m << off)) | (v << off);
    if (off && wi + 1 < Words) { const uint64_t hm = m >> (64 - off); r.w[wi + 1] = (r.w[wi + 1] & ~hm) | (v >> (64 - off)); }
    r.norm(); return r; }
  void set_bits(int64_t lo, unsigned width, uint64_t v) { if (lo < 0 || lo >= static_cast<int64_t>(Bits)) return;
    const unsigned wi = static_cast<unsigned>(lo >> 6), off = static_cast<unsigned>(lo & 63); const uint64_t m = width >= 64 ? ~0ULL : ((1ULL << width) - 1ULL); v &= m;
    w[wi] = (w[wi] & ~(m << off)) | (v << off);
    if (off && wi + 1 < Words) { const uint64_t hm = m >> (64 - off); w[wi + 1] = (w[wi + 1] & ~hm) | (v >> (64 - off)); }
    norm(); }
  void set_u64(int64_t lo, unsigned width, uint64_t v) { set_bits(lo, width, v); }
  template <unsigned B> void set_wide(int64_t lo, const Wide<B>& v) { for (unsigned k = 0; k < Wide<B>::Words; ++k) { const unsigned wd = (k + 1 < Wide<B>::Words) ? 64u : (B - 64u * k); set_bits(lo + 64 * static_cast<int64_t>(k), wd, v.w[k]); } }
  Wide put_u64(int64_t lo, unsigned width, uint64_t v) const { return put_bits(lo, width, v); }
  template <unsigned B> Wide put_wide(int64_t lo, const Wide<B>& v) const { Wide r = *this; for (unsigned k = 0; k < Wide<B>::Words; ++k) { const unsigned wd = (k + 1 < Wide<B>::Words) ? 64u : (B - 64u * k); r = r.put_bits(lo + 64 * static_cast<int64_t>(k), wd, v.w[k]); } return r; }
};
template <unsigned T> inline Wide<T> rep_u64(uint64_t v, unsigned w, uint64_t n) { Wide<T> r; for (uint64_t i = 0; i < n; ++i) r = r.put_bits(static_cast<int64_t>(i * w), w, v); return r; }
template <unsigned T, unsigned B> inline Wide<T> rep_wide(const Wide<B>& v, uint64_t n) { Wide<T> r; for (uint64_t i = 0; i < n; ++i) r = r.put_wide(static_cast<int64_t>(i * B), v); return r; }
template <unsigned W> inline Wide<W> vsim_stream_rl(const Wide<W>& src, uint32_t slice_w) {
  if (slice_w == 0u || slice_w >= W) return src;
  Wide<W> out;
  for (uint32_t src_lo = 0u; src_lo < W;) {
    const uint32_t chunk = (slice_w < W - src_lo) ? slice_w : (W - src_lo);
    const uint32_t dst_lo = W - src_lo - chunk;
    for (uint32_t done = 0u; done < chunk; done += 64u) {
      const uint32_t sub = (64u < chunk - done) ? 64u : (chunk - done);
      out.set_bits(static_cast<int64_t>(dst_lo + done), sub, src.extract_u64(static_cast<int64_t>(src_lo + done), sub));
    }
    src_lo += chunk;
  }
  return out;
}
}
)RT";
    }

    std::string assemble(const std::string& cls) {
        const bool mt = parts_.size() >= 2;
        std::string o;
        o += "// Generated by velosim_cc (direct C++26 RTL compiler). Do not edit.\n#pragma once\n";
        o += "#include <array>\n#include <bit>\n#include <cmath>\n#include <cstddef>\n#include <cstdint>\n#include <vector>\n";
        if (any_oop_ || any_container_ || use_coro_) o += "#include <algorithm>\n#include <deque>\n#include <map>\n#include <set>\n#include <memory>\n#include <numeric>\n#include <utility>\n";
        if (method_fork_site_) o+="#include <functional>\n#include <utility>\n";
        if (mt) o += "#include <atomic>\n#include <mutex>\n#include <thread>\n#if defined(__x86_64__) || defined(_M_X64)\n#include <xmmintrin.h>\n#endif\n";
        o += "\n";
        if (!random_classes_.empty()) o += "#include <sstream>\n#include <locale>\n";
        if (compat()) o += "#include \"velosim_verilated.hpp\"\n\n";
        o += "namespace vsim_rt {\n";
        o += "static inline constexpr int64_t vsim_sext_c(uint64_t v, unsigned w) { return (w == 0u || w >= 64u) ? static_cast<int64_t>(v) : static_cast<int64_t>(v << (64u - w)) >> (64u - w); }\n";
        o += "struct Nba { uint32_t idx; uint64_t mask; uint64_t val; };\n";
        o += "}\n";
        if (any_wide_) emit_wide_runtime(o);
        const size_t wide_insert_pos = o.size();
        o += "\n";
        o += "struct " + cls + " {\n";
        if (any_oop_) o += "  static inline thread_local " + cls + "* _g_top = nullptr;\n";
        const std::string bind_owner = any_oop_ ? "    _Owner _owner(this);\n" : "";
        // Restore the caller after nested host evaluations. Worker threads
        // enter independently and must see the same owning model.
        if (any_oop_) o += "  struct _Owner { " + cls + "* prev = _g_top; explicit _Owner(" + cls +
            "* now) { _g_top = now; } ~_Owner() { _g_top = prev; } };\n";
        // Preserve the handle's lifetime for the enclosing full expression.
        // Route a failed dereference through normal model termination.
        if (any_oop_) {
            o += "  template<class H> const H& _checked_instance(const H& h, const char* file, unsigned line) {\n"
                 "    if (!h) {\n"
                 "      std::fprintf(stderr, \"%%Error: %s:%u: Null pointer dereferenced\\nAborting...\\n\", file, line);\n"
                 "      _record_task(true, true);\n"
                 "    }\n"
                 "    return h;\n"
                 "  }\n";
        }
        o += "  using Nba = vsim_rt::Nba;\n";
        o += "  static inline int64_t vsim_sext(uint64_t v, unsigned w) { return vsim_rt::vsim_sext_c(v, w); }\n";
        o += "  static inline uint64_t vsim_shl(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : (a << s); }\n";
        o += "  static inline uint64_t vsim_shr(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : (a >> s); }\n";
        o += "  static inline int64_t vsim_sar(int64_t a, uint64_t s) { return a >> (s >= 63u ? 63u : s); }\n";
        o += "  static inline uint64_t vsim_udiv(uint64_t a, uint64_t b) { return b == 0 ? 0ULL : a / b; }\n";
        o += "  static inline uint64_t vsim_umod(uint64_t a, uint64_t b) { return b == 0 ? 0ULL : a % b; }\n";
        // The SV result wraps at the destination width. Native signed
        // division of INT64_MIN by -1 instead has undefined behavior.
        o += "  static inline int64_t vsim_sdiv(int64_t a, int64_t b) { return b == 0 ? 0 : (a == INT64_MIN && b == -1) ? a : a / b; }\n";
        o += R"CPP(  // Exponentiation by squaring modulo 2^BW. Wide multiplication
  // normalizes each product. Unsigned scalar overflow preserves the low bits.
  template<unsigned BW, unsigned EW, class Base, class Exponent>
  static Base vsim_pow(Base base, const Exponent& exp, bool bs, bool es) {
    auto bit = [&](unsigned i) {
      if constexpr (EW > 64) return exp.bit(i) != 0;
      else return ((static_cast<uint64_t>(exp) >> i) & 1u) != 0;
    };
    Base one, minus;
    if constexpr (BW > 64) { one = Base::from_u64(1); minus = Base::ones(); }
    else { one = 1; minus = static_cast<Base>(~0ULL >> (64 - BW)); }
    if (es && bit(EW - 1)) {
      if (bs && base == minus) return bit(0) ? minus : one;
      if (base == one) return one;
      return Base{}; // Other reciprocals truncate to zero in two-state mode.
    }
    unsigned used = EW;
    while (used && !bit(used - 1)) --used;
    Base result = one;
    for (unsigned i = 0; i < used; ++i) {
      if (bit(i)) result = result * base;
      if (i + 1 < used) base = base * base;
    }
    return result;
  }
)CPP";
        o += "  static inline int64_t vsim_smod(int64_t a, int64_t b) { return (b == 0 || (a == INT64_MIN && b == -1)) ? 0 : a % b; }\n";
        o += "  static inline uint64_t vsim_bit(uint64_t v, int64_t i) { return (i >= 0 && i < 64) ? ((v >> i) & 1u) : 0ULL; }\n";
        // Consume even the words discarded by context truncation. Keeping
        // only destination bits avoids building a wide intermediate value.
        if (compat()) o+=R"RT(  template<class Dest, unsigned Bits, unsigned Count, unsigned Step, unsigned Bit>
  static Dest vsim_draw_cat() {
    Dest result{};
    for (unsigned i=0;i<Count;++i) {
      const auto word=vsim_rt::sv_rand();
      const unsigned pos=i*Step;
      if (pos>=Bits) continue;
      const uint64_t part=Step==1 ? vsim_bit(word,Bit) : word & 0xffffffffULL;
      if constexpr (Bits<=64) result|=part<<pos;
      else result.set_bits(pos,Step,part);
    }
    if constexpr (Bits<64) result&=(uint64_t{1}<<Bits)-1;
    return result;
  }
)RT";
        o += "  static inline unsigned vsim_par(uint64_t v) { return static_cast<unsigned>(std::popcount(v) & 1); }\n";
        o += "  static inline uint64_t vsim_rep(uint64_t b, unsigned w, uint64_t n) { uint64_t r = 0; for (uint64_t i = 0; i < n; ++i) r |= (i * w < 64u) ? (b << (i * w)) : 0ULL; return r; }\n";
        o += "  template <unsigned W> static inline uint64_t vsim_stream_rl_u64(uint64_t src, uint32_t sw) { const uint64_t wm = W >= 64u ? ~0ULL : ((1ULL << W) - 1ULL); const uint64_t v = src & wm; if (sw == 0u || sw >= W) return v; uint64_t out = 0ULL; for (uint32_t s = 0u; s < W;) { const uint32_t ch = (sw < W - s) ? sw : (W - s); const uint32_t d = W - s - ch; const uint64_t m = ch >= 64u ? ~0ULL : ((1ULL << ch) - 1ULL); out |= ((v >> s) & m) << d; s += ch; } return out; }\n";
        o += "  template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i - lo); return k < N ? static_cast<uint64_t>(a[k]) : 0ULL; }\n";
        o += "  template <class T> static inline uint64_t vsim_ard(const std::vector<T>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i - lo); return k < a.size() ? static_cast<uint64_t>(a[k]) : 0ULL; }\n";
        o += "  template <class T, size_t N> static inline T vsim_ard_w(const std::array<T, N>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i - lo); return k < N ? a[k] : T{}; }\n";
        o += "  template <class T> static inline T vsim_ard_w(const std::vector<T>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i - lo); return k < a.size() ? a[k] : T{}; }\n";
        if (any_oop_ || any_container_) {
            o += "  template <class C> static inline typename C::value_type vsim_seq_rd(const C& c, int64_t i) { return (i >= 0 && static_cast<size_t>(i) < c.size()) ? c[static_cast<size_t>(i)] : typename C::value_type{}; }\n";
            o += R"CPP(  template<bool Queue, class C, class V>
  static void vsim_seq_wr(C& c, int64_t i, const V& v) {
    if (i<0) return;
    if (uint64_t(i)<c.size()) c[i]=v;
    else if constexpr (Queue) { if (uint64_t(i)==c.size()) c.push_back(v); }
  }
)CPP";
            o += R"CPP(  template<class C> static auto* vsim_outer_row(C& c, uint64_t i) {
    return i<c.size() ? &c[i] : nullptr;
  }
  template<class C, class K> static auto* vsim_lookup_row(C& c, const K& key) {
    auto it=c.find(key);
    return it==c.end() ? nullptr : &it->second;
  }
)CPP";
            // Validate both indices before appending to either queue.
            o += R"CPP(  template<bool OuterQueue, bool InnerQueue, class C, class Value>
  static void vsim_row_wr(C& c, int64_t i, int64_t j, Value value) {
    if (i<0 || j<0 || uint64_t(i)>c.size()) return;
    if (uint64_t(i)==c.size()) {
      if constexpr (!OuterQueue) return;
      else {
        using Row=typename C::value_type;
        if constexpr (InnerQueue) { if (j!=0) return; }
        else if constexpr (requires { std::tuple_size<Row>::value; }) {
          if (uint64_t(j)>=std::tuple_size<Row>::value) return;
        } else return; // Empty dynamic rows have no valid slot.
        c.emplace_back();
      }
    }
    auto& row = c[i];
    if (uint64_t(j)<row.size()) row[j]=value;
    else if constexpr (InnerQueue) { if (uint64_t(j)==row.size()) row.push_back(value); }
  }
)CPP";
            o += "  template <class C> static inline void vsim_seq_erase(C& c, int64_t i) { if (i >= 0 && static_cast<size_t>(i) < c.size()) c.erase(c.begin() + i); }\n";
            o += "  template <class C, class V> static inline void vsim_seq_insert(C& c, int64_t i, const V& v) { if (i >= 0 && static_cast<size_t>(i) <= c.size()) c.insert(c.begin() + i, v); }\n";
            o += "  template <class C> static inline typename C::value_type vsim_q_pop_back(C& c) { if (c.empty()) return {}; auto v = c.back(); c.pop_back(); return v; }\n";
            o += "  template <class C> static inline typename C::value_type vsim_q_pop_front(C& c) { if (c.empty()) return {}; auto v = c.front(); c.pop_front(); return v; }\n";
            o += R"CPP(  // Intersect an inclusive signed range with existing indices.
  // Adding one after clipping keeps even INT64_MAX safe.
  template<class C>
  static std::deque<typename C::value_type> vsim_q_slice(const C& q, int64_t low, int64_t high) {
    low = std::max<int64_t>(0, low);
    high = std::min<int64_t>(high, static_cast<int64_t>(q.size()) - 1);
    if (low > high) return {};
    return {q.begin() + low, q.begin() + (high + 1)};
  }
  template<class C>
  static void vsim_q_store(C& q, int64_t low, int64_t high, const std::deque<typename C::value_type>& src) {
    low = std::max<int64_t>(0, low);
    high = std::min<int64_t>(high, static_cast<int64_t>(q.size()) - 1);
    if (low > high) return;
    const auto count = std::min<size_t>(src.size(), static_cast<size_t>(high - low + 1));
    for (size_t i = 0; i < count; ++i) q[static_cast<size_t>(low) + i] = src[i];
  }
)CPP";
            // Centralize the queue invariant in storage. All mutation sites
            // (including indexed append, assignment patterns and locator
            // results) must retain the first Limit entries. An argument
            // is evaluated even if the queue ultimately drops its value.
            if (std::any_of(arrs_.begin(), arrs_.end(), [](const auto& a) { return a->queue_limit != 0; }))
                o += R"CPP(  template<class T, size_t Limit>
  class VsimBoundedQueue {
    static_assert(Limit > 0);
    std::deque<T> data;
    void trim() { if (data.size() > Limit) data.resize(Limit); }
  public:
    using value_type = T;
    size_t size() const { return data.size(); }
    bool empty() const { return data.empty(); }
    auto begin() { return data.begin(); }
    auto end() { return data.end(); }
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
    T& operator[](size_t i) { return data[i]; }
    const T& operator[](size_t i) const { return data[i]; }
    const T& front() const { return data.front(); }
    const T& back() const { return data.back(); }
    void clear() { data.clear(); }
    void erase(typename std::deque<T>::iterator pos) { data.erase(pos); }
    void pop_back() { data.pop_back(); }
    void pop_front() { data.pop_front(); }
    void push_back(const T& value) { if (size() < Limit) data.push_back(value); }
    void push_front(const T& value) { data.push_front(value); trim(); }
    void insert(typename std::deque<T>::iterator pos, const T& value) {
      if (pos != end() || size() < Limit) { data.insert(pos, value); trim(); }
    }
    void assign(size_t n, const T& value) { data.assign(std::min(n, Limit), value); }
    template<class Iter> requires (!std::is_integral_v<Iter>)
    void assign(Iter first, Iter last) {
      std::deque<T> next;
      for (; first != last && next.size() < Limit; ++first) next.push_back(*first);
      data.swap(next);
    }
    VsimBoundedQueue& operator=(const std::deque<T>& values) {
      assign(values.begin(), values.end()); return *this;
    }
    VsimBoundedQueue& operator=(std::deque<T>&& values) {
      data = std::move(values); trim(); return *this;
    }
    // A read conversion cannot provide an unbounded mutable alias.
    operator const std::deque<T>&() const { return data; }
  };
)CPP";
            // Keep the fallback outside the ordered entries. clear() implements
            // delete(), which removes keys without changing the default. Whole
            // array replacement copies both. Equality compares entries only.
            o += R"CPP(  template <class K, bool Signed> struct VsimOrder {
    bool operator()(const K& x, const K& y) const {
      if constexpr (requires { x.ult(y); }) return Signed ? x.slt(y) : x.ult(y);
      else return std::less<K>{}(x, y);
    }
  };
  template <class K, class T, bool Signed = false>
  struct VsimMap final : std::map<K, T, VsimOrder<K, Signed>> {
    T fallback{};
    T& operator[](const K& key) { return this->try_emplace(key, fallback).first->second; }
    bool operator==(const VsimMap& rhs) const {
      using Entries = std::map<K, T, VsimOrder<K, Signed>>;
      return static_cast<const Entries&>(*this) == static_cast<const Entries&>(rhs);
    }
  };
  // Compare complete elements, even when the result contains only keys.
  // Preserve the first key in source iteration order for each value.
  template <bool Indices, class C, class D> static void vsim_distinct(const C& src, D& dst) {
    D result;
    using E = typename D::value_type;
    using T = typename C::mapped_type;
    std::set<T, VsimOrder<T,false>> seen;
    for (const auto& [key,value] : src) {
      if (!seen.insert(value).second) continue;
      if constexpr (Indices) result.push_back(static_cast<E>(key));
      else result.push_back(static_cast<E>(value));
    }
    dst = std::move(result);
  }
  // Entries are sorted by the concatenation of two unsigned keys.
  // Seek past each owner without incrementing a maximal key. Reads
  // never use operator[] because a missing row must remain absent.
  template <class M> static uint32_t vsim_owner_count(const M& map) {
    uint32_t count = 0;
    for (auto it = map.begin(); it != map.end(); it = map.upper_bound(it->first | 0xffffffffULL))
      ++count;
    return count;
  }
  template <bool Exists, class M> static uint32_t vsim_cell_count(const M& map, uint32_t owner) {
    uint32_t count = 0;
    auto it = map.lower_bound(static_cast<uint64_t>(owner) << 32);
    for (; it != map.end() && (it->first >> 32) == owner; ++it) {
      if constexpr (Exists) return 1;
      ++count;
    }
    return count;
  }
  template <class M> static inline typename M::mapped_type vsim_sparse_rd(
      const M& map, uint64_t key, const char* file, unsigned line) {
    auto it = map.find(key);
    if (it != map.end()) return it->second;
    std::fprintf(stderr, "%%Warning-VSIM_ASSOC_MISSING: %s:%u: owner=%u cell=%u\n",
                 file, line, static_cast<unsigned>(key >> 32), static_cast<unsigned>(key & 0xffffffffULL));
    return map.fallback;
  }
  template <class M, class K> static inline typename M::mapped_type vsim_map_rd(const M& m, const K& k) {
    auto it = m.find(k);
    return it != m.end() ? it->second : m.fallback;
  }
)CPP";
            o += "  template <class T> static inline void vsim_dyn_resize_copy(std::vector<T>& dst, int64_t n, const std::vector<T>& src) { size_t sz = n > 0 ? static_cast<size_t>(n) : 0; std::vector<T> tmp(sz); size_t cp = std::min(sz, src.size()); for (size_t i = 0; i < cp; ++i) tmp[i] = src[i]; dst = std::move(tmp); }\n";
            o += "  template <class T, size_t N> static inline void vsim_dyn_resize_copy(std::vector<T>& dst, int64_t n, const std::array<T, N>& src) { size_t sz = n > 0 ? static_cast<size_t>(n) : 0; std::vector<T> tmp(sz); size_t cp = std::min(sz, N); for (size_t i = 0; i < cp; ++i) tmp[i] = src[i]; dst = std::move(tmp); }\n";
            o += "  template <class C> static inline void vsim_seq_unique(C& c) { std::sort(c.begin(), c.end()); c.erase(std::unique(c.begin(), c.end()), c.end()); }\n";
            o += "  template <class X> static inline uint64_t vsim_seq_val(const X& x) { if constexpr (requires { x.second; }) return static_cast<uint64_t>(x.second); else return static_cast<uint64_t>(x); }\n\n";
            o += "  template <class C> static inline uint64_t vsim_seq_sum(const C& c) { return std::accumulate(c.begin(), c.end(), 0ULL, [](uint64_t a, const auto& x) { return a + vsim_seq_val(x); }); }\n";
            o += "  template <class C> static inline uint64_t vsim_seq_product(const C& c) { return c.empty() ? 0ULL : std::accumulate(c.begin(), c.end(), 1ULL, [](uint64_t a, const auto& x) { return a * vsim_seq_val(x); }); }\n";
            o += "  template <class C> static inline uint64_t vsim_seq_min(const C& c) { if (c.empty()) return 0ULL; uint64_t m = vsim_seq_val(*c.begin()); for (const auto& x : c) m = std::min(m, vsim_seq_val(x)); return m; }\n";
            o += "  template <class C> static inline uint64_t vsim_seq_max(const C& c) { if (c.empty()) return 0ULL; uint64_t m = vsim_seq_val(*c.begin()); for (const auto& x : c) m = std::max(m, vsim_seq_val(x)); return m; }\n";
            o += "  template <class C> static inline uint64_t vsim_seq_or(const C& c) { return std::accumulate(c.begin(), c.end(), 0ULL, [](uint64_t a, const auto& x) { return a | vsim_seq_val(x); }); }\n";
            o += "  template <class C> static inline uint64_t vsim_seq_and(const C& c) { return c.empty() ? 0ULL : std::accumulate(c.begin(), c.end(), ~0ULL, [](uint64_t a, const auto& x) { return a & vsim_seq_val(x); }); }\n";
            o += "  template <class C> static inline uint64_t vsim_seq_xor(const C& c) { return std::accumulate(c.begin(), c.end(), 0ULL, [](uint64_t a, const auto& x) { return a ^ vsim_seq_val(x); }); }\n";
            o += "  static inline uint64_t vsim_str_len(uint64_t v) { uint64_t n = 0; for (int i = 0; i < 8; ++i) if ((v >> (i * 8)) & 0xffu) ++n; return n; }\n";
            o += "  static inline uint64_t vsim_str_getc(uint64_t v, int64_t idx) { uint64_t len = vsim_str_len(v); if (idx < 0 || static_cast<uint64_t>(idx) >= len) return 0; return (v >> ((len - 1 - static_cast<uint64_t>(idx)) * 8)) & 0xffu; }\n";
        }
        if (!classes_.empty()) {
            if (!random_classes_.empty())
                o += "  std::mt19937_64 _object_seeds{0x9e3779b97f4a7c15ULL};\n";
            if (!graph_draws_.empty()) o += graph_solver();
            if (emit_pins_) o += pin_solver();
            o += "\n  // ---- SV classes ----\n";
            std::vector<Cls*> sorted;
            std::unordered_set<const Cls*> emitted;
            std::function<void(Cls*)> emit_ord = [&](Cls* c) {
                if (!c || emitted.count(c)) return;
                emitted.insert(c);
                if (c->base) emit_ord(c->base);
                for (Cls* parent : c->interfaces) emit_ord(parent);
                sorted.push_back(c);
            };
            for (auto& c : classes_) emit_ord(c.get());
            for (Cls* c : sorted) o += "  struct " + c->cpp + ";\n";
            if (use_coro_) o += coro_dyn_scope_defs();
            for (Cls* c : sorted) {
                const auto begin_class=o.size();
                o += "  struct " + c->cpp;
                if (!c->is_interface)
                    o += c->base ? " : public " + c->base->cpp : " : public std::enable_shared_from_this<" + c->cpp + ">";
                bool first = c->is_interface;
                for (Cls* parent : c->interfaces) {
                    o += std::string(first ? " : " : ", ") + "public virtual " + parent->cpp;
                    first = false;
                }
                o += " {\n";
                o += "    virtual ~" + c->cpp + "() = default;\n";
                if (c->is_interface) {
                    for (Fn* m : c->methods) o += m->code;
                    o += "  };\n";
                    continue;
                }
                if (c->is_process || c->is_semaphore || c->is_mailbox) {
                    const std::string sched_arg = use_coro_ ? "&_g_top->_coro_sched" : "nullptr";
                    if (c->is_process) {
                        o += random_members(c);
                        o += "    virtual void m_pre_randomize() {}\n"
                             "    virtual void m_post_randomize() {}\n";
                        if (compat()) {
                            o += "    std::shared_ptr<vsim_rt::VProc> _vproc;\n"
                                 "    static std::shared_ptr<" + c->cpp + "> m_self() { return _g_top->_process_self(\"<builtin>\", 0); }\n"
                                 "    uint64_t m_status() const { return _vproc ? static_cast<uint64_t>(_vproc->state) : static_cast<uint64_t>(vsim_rt::VProc::RUNNING); }\n"
                                 "    uint64_t m_kill() { if (_vproc) _vproc->kill_tree(); return 0ULL; }\n"
                                 "    uint64_t m_suspend() { if (_vproc) _vproc->suspend(); return 0ULL; }\n"
                                 "    uint64_t m_resume() { if (_vproc) _vproc->resume(); return 0ULL; }\n";
                            if (use_coro_) {
                                o += "    vsim_rt::VCoro m_await(std::shared_ptr<vsim_rt::VProc> _proc) { if (_vproc) co_await _vproc->await_done(_proc); co_return; }\n";
                            }
                        }
                        o += "    uint64_t m_srandom(uint64_t seed) { _rng.seed(static_cast<uint32_t>(seed)); return 0ULL; }\n"
                             "    std::string m_get_randstate() const { return _save_random(); }\n"
                             "    uint64_t m_set_randstate(const std::string& state) { _restore_random(state); return 0ULL; }\n"
                             "    void __sv_finit() {}\n"
                             "    void __sv_new() {}\n";
                    } else if (c->is_semaphore) {
                        if (compat()) {
                            o += "    vsim_rt::VSemaphore _sem;\n"
                                 "    void __sv_new(uint64_t keyCount = 0) { _sem.init(static_cast<int32_t>(keyCount)); }\n"
                                 "    uint64_t m_put(uint64_t keyCount = 1) { _sem.put(static_cast<int32_t>(keyCount), " + sched_arg + "); return 0ULL; }\n"
                                 "    uint64_t m_try_get(uint64_t keyCount = 1) { return _sem.try_get(static_cast<int32_t>(keyCount)) ? 1ULL : 0ULL; }\n";
                            if (use_coro_) {
                                o += "    vsim_rt::VCoro m_get(std::shared_ptr<vsim_rt::VProc> _proc, uint64_t keyCount = 1) { co_await _sem.get(_proc, static_cast<int32_t>(keyCount)); co_return; }\n";
                            }
                        }
                        o += "    void __sv_finit() {}\n";
                    } else if (c->is_mailbox) {
                        if (compat()) {
                            o += "    using _MbElem = " + c->mb_elem_cpp + ";\n"
                                 "    vsim_rt::VMailbox<_MbElem> _mb;\n"
                                 "    void __sv_new(uint64_t bound = 0) { _mb.init(static_cast<int32_t>(bound)); }\n"
                                 "    uint64_t m_num() const { return static_cast<uint64_t>(_mb.num()); }\n"
                                 "    uint64_t m_try_put(_MbElem msg) { return _mb.try_put(std::move(msg), " + sched_arg + ") ? 1ULL : 0ULL; }\n"
                                 "    uint64_t m_try_get(_MbElem& msg) { return _mb.try_get(msg, " + sched_arg + ") ? 1ULL : 0ULL; }\n"
                                 "    uint64_t m_try_peek(_MbElem& msg) const { return _mb.try_peek(msg) ? 1ULL : 0ULL; }\n";
                            if (use_coro_) {
                                o += "    vsim_rt::VCoro m_put(std::shared_ptr<vsim_rt::VProc> _proc, _MbElem msg) { co_await _mb.put(_proc, std::move(msg), &_g_top->_coro_sched); co_return; }\n"
                                     "    vsim_rt::VCoro m_get(std::shared_ptr<vsim_rt::VProc> _proc, _MbElem& msg) { co_await _mb.get(_proc, msg, &_g_top->_coro_sched, false); co_return; }\n"
                                     "    vsim_rt::VCoro m_peek(std::shared_ptr<vsim_rt::VProc> _proc, _MbElem& msg) { co_await _mb.get(_proc, msg, &_g_top->_coro_sched, true); co_return; }\n";
                            }
                        }
                        o += "    void __sv_finit() {}\n";
                    }
                    o += "  };\n";
                } else {
                    auto* root = c;
                    while (root->base) root = root->base;
                    if (pattern_roots_.contains(root)) o += integral_pattern_writer(c);
                    if (copy_roots_.contains(root)) {
                        // C++ memberwise copy gives separate data and shared
                        // nested handles. Do not execute SV initializers or new.
                        o += "    virtual std::shared_ptr<" + root->cpp + "> __sv_copy() const" +
                             (c->base ? " override" : "") + " { return std::make_shared<" + c->cpp + ">(*this); }\n";
                    }
                    o += random_members(c);
                    if (!c->base && !c->method_map.count("pre_randomize")) o += "    virtual void m_pre_randomize() {}\n";
                    if (!c->base && !c->method_map.count("post_randomize")) o += "    virtual void m_post_randomize() {}\n";
                    for (Sig* f : c->fields) {
                        if (f->static_prop) continue; // emitted in the model state below
                        const std::string& nm = f->cpp;
                        // Even literal initializers belong to the declaring
                        // class's initialization phase, after its base returns.
                        if (f->vkind == 5) o += "    vsim_rt::VEvent " + nm + ";\n";
                        else if (f->vkind == 3 && f->cls) o += "    std::shared_ptr<" + f->cls->cpp + "> " + nm + ";\n";
                        else if (f->vkind == 2) o += "    std::string " + nm + ";\n";
                        else o += "    " + stype(f->w) + " " + nm + "{};\n";
                    }
                    for (Arr* af : c->arr_fields) {
                        if (af->static_prop) continue; // model-owned, like scalar statics
                        const auto& nm = af->cpp;
                        if (af->akind == 1) o += "    std::vector<" + arr_elem_cpp_type(af) + "> " + nm + ";\n";
                        else if (af->akind == 2) o += "    std::deque<" + arr_elem_cpp_type(af) + "> " + nm + ";\n";
                        else if (af->akind == 3) o += "    " + map_storage(af) + " " + nm + ";\n";
                        else o += "    std::array<" + arr_elem_cpp_type(af) + ", " + std::to_string(std::max<int64_t>(1, af->depth)) + "> " + nm + "{};\n";
                    }
                    for (Fn* m : c->methods) {
                        if (m->generated) o += m->code;
                    }
                    if (use_coro_) {
                        if (auto ch = coro_cls_helpers_.find(c); ch != coro_cls_helpers_.end()) o += ch->second;
                    }
                    o += "    void __sv_finit() {\n";
                    o += c->finit_code + "    }\n";
                    if (!c->ctor) o += "    void __sv_new() {\n" + c->implicit_ctor + "    }\n";
                    o += "  };\n";
                }
                if (!opts_.class_source_prefix.empty()) {
                    // These are the definitions actually included by the model.
                    // Retain ordering, enclosing scope and forward declarations.
                    const auto stem=opts_.class_source_prefix+"__"+c->cpp;
                    if (stem.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos) {
                        unsupported(c->node,"invalid class output name");
                        continue;
                    }
                    const auto filename=stem+".cpp";
                    res_.class_sources.push_back({filename,o.substr(begin_class)});
                    o.resize(begin_class);
                    o+="#include \""+filename+"\"\n";
                }
            }
        } else if (use_coro_) {
            o += coro_dyn_scope_defs();
        }
        o += "\n";
        if (method_fork_site_) {
            if (has_delay_ || wait_processes_ || !conditional_.empty() || direct_fork_)
                unsupported(method_fork_site_,"FORK_FRAME: method children require immediate initials without other fork sites");
            o+=method_child_members();
        }
        if (process_type_) {
            if (use_coro_) {
                o += "  std::shared_ptr<" + process_type_->cpp + "> _process_self(const char* file, unsigned line) {\n"
                     "    auto _ap = vsim_rt::g_active_vproc ? vsim_rt::g_active_vproc->process_owner() : nullptr;\n"
                     "    if (!_ap) {\n"
                     "      std::fprintf(stderr,\"VSIM_PROCESS_CONTEXT %s:%u: no active process\\n\",file,line);\n"
                     "      _record_task(true,true);\n"
                     "      return nullptr;\n"
                     "    }\n"
                     "    if (!_ap->sv_process_handle) {\n"
                     "      auto _h = std::make_shared<" + process_type_->cpp + ">();\n"
                     "      _h->_vproc = _ap;\n"
                     "      _ap->sv_process_handle = _h;\n"
                     "    }\n"
                     "    return std::static_pointer_cast<" + process_type_->cpp + ">(_ap->sv_process_handle);\n"
                     "  }\n";
            } else {
                if (process_site_ && (has_delay_ || wait_processes_ || opts_.threads!=1 || opts_.four_state))
                    unsupported(process_site_,"PROCESS_CONTEXT: expected immediate two-state initial blocks");
                // A previous initial's handle may still exist after its
                // activation unwinds. Never return it to a different caller.
                o += "  std::shared_ptr<"+process_type_->cpp+"> _current;\n"
                     "  std::shared_ptr<"+process_type_->cpp+"> _process_self(const char* file, unsigned line) {\n"
                     "    if (!_current || vsim_rt::active_process_rng!=&_current->_rng) {\n"
                     "      std::fprintf(stderr,\"VSIM_PROCESS_CONTEXT %s:%u: no active initial process\\n\",file,line);\n"
                     "      _record_task(true,true);\n"
                     "    }\n"
                     "    return _current;\n  }\n";
            }
        }
        o += "  // ---- ports ----\n";
        for (Sig* p : top_ports_) {
            if (p->vkind == 2 || p->vkind == 3 || p->vkind == 5) o += "  " + sig_cpp_type(p) + " " + p->cpp + ";\n";
            else o += "  " + stype(p->w) + " " + p->cpp + (p->w > 64 ? "{};\n" : " = 0;\n");
        }
        o += "  // ---- internal state ----\n";
        // Static activation belongs to a declaring specialization in this
        // model. Constructing an instance never reinitializes shared state.
        for (auto& entry:classes_) {
            auto* c=entry.get();
            if (!random_classes_.contains(c)) continue;
            for (auto* f:c->fields)
                if (f->static_prop && f->node->get_field_int("VpiRandType")==2)
                    o+="  bool _rand_enabled_"+f->cpp+" = true;\n";
            if (mode_users_.contains(c) && shared_rules(c))
                o+="  unsigned _shared_rules_"+c->cpp+" = "+std::to_string(shared_rules(c))+"u;\n";
        }
        std::unordered_set<const Sig*> in_struct;
        for (auto& pi : parts_)
            for (Sig* s : pi.nba_sigs)
                if (!s->top_port) in_struct.insert(s);
        for (auto& s : sigs_) {
            if (s->local || in_struct.count(s.get()) || s->top_port) continue;
            if (s->vkind == 5) o += "  vsim_rt::VEvent " + s->cpp + ";\n";
            else if (s->vkind == 3 && s->cls) o += "  std::shared_ptr<" + s->cls->cpp + "> " + s->cpp + ";\n";
            else if (s->vkind == 2) o += "  std::string " + s->cpp + ";\n";
            else o += "  " + stype(s->w) + " " + s->cpp + (s->w > 64 ? "{};\n" : " = 0;\n");
        }
        for (auto& s : sigs_)
            if (s->forced) o += "  uint64_t fz" + std::to_string(s->id) + " = 0, fv" + std::to_string(s->id) + " = 0;\n";
        for (size_t k = 0; k < parts_.size(); ++k) {
            bool any = false;
            for (Sig* s : parts_[k].nba_sigs) any = any || !s->top_port;
            if (any) {
                o += "  struct NbaRegs" + std::to_string(k) + " {\n";
                for (Sig* s : parts_[k].nba_sigs) {
                    if (s->top_port) continue;
                    const std::string base = s->cpp.substr(s->cpp.find('.') + 1);
                    if (s->vkind == 5) o += "    vsim_rt::VEvent " + base + ";\n";
                    else if (s->vkind == 2) o += "    std::string " + base + ";\n";
                    else o += "    " + stype(s->w) + " " + base + (s->w > 64 ? "{};\n" : " = 0;\n");
                }
                o += "  };\n  alignas(32) NbaRegs" + std::to_string(k) + " R" + std::to_string(k) + "{}, N" + std::to_string(k) + "{};\n";
            }
            for (Sig* s : parts_[k].nba_sigs)
                if (s->top_port) o += "  " + (s->vkind == 2 ? std::string("std::string ") + s->shadow + ";\n" : (stype(s->w) + " " + s->shadow + (s->w > 64 ? "{};\n" : " = 0;\n")));
        }
        for (auto& a : arrs_) {
            if (a->function_local || a->block_array || a->cpp.rfind("f_", 0) == 0) continue; // Declared by block or class.
            if (a->akind == 1) {
                o += "  std::vector<" + arr_elem_cpp_type(a.get()) + "> " + a->cpp + ";\n";
                continue;
            }
            if (a->akind == 2) {
                o += "  " + local_storage(a.get()) + " " + a->cpp + ";\n";
                continue;
            }
            if (a->akind == 3) {
                o += "  " + map_storage(a.get()) + " " + a->cpp + ";\n";
                continue;
            }
            if (a->depth <= 65536) o += "  std::array<" + arr_elem_cpp_type(a.get()) + ", " + std::to_string(a->depth) + "> " + a->cpp + "{};\n";
            else o += "  std::vector<" + arr_elem_cpp_type(a.get()) + "> " + a->cpp + ";\n";
            if (a->nba) {
                if (a->ew > 64) o += "  struct NbaW_" + a->cpp + " { uint32_t idx; " + stype(a->ew) + " val; };\n  std::vector<NbaW_" + a->cpp + "> q_" + a->cpp + ";\n";
                else o += "  std::vector<Nba> q_" + a->cpp + ";\n";
            }
        }
        for (const auto& [target, links] : force_links_)
            o += "  int _force_from" + std::to_string(target) + " = -1;\n";
        for (size_t k = 0; k < parts_.size(); ++k) {
            for (size_t i = 0; i < parts_[k].edge_code.size(); ++i) o += "  uint8_t prev_e" + std::to_string(k) + "_" + std::to_string(i) + " = 0;\n";
            for (size_t i = 0; i < parts_[k].chg_code.size(); ++i) o += "  " + parts_[k].chg_types[i] + " prev_c" + std::to_string(k) + "_" + std::to_string(i) + "{};\n";
            o += "  bool _chg" + std::to_string(k) + " = false;\n";
            o += "  bool _dirty" + std::to_string(k) + " = true;\n";
            for (Sig* s : parts_[k].pins) o += "  " + stype(s->w) + " _pin" + std::to_string(k) + "_" + s->cpp + (s->w > 64 ? "{};\n" : " = 0;\n");
            o += "  bool pin_changed" + std::to_string(k) + "() {\n    bool c = _dirty" + std::to_string(k) + ";\n    _dirty" + std::to_string(k) + " = false;\n";
            for (Sig* s : parts_[k].pins) {
                const std::string pn = "_pin" + std::to_string(k) + "_" + s->cpp;
                o += "    if (!(" + pn + " == " + s->cpp + ")) { " + pn + " = " + s->cpp + "; c = true; }\n";
            }
            o += "    return c;\n  }\n";
        }
        o += "  bool _finished = false;\n  bool _aborted = false;\n  uint64_t _sva_pass_count = 0, _sva_fail_count = 0, _sva_cover_count = 0;\n";
        // Only concurrent partitions need synchronization. The scheduler reads
        // failure state after the completion barrier, never mid-dispatch.
        if (mt) o += "  std::mutex _task_mutex;\n";
        o += "  void _record_task(bool failed, bool halt) {\n";
        if (mt) o += "    std::lock_guard<std::mutex> lock(_task_mutex);\n";
        o += "    if (failed) { _aborted = true;";
        if (compat()) o += " _ctx->recordError();";
        o += " }\n    if (halt) {";
        if (startup_edges_) {
            // A blocking clock assignment followed by finish can unwind
            // before the next edge dispatch. Preserve that evidence.
            o += "\n";
            std::set<std::pair<int, bool>> edges;
            for (auto ii : parts_[0].seq)
                for (auto edge : items_[ii]->edge_use) edges.insert(edge);
            for (auto [id, pos] : edges) {
                const auto prev = "prev_e0_" + std::to_string(id);
                const auto& now = parts_[0].edge_code[id];
                o += "    if (" + (pos ? "!" + prev + " && " + now : prev + " && !" + now) +
                     ") _startup_peer_pending = true;\n";
            }
        }
        o += " _finished = true;";
        if (compat()) o += " _ctx->gotFinish(true);";
        o += " throw ModelExit{}; }\n  }\n";
        if ((wait_processes_ || delayed_edges_) && !has_delay_) o += "  bool _startup_peer_pending = false;\n";
        for (int i = 0; i < wait_processes_; ++i)
            o += "  uint64_t _wait_pc" + std::to_string(i) + " = ~0ULL, _wait_n" + std::to_string(i) +
                 " = 0; uint8_t _wait_last" + std::to_string(i) + " = 0;\n";
        o += sva_decl_;
        if (!sva_actions_.empty()) {
            // One reactive NBA batch after all design workers have finished.
            // A design edge need not exist for an assertion clock to fire.
            o += "  bool _sva_pending = false;\n  void _sva_react() {\n    _sva_pending = false;\n";
            for (size_t k = 0; k < parts_.size(); ++k) o += "    snap" + std::to_string(k) + "();\n";
            o += sva_actions_;
            for (size_t k = 0; k < parts_.size(); ++k) o += "    commit" + std::to_string(k) + "();\n";
            for (size_t k = 0; k < parts_.size(); ++k) o += "    eval_comb" + std::to_string(k) + "();\n";
            // Cross-partition consumers are emitted in the serial epilogue.
            if (mt) o += "    eval_epi();\n";
            o += "  }\n";
        }
        if (!sva_tick_.empty()) o += "  void _sva_tick() {\n" + sva_tick_ + "  }\n";
        if (!sva_observe_.empty()) o += "  void _sva_observe() {\n" + sva_observe_ + "  }\n";
        o += "\n";
        // The scheduler owns ordering, edge snapshots and NBA commits.
        // Keep each instance's executable processes and port transfers
        // out of the caller, including resumed startup segments. Do this
        // after dependency analysis so partition costs and ordering agree.
        if (!opts_.inline_processes) {
            size_t serial = 0;
            auto outline = [&](std::string& body, const std::string& scope) {
                if (body.empty()) return;
                auto name = "_vs_process_" + std::to_string(serial++) + "_" + sanitize(scope);
                o += "#if defined(_MSC_VER)\n  __declspec(noinline)\n"
                     "#elif defined(__clang__) || defined(__GNUC__)\n  __attribute__((noinline))\n"
                     "#else\n#error -fno-inline requires a supported noinline attribute\n#endif\n";
                o += "  void " + name + "() {\n" + body + "  }\n";
                body = "    " + name + "();\n";
            };
            for (auto& item : items_)
                outline(item->code, item->lscope ? std::string(item->lscope->name()) : "root");
            for (auto& entry : startup_)
                for (auto& segment : entry.second) outline(segment, "startup");
            for (auto& process : conditional_)
                for (auto& stage : process) outline(stage.body, "resume");
        }
        if (compat()) o += compat_members();
        for (auto& f : fns_)
            if (f->generated && !f->owner_cls) o += f->code;
        if (use_coro_) o += coro_helpers_;
        int sid = 0;
        std::unordered_map<int, int> seq_id;
        for (size_t i = 0; i < items_.size(); ++i)
            if (items_[i]->k == IK::Seq) {
                seq_id[static_cast<int>(i)] = sid;
                o += "  void seq" + std::to_string(sid++) + "() {\n" + items_[i]->code + "  }\n";
            }
        o += "  void init_static() {\n";
        for (auto& it : items_)
            if (it->is_static) o += it->code;
        o += "  }\n";
        for (size_t k = 0; k < parts_.size(); ++k) {
            const std::string K = std::to_string(k);
            o += "  void eval_comb" + K + "() {\n";
            // Sample procedural sources after active/inactive work and NBA
            // commit, before continuous drivers and their consumers settle.
            if (!force_links_.empty()) {
                for (int target : force_order_) {
                    const auto& links = force_links_.at(target);
                    const auto tid = std::to_string(target);
                    for (const auto& [id, link] : links) {
                        o += "    if (_force_from" + tid + " == " + std::to_string(id) + ") { fv" + tid +
                             " = " + link.second->cpp + "; " + link.first->cpp + " = static_cast<" +
                             stype(link.first->w) + ">(fv" + tid + "); }\n";
                    }
                }
            }
            if (cyclic_) o += "    for (int _it = 0; _it < 32; ++_it) {\n    _chg" + K + " = false;\n";
            // Keep the settle loop in the caller. Large straight-line bodies
            // can dominate native optimization time (notably LLVM GVN).
            // Each scheduled item owns its locals and ends at a complete
            // statement. Never split an item or reorder a producer and reader.
            const auto& order = parts_[k].comb;
            auto body = [&](size_t j) -> const std::string& {
                return items_[static_cast<size_t>(order[j])]->code;
            };
            constexpr size_t target = 32 * 1024;
            size_t total = 0;
            for (size_t j = 0; j < order.size(); ++j) total += body(j).size();
            std::vector<size_t> ends;
            if (total > 4 * target) {
                size_t bytes = 0;
                for (size_t j = 0; j < order.size(); ++j) {
                    if (bytes >= target && !body(j).empty()) {
                        ends.push_back(j);
                        bytes = 0;
                    }
                    bytes += body(j).size();
                }
                if (!ends.empty()) ends.push_back(order.size());
            }
            const auto helper = [&](size_t n) {
                return "_comb_part" + K + "_" + std::to_string(n) + "()";
            };
            if (ends.empty()) {
                for (size_t j = 0; j < order.size(); ++j) o += body(j);
            } else {
                for (size_t n = 0; n < ends.size(); ++n) o += "    " + helper(n) + ";\n";
            }
            if (cyclic_) o += "    if (!_chg" + K + ") break;\n    }\n";
            o += "  }\n";
            size_t first = 0;
            for (size_t n = 0; n < ends.size(); ++n) {
                o += "  void " + helper(n) + " {\n";
                while (first < ends[n]) o += body(first++);
                o += "  }\n";
            }
        }
        if (any_force_) {
            o += "  void _force_settle() {\n    init_static();\n";
            for (size_t k = 0; k < parts_.size(); ++k) o += "    eval_comb" + std::to_string(k) + "();\n";
            o += "  }\n";
        }
        if (mt) {
            o += "  void eval_epi() {\n";
            for (int i : epi_) o += items_[static_cast<size_t>(i)]->code;
            o += "  }\n";
        }
        if (compat()) {
            o += "  explicit " + cls + "(const char* nm = \"TOP\") : " + cls + "(nullptr, nm) {}\n";
            o += "  " + cls + "(VerilatedContext* ctx, const char* nm = \"TOP\") {\n" + bind_owner + "    (void)nm;\n    _ctx = ctx ? ctx : Verilated::defaultContextp();\n    _vlSymsp_obj._ctx = _ctx;\n    vsim_rt::sv_modname_ref() = \"top." + cstr(top_def_name_) + "\";\n";
            o += "    _ctx->timeunit(" + std::to_string(top_tunit_) + "); _ctx->timeprecision(" + std::to_string(top_tprec_) + ");\n";
        } else {
            o += "  " + cls + "() {\n" + bind_owner;
        }
        for (auto& a : arrs_)
            if (a->akind == 0 && !a->function_local && !a->block_array && a->cpp.rfind("f_", 0) != 0 && a->depth > 65536) o += "    " + a->cpp + ".assign(" + std::to_string(a->depth) + ", " + arr_elem_cpp_type(a.get()) + "{});\n";
        o += "    try {\n    init_var_values();\n";
        // Settle constant drivers and combinational logic before time-0 initial blocks, so a delay-free
        // `initial` reads continuously-assigned nets (`wire [2:0] X = 3'b110; ... if (sub[0].x ...)`) with
        // their driven values (IEEE 1800 leaves the order unspecified; Verilator constant-folds them).
        o += "    init_static();\n";
        for (size_t k = 0; k < parts_.size(); ++k) o += "    eval_comb" + std::to_string(k) + "();\n";
        if (startup_edges_) {
            // Declaration initializers establish the history before time-zero processes.
            for (size_t i = 0; i < parts_[0].edge_code.size(); ++i)
                o += "    prev_e0_" + std::to_string(i) + " = " + parts_[0].edge_code[i] + ";\n";
            for (size_t i = 0; i < parts_[0].chg_code.size(); ++i)
                o += "    prev_c0_" + std::to_string(i) + " = " + parts_[0].chg_code[i] + ";\n";
        }
        if (use_coro_) o += "    _coro_start();\n";
        else if (has_delay_) o+="    resume_initial();\n";
        else if (!opts_.initial_source_filename.empty() &&
                 std::any_of(items_.begin(),items_.end(),[](const auto& it){return it->k==IK::Initial;})) {
            const auto& name=opts_.initial_source_filename;
            if (!name.ends_with(".cpp") || name.size()<=4 ||
                name.substr(0,name.size()-4).find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)
                res_.errors.emplace_back("VSIM_UNSUPPORTED invalid initial source filename");
            else {
                res_.initial_source=initial_code();
                o+="#include \""+name+"\"\n";
            }
        } else o+=initial_code();
        o += "    if (!_finished) {\n";
        o += "    init_static();\n";
        o += sva_init_;
        for (size_t k = 0; k < parts_.size(); ++k) o += "    eval_comb" + std::to_string(k) + "();\n";
        if (mt) o += "    eval_epi();\n";
        for (size_t k = 0; k < parts_.size(); ++k) {
            for (size_t i = 0; i < parts_[k].edge_code.size(); ++i)
                o += "    prev_e" + std::to_string(k) + "_" + std::to_string(i) + " = " + parts_[k].edge_code[i] + ";\n";
            for (size_t i = 0; i < parts_[k].chg_code.size(); ++i)
                o += "    prev_c" + std::to_string(k) + "_" + std::to_string(i) + " = " + parts_[k].chg_code[i] + ";\n";
        }
        o += "    }\n    } catch (const ModelExit&) {}\n";
        if (use_coro_) o += "    if (_finished) _coro_clear();\n";
        if (mt) o += "    if (!_finished) start_workers();\n";
        if (vpi()) o += "    _register_vpi();\n";
        o += "  }\n";
        if ((vpi() || use_coro_) && !mt) o += "  ~" + cls + "() { " + std::string(vpi() ? "vsim_rt::Runtime::instance().detach(this); " : "") + std::string(use_coro_ ? "_coro_clear(); " : "") + "}\n";
        o += "  void init_var_values() {\n" + init_code_ + "  }\n";
        for (size_t k = 0; k < parts_.size(); ++k) {
            const std::string K = std::to_string(k);
            const PartInfo& P = parts_[k];
            o += "  void snap" + K + "() {\n";
            if (timed_masks_)
                for (Sig* s : P.nba_sigs)
                    o += "    _pending" + std::to_string(s->id) + " = 0;\n";
            bool st = false;
            for (Sig* s : P.nba_sigs) st = st || !s->top_port;
            if (st) o += "    N" + K + " = R" + K + ";\n";
            for (Sig* s : P.nba_sigs)
                if (s->top_port) o += "    " + s->shadow + " = " + s->cpp + ";\n";
            for (Arr* a : P.nba_arrs) o += "    q_" + a->cpp + ".clear();\n";
            o += "  }\n  void commit" + K + "() {\n";
            if (timed_masks_) {
                for (Sig* s : P.nba_sigs) {
                    const auto mask = "_pending" + std::to_string(s->id);
                    o += "    " + s->shadow + " = static_cast<" + stype(s->w) + ">((" + s->shadow +
                         " & " + mask + ") | (" + s->cpp + " & ~" + mask + "));\n";
                }
            }
            if (st) o += "    R" + K + " = N" + K + ";\n";
            for (Sig* s : P.nba_sigs)
                if (s->top_port) o += "    " + s->cpp + " = " + s->shadow + ";\n";
            for (Sig* s : P.nba_sigs)
                if (s->forced && s->w <= 64 && s->vkind == 0) {
                    const std::string id = std::to_string(s->id);
                    o += "    " + s->cpp + " = static_cast<" + stype(s->w) + ">((static_cast<uint64_t>(" + s->cpp + ") & ~fz" + id + ") | (fv" + id + " & fz" + id + "));\n";
                }
            for (Arr* a : P.nba_arrs) {
                if (a->ew > 64) o += "    for (const auto& w : q_" + a->cpp + ") " + a->cpp + "[w.idx] = w.val;\n";
                else o += "    for (const Nba& w : q_" + a->cpp + ") " + a->cpp + "[w.idx] = static_cast<" + stype(a->ew) + ">((static_cast<uint64_t>(" + a->cpp + "[w.idx]) & ~w.mask) | w.val);\n";
            }
            o += "  }\n";
            o += "  void eval_p" + K + (startup_edges_ ? "(bool active_slot = false)" : "()") +
                 " {\n    if (pin_changed" + K + "()) eval_comb" + K + "();\n";
            if (!P.edge_code.empty() || !P.chg_code.empty()) {
                // A chain of distinct wait continuations can legitimately
                // consume more than eight rounds in a single simulation tick.
                // Reserve one round per segment plus the usual settle margin.
                o += wait_processes_ ? "    for (unsigned _i = 0; ; ++_i) {\n"
                                     : "    for (int _i = 0; _i < 8; ++_i) {\n";
                for (size_t i = 0; i < P.edge_code.size(); ++i) o += "      const uint8_t c" + std::to_string(i) + " = " + P.edge_code[i] + ";\n";
                for (size_t i = 0; i < P.chg_code.size(); ++i) o += "      const " + P.chg_types[i] + " cc" + std::to_string(i) + " = " + P.chg_code[i] + ";\n";
                int j = 0;
                std::string any;
                std::vector<std::pair<int, int>> run; // (local trigger idx, seq id)
                std::string arm_delays;
                for (int ii : P.seq) {
                    const Item& it = *items_[static_cast<size_t>(ii)];
                    std::string t;
                    for (auto& [id, pos] : it.edge_use) {
                        if (!t.empty()) t += " || ";
                        const auto prev = it.wait_process >= 0 ? "_wait_last" + std::to_string(it.wait_process)
                                                              : "prev_e" + K + "_" + std::to_string(id);
                        t += pos ? "(c" + std::to_string(id) + " && !" + prev + ")"
                                 : "(!c" + std::to_string(id) + " && " + prev + ")";
                    }
                    for (int cid : it.chg_use) {
                        if (!t.empty()) t += " || ";
                        t += "!(cc" + std::to_string(cid) + " == prev_c" + K + "_" + std::to_string(cid) + ")";
                    }
                    if (it.delayed_edge >= 0) {
                        const auto due = "_edge_due" + std::to_string(it.delayed_edge);
                        t = "(" + due + " == ~0ULL ? (" + t + ") : " + due + " == _ctx->time())";
                    }
                    if (it.wait_process >= 0)
                        t = "_wait_pc" + std::to_string(it.wait_process) + " == " +
                            std::to_string(it.wait_stage) + "ULL && (" + t + ")";
                    // An edge whose entire first step is a constant delay
                    // can arm before any effectful sibling. A resumed body
                    // remains a ready peer in its original dispatch order.
                    const bool arm = it.delayed_edge >= 0 && it.body->object_type() == OT::DelayControl;
                    const auto trigger = "t" + std::to_string(j);
                    o += std::string(arm ? "      bool " : "      const bool ") +
                         trigger + " = " + (t.empty() ? "false" : t) + ";\n";
                    if (it.wait_process >= 0 && !it.edge_use.empty()) {
                        const auto wid = std::to_string(it.wait_process);
                        o += "      if (_wait_pc" + wid + " == " + std::to_string(it.wait_stage) +
                             "ULL) _wait_last" + wid + " = c" + std::to_string(it.edge_use.front().first) + ";\n";
                    }
                    if (arm)
                        arm_delays += "      if (" + trigger + " && !_edge_pc" + std::to_string(it.delayed_edge) +
                                      ") { seq" + std::to_string(seq_id[ii]) + "(); " + trigger + " = false; }\n";
                    any += (any.empty() ? "" : " || ") + std::string("t") + std::to_string(j);
                    run.emplace_back(j, seq_id[ii]);
                    ++j;
                }
                for (size_t i = 0; i < P.edge_code.size(); ++i) o += "      prev_e" + K + "_" + std::to_string(i) + " = c" + std::to_string(i) + ";\n";
                for (size_t i = 0; i < P.chg_code.size(); ++i) o += "      prev_c" + K + "_" + std::to_string(i) + " = cc" + std::to_string(i) + ";\n";
                // Snapshot once for coincident edges and timed continuations.
                // The slot advances before dispatch so delta cycles cannot replay it.
                const bool calendar = has_delay_ && !oscillators_.empty();
                if (calendar) {
                    o += "      const bool slot_due = _deadlines[_slot] != ~0ULL && _ctx->time() == _deadlines[_slot];\n";
                    if (!any.empty()) any += " || ";
                    any += "slot_due";
                }
                const auto triggered = any.empty() ? std::string("false") : any;
                if (startup_edges_) {
                    // Even without a blocking edge the slot may have queued
                    // NBAs. Commit once, then sample any NBA-generated edge.
                    o += "      if (!active_slot && !(" + triggered + ")) break;\n"
                         "      if (!active_slot) snap0();\n      active_slot = false;\n";
                } else {
                    const std::string snp = (use_coro_ && coro_has_nba_ && k == 0) ? "if (!_coro_nba_pending) snap0();" : ("snap" + K + "();");
                    o += "      if (!(" + triggered + ")) break;\n      " + snp + "\n";
                }
                if (wait_processes_)
                    o += "      if (_i >= " + std::to_string(P.seq.size() + 8) +
                         "u) { std::fputs(\"VSIM_EDGE_NONCONVERGENCE\\n\", stderr); _record_task(true, true); }\n";
                o += arm_delays;
                // A finish that unwinds before another ready process runs is
                // inconclusive for the qualification host, even on a later edge.
                if (wait_processes_ || calendar || delayed_edges_ || startup_edges_) {
                    o += calendar ? "      unsigned ready = slot_due" : "      unsigned ready = 0";
                    for (const auto& pair : run) o += " + t" + std::to_string(pair.first);
                    o += ";\n";
                }
                for (auto& [lj, sq] : run) {
                    o += "      if (t" + std::to_string(lj) + ") { ";
                    if (wait_processes_ || calendar || delayed_edges_ || startup_edges_) o += "_startup_peer_pending = --ready != 0; ";
                    o += "seq" + std::to_string(sq) + "(); }\n";
                }
                if (calendar) o += "      if (slot_due) { _startup_peer_pending = false; _run_startup_slot(); }\n";
                const std::string cmt = (use_coro_ && coro_has_nba_ && k == 0) ? "if (!_coro_nba_pending) commit0();" : ("commit" + K + "();");
                o += "      " + cmt + "\n      eval_comb" + K + "();\n    }\n";
            }
            o += "  }\n";
        }
        if (vpi()) {
            o += "  void _vpi_sync() {\n    if (vsim_rt::g_dirty) {\n      vsim_rt::g_dirty = false;\n";
            for (size_t k = 0; k < parts_.size(); ++k) o += "      _dirty" + std::to_string(k) + " = true;\n";
            o += "    }\n  }\n";
        }
        const std::string react = sva_actions_.empty() ? "" :
            (sva_observe_.empty() ? std::string() : " _sva_observe();") +
            " if (!_finished && _sva_pending) _sva_react();";
        const std::string vsync = std::string(any_oop_ ? "_Owner _owner(this); " : "") +
            (vpi() ? "_vpi_sync(); " : "") +
            (oscillators_.empty() && inertial_.empty() ? "" : "_osc_tick(); if (_finished) return; ") +
            (sva_tick_.empty() ? "" : "_sva_tick(); ");
        if (!mt) {
            o += "  void eval() {\n    if (_finished) return;\n    try {\n      " + vsync;
            if (use_coro_) {
                o += "const uint64_t _now = _coro_now();\n      _coro_check_triggers();\n"
                     "      if (!_finished) { " + std::string(coro_has_nba_ ? "snap0(); " : "") + "_coro_sched.resume_timed(_now); _coro_settle(); }\n"
                     "      if (!_finished) eval_p0();" + react + "\n    } catch (const ModelExit&) {}\n";
                o += "    if (_finished) _coro_clear();\n";
            } else {
                if (has_delay_ && (oscillators_.empty() || (parts_[0].edge_code.empty() && parts_[0].chg_code.empty()))) o += "resume_initial(); ";
                o += "if (!_finished) eval_p0();" + react + "\n    } catch (const ModelExit&) {}\n";
            }
            if (uses_post_) o += "    vsim_rt::sv_post_flush(_ctx ? _ctx->time() : 0ULL);\n";
            o += "  }\n";
        } else {
            const size_t T = std::min<size_t>(opts_.threads, parts_.size());
            res_.stats.worker_threads = T;
            // Longest-processing-time assignment of partitions to buckets.
            std::vector<size_t> idx(parts_.size());
            std::iota(idx.begin(), idx.end(), 0);
            std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return parts_[a].cost > parts_[b].cost; });
            std::vector<std::vector<size_t>> bucket(T);
            std::vector<size_t> load(T, 0);
            for (size_t p : idx) {
                size_t b = static_cast<size_t>(std::min_element(load.begin(), load.end()) - load.begin());
                bucket[b].push_back(p);
                load[b] += parts_[p].cost + 1;
            }
            o += "  alignas(64) std::atomic<uint64_t> _gen{0};\n  alignas(64) std::atomic<uint32_t> _done{0};\n  std::atomic<bool> _stop{false};\n  std::vector<std::thread> _thr;\n";
            o += "  static inline void relax() {\n#if defined(__x86_64__) || defined(_M_X64)\n    _mm_pause();\n#else\n    std::this_thread::yield();\n#endif\n  }\n";
            // Catch inside each bucket so even a failing worker signals
            // completion and the dispatching thread still joins the barrier.
            o += "  void run_bucket(unsigned b) {\n    try {\n    switch (b) {\n";
            for (size_t b = 0; b < T; ++b) {
                o += "      case " + std::to_string(b) + ":";
                for (size_t p : bucket[b]) o += " eval_p" + std::to_string(p) + "();";
                o += " break;\n";
            }
            o += "      default: break;\n    }\n    } catch (const ModelExit&) {}\n  }\n";
            o += "  void worker(unsigned b) {\n";
            if (any_oop_) o += "    _Owner _owner(this);\n";
            o += "    uint64_t seen = 0;\n    for (;;) {\n      unsigned spins = 0; uint64_t g;\n";
            o += "      while ((g = _gen.load(std::memory_order_acquire)) == seen) {\n        if (_stop.load(std::memory_order_relaxed)) return;\n";
            o += "        if (++spins < 4096u) relax(); else std::this_thread::yield();\n      }\n";
            o += "      seen = g;\n      if (_stop.load(std::memory_order_relaxed)) return;\n      run_bucket(b);\n      _done.fetch_add(1, std::memory_order_release);\n    }\n  }\n";
            o += "  void start_workers() { for (unsigned b = 1; b < " + std::to_string(T) + "; ++b) _thr.emplace_back([this, b] { worker(b); }); }\n";
            o += "  ~" + cls + "() { " + std::string(vpi() ? "vsim_rt::Runtime::instance().detach(this); " : "") + "_stop.store(true); _gen.fetch_add(1); for (auto& t : _thr) t.join(); }\n";
            o += "  " + cls + "(const " + cls + "&) = delete;\n  " + cls + "& operator=(const " + cls + "&) = delete;\n";
            o += "  void eval() {\n    if (_finished) return;\n    " + vsync + "\n    if (_finished) return;\n    _done.store(0, std::memory_order_relaxed);\n    _gen.fetch_add(1, std::memory_order_release);\n    run_bucket(0);\n";
            o += "    while (_done.load(std::memory_order_acquire) != " + std::to_string(T - 1) + ") relax();\n    if (!_finished) { try { eval_epi();" + react + " } catch (const ModelExit&) {} }\n" + std::string(uses_post_ ? "    vsim_rt::sv_post_flush(_ctx ? _ctx->time() : 0ULL);\n" : "") + "  }\n";
        }
        o += final_code() + "};\n";
        // Wide constants/temporaries can appear without any wide signal; emit the runtime on demand.
        if (!any_wide_ && o.find("vsim_rt::Wide<") != std::string::npos) {
            std::string rt;
            emit_wide_runtime(rt);
            o.insert(wide_insert_pos, rt);
        }
        return o;
    }

    // Read-only tracing shares VPI registration. Only active VPI can drive timed signals.
    bool vpi() const { return opts_.emit_vpi || opts_.emit_trace; }
    bool compat() const { return opts_.verilator_compat || vpi(); }

    std::string compat_members() {
        std::string o;
        o += "  // ---- Verilator-compatible model API ----\n";
        o += "  VerilatedContext* _ctx = nullptr;\n";
        o += "  VerilatedContext* contextp() const { return _ctx; }\n";
        o += "  struct _VlSymsp {\n"
             "    VerilatedContext* _ctx = nullptr;\n"
             "    VerilatedContext* contextp() const { return _ctx; }\n"
             "  } _vlSymsp_obj;\n"
             "  _VlSymsp* vlSymsp = &_vlSymsp_obj;\n";
        if (use_coro_) o += coro_members();
        else {
            if (has_delay_) o += startup_members();
            if (!oscillators_.empty() || !inertial_.empty()) o += oscillator_members();
            else if (!has_delay_) {
                o += "  bool eventsPending() const { return false; }\n";
                o += "  uint64_t nextTimeSlot() const { return ~0ULL; }\n";
            }
        }
        o += "  void eval_step() { eval(); }\n";
        if (!vpi()) return o;
        o += "  void trace(VerilatedVcdC* tfp, int = 99) { if (tfp) tfp->attach(&vsim_rt::Runtime::instance()); }\n";
        o += "  void _register_vpi() {\n    auto& rt = vsim_rt::Runtime::instance();\n";
        o += "    rt.attach(_ctx, [this] { eval(); }, this, \"" + cstr(opts_.vpi_product) + "\");\n";
        for (const ScopeMeta& sm : scope_meta_)
            o += "    rt.add_scope(\"" + cstr(sm.name) + "\", \"" + cstr(sm.def) + "\", " + std::to_string(sm.parent) + (sm.pkg ? ", true" : "") + ");\n";
        for (auto& s : sigs_) {
            if (s->local || s->sv_name.empty() || s->vkind == 3 || s->vkind == 5) continue;
            std::string ptr_arg = (s->vkind == 2) ? "nullptr" : ("static_cast<void*>(&" + s->cpp + ")");
            o += "    rt.add_sig(" + std::to_string(s->scope_idx) + ", \"" + cstr(s->sv_name) + "\", " + ptr_arg + ", " +
                 std::to_string(s->w) + ", " + std::to_string(s->dir) + ", " + (s->sgn ? "true" : "false") + ", " + std::to_string(s->left_range) + ", " +
                 std::to_string(s->right_range) + ", " + (s->has_range ? "true" : "false") + ", nullptr, " + (s->top_port ? "false" : "true") + ");\n";
            if (s->vkind) o += "    rt.sigs.back().kind = " + std::to_string(s->vkind) + ";\n";
            if (s->vkind == 2) o += "    rt.sigs.back().str_ptr = &" + s->cpp + ";\n";
            if (s->packed_ranges.size() > 1) {
                o += "    rt.sigs.back().packed_ranges = {";
                for (size_t ri = 0; ri < s->packed_ranges.size(); ++ri) {
                    if (ri) o += ", ";
                    o += "{" + std::to_string(s->packed_ranges[ri].first) + ", " + std::to_string(s->packed_ranges[ri].second) + "}";
                }
                o += "};\n";
            }
        }
        for (auto& a : arrs_) {
            if (a->sv_name.empty() || a->akind != 0 || a->elem_cls || a->elem_is_str || a->elem_is_event || a->cpp.rfind("f_", 0) == 0) continue;
            o += "    rt.add_arr(" + std::to_string(a->scope_idx) + ", \"" + cstr(a->sv_name) + "\", static_cast<void*>(" + a->cpp + ".data()), " +
                 std::to_string(a->ew) + ", sizeof(" + stype(a->ew) + "), " + std::to_string(a->lo) + ", " + std::to_string(a->depth) + ", " +
                 (a->esgn ? "true" : "false") + ");\n" +
                 "    rt.arrs.back().left = " + std::to_string(a->left) + "; rt.arrs.back().right = " + std::to_string(a->right) + ";\n";
        }
        for (const ParamMeta& pm : param_meta_)
            o += "    rt.add_param(" + std::to_string(pm.scope) + ", \"" + cstr(pm.name) + "\", " + lit(pm.val) + ", " + std::to_string(pm.w) + ", " + (pm.sgn ? "true" : "false") + ");\n";
        o += "  }\n";
        return o;
    }

    void emit_scalar_init(Node* v, std::string& o) {
        auto it = sig_by_node_.find(v);
        if (it == sig_by_node_.end()) return;
        Sig* s = it->second;
        cur_scope_ = v->parent;
        if (s->vkind == 5) {
            o += "    " + s->cpp + " = " + gen_event_expr(s->init) + ";\n";
            return;
        }
        if (s->vkind == 3 && s->cls) {
            o += "    " + s->cpp + " = " + gen_cls_expr(s->init, s->cls) + ";\n";
            return;
        }
        if (s->vkind == 2) {
            o += "    " + s->cpp + " = " + gen_str_expr(s->init) + ";\n";
            return;
        }
        if (s->vkind == 1) {
            o += "    " + s->cpp + " = static_cast<" + stype(s->w) + ">(" +
                 real_store_expr(s->is_shortreal, gen_real(s->init)) + ");\n";
            return;
        }
        // In compatibility mode an explicit unbased X on logic requests
        // the context's reset policy. A bit variable still converts X to 0.
        if (compat() && !opts_.four_state && v->object_type()==OT::LogicVar &&
            s->init->object_type()==OT::Constant && s->init->get_field_int("VpiSize")==-1 &&
            s->init->get_field_string("VpiValue")=="BIN:x" && s->w<=64) {
            o+="    "+s->cpp+" = static_cast<"+stype(s->w)+">(_ctx->resetBits("+std::to_string(s->w)+"));\n";
            return;
        }
        SW sw = self(s->init);
        uint32_t W = std::max(s->w, sw.w);
        std::string val = gen(s->init, W, sw.s);
        if (W > s->w) val = fit(val, W, false, s->w);
        o += "    " + s->cpp + " = " + (s->w > 64 ? val : "static_cast<" + stype(s->w) + ">(" + val + ")") + ";\n";
    }

    void gen_init_values() {
        std::string o;
        cur_rw_ = nullptr;
        for (auto [map, scope] : static_map_inits_) {
            auto* init = map->init;
            // Reordering is safe only for literal keys and values. Reject
            // references to objects or calls that might depend on other state.
            const auto items = lst(init, "Operands");
            const bool literals = std::all_of(items.begin(), items.end(), [](Node* item) {
                if (item && item->object_type() == OT::TaggedPattern) item = ref1(item, "Pattern");
                return item && item->object_type() == OT::Constant;
            });
            auto* saved = cur_scope_;
            cur_scope_ = scope;
            if (!literals || init->object_type() != OT::Operation ||
                init->get_field_int("VpiOpType") != V::VpiAssignmentPatternOp ||
                !emit_map_value(map, init, acc_arr(map), o, "    "))
                unsupported(init, "static associative property requires a literal pattern");
            cur_scope_ = saved;
        }
        for (Node* v : init_exprs_) {
            auto it=sig_by_node_.find(v);
            if (!startup_inits_.contains(v) && it!=sig_by_node_.end() && !it->second->blk_init && !it->second->local)
                emit_scalar_init(v,o);
        }
        for (const auto& sp : sigs_) {
            if (!sp->local && sp->vkind == 5 && !sp->init && has_attr(sp->node, "vfe.event.init_null.1"))
                o += "    " + sp->cpp + " = vsim_rt::VEvent::null_event();\n";
        }
        // Unpacked-struct member default values (struct { bit [3:0] lo = 5; }): applied to every declared struct variable.
        for (const auto& sp : sigs_) {
            Sig* s = sp.get();
            if (s->local || !s->node || s->w > 64 || s->init) continue;
            if (s->node->object_type() != OT::StructVar) continue;
            Node* ts = unwrap_ts(ref1(s->node, "Typespec"));
            if (!ts || ts->object_type() != OT::StructTypespec) continue;
            uint32_t total = 0;
            std::vector<std::pair<Node*, uint32_t>> infos;
            for (Node* m : lst(ts, "Members")) {
                uint32_t mw = static_cast<uint32_t>(std::clamp<int64_t>(ts_width(m->get_field_ref("Typespec")), 1, kMaxWidth));
                infos.emplace_back(m, mw);
                total += mw;
            }
            uint32_t hi = total;
            cur_scope_ = s->node->parent;
            for (auto& [m, mw] : infos) {
                const uint32_t lo = hi - mw;
                hi = lo;
                Node* dv = ref1(m, "Default_value");
                if (!dv || mw > 64) continue;
                SW sw = self(dv);
                uint32_t W = std::max(mw, sw.w);
                std::string val = fit(gen(dv, W, sw.s), W, false, mw);
                const std::string mask = lit(maskv(mw));
                o += "    " + s->cpp + " = static_cast<" + stype(s->w) + ">((static_cast<uint64_t>(" + s->cpp + ") & ~(" + mask + " << " + std::to_string(lo) + ")) | ((static_cast<uint64_t>(" + val + ") & " + mask + ") << " + std::to_string(lo) + "));\n";
            }
        }
        for (auto [la, scope] : arr_inits_) {
            if (la->function_local || la->block_array) continue;
            Node* rhs = la->init;
            if (rhs && is_unpacked_stream(rhs)) {
                Node* saved = cur_scope_;
                cur_scope_ = scope;
                emit_stream_to_arr(la, acc_arr(la), rhs, o, "    ");
                cur_scope_ = saved;
                continue;
            }
            if (!la->axes.empty()) {
                Node* saved = cur_scope_;
                cur_scope_ = scope;
                o += "    " + acc_arr(la) + " = " + sequence_value(la, rhs, 0) + ";\n";
                cur_scope_ = saved;
                continue;
            }
            if (la->akind == 3) {
                Node* saved = cur_scope_;
                cur_scope_ = scope;
                if (!emit_map_value(la, rhs, acc_arr(la), o, "    "))
                    unsupported(rhs, "associative declaration requires an assignment pattern");
                cur_scope_ = saved;
                continue;
            }
            if (rhs && la->akind == 1 && rhs->object_type() == OT::FuncCall && rhs->name() == "__new_array__") {
                Node* saved=cur_scope_;
                cur_scope_=scope;
                emit_dynamic_allocation(la,rhs,acc_arr(la),o,"    ");
                cur_scope_=saved;
                continue;
            }
            if (la->akind != 3) {
                Node* saved = cur_scope_;
                cur_scope_ = scope;
                const bool acall = emit_array_call(la, rhs, acc_arr(la), o, "    ");
                cur_scope_ = saved;
                if (acall) continue;
            }
            if (la->akind == 1 || la->akind == 2) {
                Node* saved = cur_scope_;
                cur_scope_ = scope;
                const bool emitted = emit_sequence_pattern(la, rhs, acc_arr(la), o, "    ") ||
                                     emit_text_locator(la, acc_arr(la), rhs, true, o, "    ") ||
                                     emit_projection(rhs, acc_arr(la), o, "    ");
                cur_scope_ = saved;
                if (emitted) continue;
                if (rhs && (rhs->object_type() == OT::Operation || rhs->object_type() == OT::MethodFuncCall)) {
                    unsupported(rhs, "unsupported sequence initializer");
                    continue;
                }
            }
            if (!rhs || la->elem_is_str || la->elem_cls || la->elem_is_event) continue;
            Node* saved_sc = cur_scope_;
            cur_scope_ = scope;
            const std::string ac = acc_arr(la);
            if (la->akind != 0) {
                if (!resolve_arr_expr(rhs) && rhs->object_type() != OT::FuncCall) {
                    // single-element '{x} / {x} (collapsed by the frontend)
                    if (la->elem_is_real) {
                        o += "    " + ac + ".push_back(static_cast<" + arr_elem_cpp_type(la) + ">(" +
                             real_store_expr(la->elem_is_shortreal, gen_real(rhs)) + "));\n";
                    } else {
                        SW rs = self(rhs);
                        uint32_t W = std::max(la->ew, rs.w);
                        std::string v = fit(gen(rhs, W, rs.s), W, false, la->ew);
                        o += "    " + ac + ".push_back(" + (la->ew > 64 ? v : ("static_cast<" + arr_elem_cpp_type(la) + ">(" + v + ")")) + ");\n";
                    }
                }
                cur_scope_ = saved_sc;
                continue;
            }
            auto put = [&](int64_t i, const std::string& v) {
                o += "    " + ac + "[" + std::to_string(i) + "] = " +
                     (la->ew > 64 ? v : ("static_cast<" + arr_elem_cpp_type(la) + ">(" + v + ")")) + ";\n";
            };
            if (rhs->object_type() == OT::Constant && rhs->get_field_string("VpiValue").rfind("STRING:", 0) == 0) {
                // String literal into a byte array: right-justified, first char at the highest index (IEEE 1800 5.9)
                const std::string sv = rhs->get_field_string("VpiValue").substr(7);
                const int64_t n = static_cast<int64_t>(sv.size());
                for (int64_t k = 0; k < la->depth; ++k) {
                    const int64_t ci = n - la->depth + k;
                    const int64_t ch = (ci >= 0 && ci < n) ? static_cast<unsigned char>(sv[static_cast<size_t>(ci)]) : 0;
                    put(la->left >= la->right ? la->depth - 1 - k : k, std::to_string(ch) + "ULL");
                }
            } else if (rhs->object_type() != OT::Operation && !resolve_arr_expr(rhs) && rhs->object_type() != OT::FuncCall) {
                if (la->elem_is_real) {
                    put(la->left >= la->right ? la->depth - 1 : 0, real_store_expr(la->elem_is_shortreal, gen_real(rhs)));
                } else {
                    SW rs = self(rhs);
                    uint32_t W = std::max(la->ew, rs.w);
                    put(la->left >= la->right ? la->depth - 1 : 0, fit(gen(rhs, W, rs.s), W, false, la->ew));
                }
            } else if (rhs->object_type() == OT::Operation &&
                       (rhs->get_field_int("VpiOpType") == V::VpiAssignmentPatternOp || rhs->get_field_int("VpiOpType") == V::VpiConcatOp)) {
                std::span<Node* const> ops = lst(rhs, "Operands");
                std::vector<Node*> flat;  // must outlive 'ops' when it is re-pointed below
                if (la->akind == 0 && la->depth > static_cast<int64_t>(ops.size())) {
                    // nested '{'{..},'{..}} on a multi-dimensional array: flatten the inner patterns
                    std::function<void(Node*)> fl = [&](Node* x) {
                        if (x && x->object_type() == OT::Operation && (x->get_field_int("VpiOpType") == V::VpiAssignmentPatternOp || x->get_field_int("VpiOpType") == V::VpiConcatOp))
                            for (Node* y : lst(x, "Operands")) fl(y);
                        else flat.push_back(x);
                    };
                    for (Node* x : ops) fl(x);
                    ops = std::span<Node* const>(flat);
                }
                for (size_t i = 0; i < ops.size() && static_cast<int64_t>(i) < la->depth; ++i) {
                    if (la->elem_is_real) {
                        put(la->left >= la->right ? la->depth - 1 - static_cast<int64_t>(i) : static_cast<int64_t>(i),
                            real_store_expr(la->elem_is_shortreal, gen_real(ops[i])));
                    } else {
                        SW rs = self(ops[i]);
                        uint32_t W = std::max(la->ew, rs.w);
                        put(la->left >= la->right ? la->depth - 1 - static_cast<int64_t>(i) : static_cast<int64_t>(i), fit(gen(ops[i], W, rs.s), W, false, la->ew));
                    }
                }
            }
            cur_scope_ = saved_sc;
        }
        init_code_ = o;
    }
};

EmitResult Gen::run() {
    auto designs = db_.designs();
    Node* top = nullptr;
    std::vector<Node*> tops;
    if (!designs.empty()) {
        auto tl = designs[0]->get_field_list("TopModules");
        tops.assign(tl.begin(), tl.end());
        if (!tops.empty()) top = tops[0];
    }
    if (!top) {
        err("no top module in the elaborated design");
        return std::move(res_);
    }
    for (Node* tm : tops) {
        if (!tm) continue;
        if (!tm->name().empty()) top_by_name_[tail_name(tm->name())] = tm;
        if (!tm->def_name().empty()) top_by_name_[tail_name(tm->def_name())] = tm;
    }
    if (!set_time_scale(top)) return std::move(res_);
    {
        std::string dn = top->def_name();
        if (dn.empty()) dn = top->name();
        if (auto at = dn.rfind('@'); at != std::string::npos) dn = dn.substr(at + 1);
        top_def_name_ = dn;
    }
    std::string cls = opts_.class_name;
    if (cls.empty()) {
        std::string nm = top->def_name();
        if (nm.empty()) nm = top->name();
        auto at = nm.rfind('@');
        if (at != std::string::npos) nm = nm.substr(at + 1);
        cls = "V" + sanitize(nm);
    }
    res_.class_name = cls;

    // SV classes (must be collected before modules/packages so ClassVar typespecs resolve).
    collect_classes(designs[0]);

    // Package functions and parameters (imported into modules via wildcard / scoped references).
    for (Node* pkg : lst(designs[0], "AllPackages")) {
        for (Node* pa : lst(pkg, "Param_assigns"))
            if (Node* l = ref1(pa, "Lhs")) param_rhs_[l] = ref1(pa, "Rhs");
        for (Node* f : lst(pkg, "Task_funcs")) register_fn(f, pkg, true);
    }
    for (Node* f : lst(designs[0], "Task_funcs")) register_fn(f, designs[0], true);

    walk_scope(top, nullptr);
    for (size_t ti = 1; ti < tops.size(); ++ti)
        if (tops[ti]) walk_scope(tops[ti], nullptr, true);
    // Package variables/parameters become VPI package scopes (registered after the top scope so scope 0 stays the top).
    for (Node* pkg : lst(designs[0], "AllPackages")) {
        std::string pn = tail_name(pkg->name());
        if (pn.empty()) continue;
        const int saved = cur_scope_idx_;
        const size_t init_mark = init_exprs_.size();
        const size_t arr_mark = arr_inits_.size();
        scope_meta_.push_back({pn, pn, -1, true});
        cur_scope_idx_ = static_cast<int>(scope_meta_.size()) - 1;
        for (Node* v : lst(pkg, "Variables")) register_var(v, pkg, false, nullptr);
        for (Node* n : lst(pkg, "Nets")) {
            register_var(n, pkg, false, nullptr);
            if (auto nit = sig_by_node_.find(n); nit != sig_by_node_.end()) nit->second->is_net = true;
        }
        if (pkg->get_field_bool("VpiUnit")) {
            if (init_mark < init_exprs_.size())
                std::rotate(init_exprs_.begin(), init_exprs_.begin() + init_mark, init_exprs_.end());
            if (arr_mark < arr_inits_.size())
                std::rotate(arr_inits_.begin(), arr_inits_.begin() + arr_mark, arr_inits_.end());
        }
        for (Node* ca : lst(pkg, "Instance_items")) {
            if (ca->object_type() != OT::ContAssign || ca->get_field_string("VpiValue") != "alias") continue;
            Node* l = ref1(ca, "Lhs");
            Node* r = ref1(ca, "Rhs");
            Node* la = l && l->object_type() == OT::RefObj ? ref1(l, "Actual_group") : nullptr;
            Node* ra = r && r->object_type() == OT::RefObj ? ref1(r, "Actual_group") : nullptr;
            auto li = la ? sig_by_node_.find(la) : sig_by_node_.end();
            auto ri = ra ? sig_by_node_.find(ra) : sig_by_node_.end();
            if (li == sig_by_node_.end() || ri == sig_by_node_.end() || li->second == ri->second) continue;
            Sig* keep = li->second;
            Sig* drop = ri->second;
            if (keep->w != drop->w || keep->vkind != 0 || drop->vkind != 0) {
                err("unsupported alias of nets with different types");
                continue;
            }
            for (auto& [n, s] : sig_by_node_)
                if (s == drop) s = keep;
            for (auto& [sc, names] : scope_names_)
                for (auto& [nm, ref] : names)
                    if (ref.sig == drop) ref.sig = keep;
        }
        for (Node* ca : lst(pkg, "Instance_items")) {
            if (ca->object_type() != OT::ContAssign || ca->get_field_string("VpiValue") == "alias") continue;
            auto it = std::make_unique<Item>();
            it->k = IK::Cont;
            it->continuous = ca;
            if (opts_.four_state && ref1(ca, "Delay"))
                unsupported(ref1(ca, "Delay"), "four-state inertial assignment delay");
            if (ca->get_field_bool("VpiNetDeclAssign"))
                if (auto* lhs = ref1(ca, "Lhs")) initialized_nets_.insert(ref1(lhs, "Actual_group"));
            it->lhs = ref1(ca, "Lhs");
            it->rhs = ref1(ca, "Rhs");
            it->lscope = it->rscope = pkg;
            items_.push_back(std::move(it));
            res_.stats.cont_assigns++;
        }
        for (Node* pa : lst(pkg, "Param_assigns")) {
            Node* l = ref1(pa, "Lhs");
            if (!l || l->name().empty()) continue;
            ConstVal cv = parse_const(l);
            if (cv.ok && !cv.fill && cv.w >= 1 && cv.w <= 64) param_meta_.push_back({cur_scope_idx_, tail_name(l->name()), cv.v(), cv.w, cv.sgn});
        }
        cur_scope_idx_ = saved;
    }
    for (Node* port : lst(top, "Ports")) {
        Node* low = ref1(port, "Low_conn");
        Ref r = low ? resolve_actual(low, port->name(), top) : lookup_name(port->name(), top);
        if (!r.sig) {
            err("top-level port '" + port->name() + "' has no resolvable signal (unpacked/aggregate ports are not supported)");
            continue;
        }
        r.sig->cpp = sanitize(port->name());
        r.sig->sv_name = port->name();
        r.sig->scope_idx = 0;
        {
            const int64_t pd = port->get_field_int("VpiDirection");
            r.sig->dir = pd == V::VpiInput ? 1 : pd == V::VpiOutput ? 2 : 3;
        }
        r.sig->shadow = "n_" + r.sig->cpp;
        r.sig->top_port = true;
        top_ports_.push_back(r.sig);
        res_.stats.ports++;
    }
    for (auto& s : sigs_)
        if (!s->local) {
            res_.stats.signals++;
            if (s->w > 64) res_.stats.wide_signals++;
        }
    res_.stats.arrays = arrs_.size();

    detect_coro_mode();
    if ((has_named_events_ || has_ipc_) && !use_coro_) {
        unsupported(top_node_, "named events and IPC primitives require two-state coroutine execution");
    }
    std::stable_partition(items_.begin(), items_.end(), [](const std::unique_ptr<Item>& it) {
        return it->is_event_init;
    });
    if (!use_coro_) {
        auto orig_items = std::move(items_);
        items_.clear();
        for (auto& it : orig_items) {
            if (it->k == IK::Initial && !initial_clock(*it, it->lscope))
                split_initial_waits(*it, it->lscope);
            items_.push_back(std::move(it));
        }
    }

    // Pass A: discover NBA targets and read/write sets; derive evaluation order and partitions.
    reset_coro_emit();
    parts_.assign(1, PartInfo{});
    gen_all();
    discover_sva_writes();
    topo_order();
    res_.stats.comb_cyclic = cyclic_;
    partition_items();
    track_ = cyclic_;
    finalize_parts(); // renames NBA members into R<k>/N<k> blocks
    timed_masks_ = has_delay_;
    if (timed_masks_)
        for (const auto& part : parts_)
            for (Sig* sig : part.nba_sigs)
                if (sig->w > 64 || sig->vkind != 0)
                    unsupported(top_node_, "timed NBA to wide or nonintegral variable");
    // Final pass: emit code with the final names and partition-local edge tables.
    reset_coro_emit();
    for (auto& f : fns_) f->generated = false;
    for (auto& c : classes_)
        for (Fn* m : c->methods) gen_fn(m);
    for (auto& c : classes_) gen_finit(c.get());
    gen_all();
    // The generated comb order may differ per partition; keep the global topological order.
    gen_init_values();
    gen_sva();
    if (res_.ok()) res_.header_source = assemble(cls);
    return std::move(res_);
}

#include "cpp_codegen_4state.inc"

} // namespace

EmitResult emit_cpp26_model(const UhdmDatabase& db, const EmitOptions& opts) {
    if (opts.four_state) {
        if (!opts.inline_processes) {
            EmitResult r;
            r.errors.emplace_back("VSIM_UNSUPPORTED -fno-inline requires the two-state backend");
            return r;
        }
        Gen4 g4(db, opts);
        return g4.run4();
    }
    Gen g(db, opts);
    return g.run();
}

} // namespace velosim::compiler
