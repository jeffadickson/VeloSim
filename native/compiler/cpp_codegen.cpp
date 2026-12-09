// Direct C++26 RTL compiler back end: elaborated UHDM (in memory) -> fast 2-state C++ model header.
#include "cpp_codegen.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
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

constexpr uint32_t kMaxWidth = 64;

struct Sig {
    int id = 0;
    std::string cpp;
    uint32_t w = 1;
    bool sgn = false;
    bool nba = false;
    bool local = false;
    Node* node = nullptr;
    Node* init = nullptr;
};

struct Arr {
    int id = 0;
    std::string cpp;
    uint32_t ew = 1;
    bool esgn = false;
    int64_t lo = 0;
    int64_t depth = 0;
    bool nba = false;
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
    std::vector<Sig*> params;
    std::vector<Sig*> locals;
    Sig* ret = nullptr;
    std::string code;
    bool generated = false;
    bool in_progress = false;
    RW rwset;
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
    uint64_t v = 0;
    uint32_t w = 32;
    bool sgn = false;
    bool fill = false; // unbased unsized ('0 / '1)
};

struct LV {
    Sig* sig = nullptr;
    Arr* arr = nullptr;
    std::string idx; // int64 code (arrays)
    bool slice = false;
    std::string lo; // int64 code
    uint32_t w = 1;
    bool concat = false;
    std::vector<LV> parts; // MSB first
};

enum class IK { Cont, Bind, Comb, Seq, Initial };

struct Item {
    IK k = IK::Cont;
    Node* lhs = nullptr;
    Node* rhs = nullptr;
    Node* body = nullptr;
    Node* lscope = nullptr;
    Node* rscope = nullptr;
    std::vector<std::pair<bool, Node*>> edges; // (is_posedge, expr)
    std::string code;
    RW rw;
    bool is_static = false;
    std::vector<std::pair<int, bool>> edge_use; // (edge id, is_posedge)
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
    return "uint64_t";
}

std::string sanitize(std::string s) {
    for (char& c : s) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) c = '_';
    }
    if (s.empty() || std::isdigit(static_cast<unsigned char>(s[0]))) s = "_" + s;
    return s;
}

std::span<Node* const> lst(const Node* n, std::string_view f) { return n ? n->get_field_list(f) : std::span<Node* const>{}; }
Node* ref1(const Node* n, std::string_view f) { return n ? n->get_field_ref(f) : nullptr; }

bool ts_signed(const Node* n) {
    Node* ts = ref1(n, "Typespec");
    for (int i = 0; i < 8 && ts && ts->object_type() == OT::RefTypespec; ++i) ts = ts->get_field_ref("Actual_typespec");
    return ts && ts->get_field_bool("VpiSigned");
}

class Gen {
public:
    Gen(const UhdmDatabase& db, const EmitOptions& opts) : db_(db), opts_(opts) {}
    EmitResult run();

private:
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
    std::vector<Sig*> top_ports_;
    std::unordered_map<const Node*, Sig*> sig_by_node_;
    std::unordered_map<const Node*, Arr*> arr_by_node_;
    std::unordered_map<const Node*, Fn*> fn_by_node_;
    std::unordered_map<const Node*, std::unordered_map<std::string, Ref>> scope_names_;
    std::vector<std::unique_ptr<Item>> items_;
    std::vector<Node*> init_exprs_;
    std::unordered_map<const Node*, Node*> param_rhs_;

    std::unordered_map<const Node*, SW> self_memo_;
    Node* cur_scope_ = nullptr;
    Fn* cur_fn_ = nullptr;
    RW* cur_rw_ = nullptr;
    bool track_ = false;
    std::vector<std::string> loop_labels_;
    std::vector<std::string> edge_code_;
    std::unordered_map<std::string, int> edge_ids_;
    std::vector<int> order_;
    bool cyclic_ = false;

    void err(const std::string& m) {
        if (errset_.insert(m).second) res_.errors.push_back(m);
    }

    // ---------------- registration ----------------
    Sig* new_sig(Node* n, std::string cpp, uint32_t w, bool sgn, bool local) {
        auto s = std::make_unique<Sig>();
        s->id = next_id_++;
        s->cpp = std::move(cpp);
        s->w = w;
        s->sgn = sgn;
        s->local = local;
        s->node = n;
        Sig* p = s.get();
        sigs_.push_back(std::move(s));
        if (n) sig_by_node_[n] = p;
        return p;
    }

    static bool is_signed_var(Node* n) {
        if (n->get_field_bool("VpiSigned")) return true;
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

    void register_var(Node* v, Node* scope, bool local, Fn* fn) {
        if (!v || sig_by_node_.count(v) || arr_by_node_.count(v)) return;
        const std::string name = v->name();
        if (v->object_type() == OT::GenVar) return;
        if (v->object_type() == OT::ArrayVar) {
            auto ranges = lst(v, "Ranges");
            auto elems = lst(v, "Variables");
            if (ranges.size() != 1 || elems.empty()) {
                err("unsupported unpacked array '" + name + "' (ranges=" + std::to_string(ranges.size()) + ")");
                return;
            }
            ConstVal l = parse_const(ref1(ranges[0], "Left_expr"));
            ConstVal r = parse_const(ref1(ranges[0], "Right_expr"));
            if (!l.ok || !r.ok) {
                err("non-constant array range on '" + name + "'");
                return;
            }
            auto a = std::make_unique<Arr>();
            a->id = next_id_++;
            a->cpp = "a" + std::to_string(next_name_++) + "_" + sanitize(name);
            int64_t lv = static_cast<int64_t>(l.v), rv = static_cast<int64_t>(r.v);
            a->lo = std::min(lv, rv);
            a->depth = std::max(lv, rv) - a->lo + 1;
            int64_t ew = elems[0]->get_field_int("VpiSize");
            a->ew = static_cast<uint32_t>(std::clamp<int64_t>(ew, 1, kMaxWidth));
            if (ew > static_cast<int64_t>(kMaxWidth)) err("array element wider than 64 bits: '" + name + "'");
            a->esgn = is_signed_var(elems[0]);
            Arr* p = a.get();
            arrs_.push_back(std::move(a));
            arr_by_node_[v] = p;
            Ref rf;
            rf.arr = p;
            scope_names_[scope][name] = rf;
            return;
        }
        int64_t sz = v->get_field_int("VpiSize");
        if (sz <= 0) sz = 1;
        if (sz > static_cast<int64_t>(kMaxWidth)) {
            err("signal '" + name + "' is " + std::to_string(sz) + " bits wide (max 64 supported)");
            sz = kMaxWidth;
        }
        std::string cpp = local ? ("lv" + std::to_string(next_name_++) + "_" + sanitize(name))
                                : ("s" + std::to_string(next_name_++) + "_" + sanitize(name));
        Sig* s = new_sig(v, cpp, static_cast<uint32_t>(sz), is_signed_var(v), local);
        s->init = ref1(v, "Expr");
        Ref rf;
        rf.sig = s;
        scope_names_[scope][name] = rf;
        if (local && fn) fn->locals.push_back(s);
        if (!local && s->init) init_exprs_.push_back(v);
    }

    // Registers variables declared in nested blocks / for-loops of a statement tree.
    void collect_block_vars(Node* st, Node* scope, bool local, Fn* fn) {
        if (!st) return;
        switch (st->object_type()) {
            case OT::Begin:
            case OT::NamedBegin:
                for (Node* v : lst(st, "Variables")) register_var(v, st, local, fn);
                for (Node* c : lst(st, "Stmts")) collect_block_vars(c, st, local, fn);
                break;
            case OT::ForStmt:
                for (Node* v : lst(st, "Variables")) register_var(v, st, local, fn);
                collect_block_vars(ref1(st, "VpiStmt"), st, local, fn);
                break;
            case OT::IfStmt:
            case OT::IfElse:
                collect_block_vars(ref1(st, "VpiStmt"), scope, local, fn);
                collect_block_vars(ref1(st, "VpiElseStmt"), scope, local, fn);
                break;
            case OT::CaseStmt:
                for (Node* ci : lst(st, "Case_items")) collect_block_vars(ref1(ci, "Stmt"), scope, local, fn);
                break;
            case OT::WhileStmt:
            case OT::DoWhile:
            case OT::Repeat:
            case OT::ForeverStmt:
                collect_block_vars(ref1(st, "VpiStmt"), scope, local, fn);
                break;
            case OT::EventControl:
            case OT::DelayControl:
                collect_block_vars(ref1(st, "Stmt"), scope, local, fn);
                break;
            default:
                break;
        }
    }

    void register_fn(Node* f, Node* scope) {
        if (!f || fn_by_node_.count(f) || f->object_type() != OT::Function) {
            if (f && f->object_type() == OT::Task) err("tasks are not supported: '" + f->name() + "'");
            return;
        }
        auto fp = std::make_unique<Fn>();
        fp->id = next_id_++;
        const std::string name = f->name();
        fp->cpp = "fn" + std::to_string(next_name_++) + "_" + sanitize(name);
        fp->node = f;
        int64_t rw = f->get_field_int("VpiSize");
        fp->rw = static_cast<uint32_t>(std::clamp<int64_t>(rw <= 0 ? 1 : rw, 1, kMaxWidth));
        fp->rsgn = f->get_field_bool("VpiSigned");
        Fn* p = fp.get();
        fns_.push_back(std::move(fp));
        fn_by_node_[f] = p;
        Ref rf;
        rf.fn = p;
        scope_names_[scope][name] = rf;
        if (Node* rv = ref1(f, "Return")) {
            p->ret = new_sig(rv, "_ret", p->rw, p->rsgn, true);
            Ref r2;
            r2.sig = p->ret;
            scope_names_[f][name] = r2;
        }
        int pi = 0;
        for (Node* io : lst(f, "Io_decls")) {
            int64_t dir = io->get_field_int("VpiDirection");
            if (dir != V::VpiInput) {
                err("function '" + name + "': only input arguments are supported");
                continue;
            }
            int64_t w = io->get_field_int("VpiSize");
            Sig* s = new_sig(io, "a" + std::to_string(pi++), static_cast<uint32_t>(std::clamp<int64_t>(w <= 0 ? 1 : w, 1, kMaxWidth)),
                             io->get_field_bool("VpiSigned"), true);
            p->params.push_back(s);
            Ref r2;
            r2.sig = s;
            scope_names_[f][io->name()] = r2;
        }
        for (Node* v : lst(f, "Variables")) register_var(v, f, true, p);
        collect_block_vars(ref1(f, "Stmt"), f, true, p);
        res_.stats.functions++;
    }

    void walk_scope(Node* scope, Node* parent_scope) {
        (void)parent_scope;
        res_.stats.modules++;
        for (Node* v : lst(scope, "Variables")) register_var(v, scope, false, nullptr);
        for (Node* n : lst(scope, "Nets")) register_var(n, scope, false, nullptr);
        for (Node* pa : lst(scope, "Param_assigns"))
            if (Node* l = ref1(pa, "Lhs")) param_rhs_[l] = ref1(pa, "Rhs");
        for (Node* f : lst(scope, "Task_funcs")) register_fn(f, scope);
        for (Node* ca : lst(scope, "Cont_assigns")) {
            auto it = std::make_unique<Item>();
            it->k = IK::Cont;
            it->lhs = ref1(ca, "Lhs");
            it->rhs = ref1(ca, "Rhs");
            it->lscope = it->rscope = scope;
            items_.push_back(std::move(it));
            res_.stats.cont_assigns++;
        }
        for (Node* p : lst(scope, "Process")) add_process(p, scope);
        for (Node* m : lst(scope, "Modules")) {
            walk_scope(m, scope);
            add_bindings(m, scope);
        }
        for (Node* gsa : lst(scope, "Gen_scope_arrays")) {
            for (Node* gs : lst(gsa, "Gen_scopes")) {
                walk_scope(gs, scope);
            }
        }
    }

    void add_bindings(Node* child, Node* parent) {
        for (Node* port : lst(child, "Ports")) {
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
            } else {
                err("unsupported port direction on '" + port->name() + "' (inout/ref)");
                continue;
            }
            items_.push_back(std::move(it));
            res_.stats.bindings++;
        }
    }

    static void collect_edges(Node* cond, std::vector<std::pair<bool, Node*>>& out, bool& level) {
        if (!cond) {
            level = true;
            return;
        }
        if (cond->object_type() == OT::Operation) {
            int64_t t = cond->get_field_int("VpiOpType");
            auto ops = lst(cond, "Operands");
            if (t == V::VpiPosedgeOp && !ops.empty()) {
                out.emplace_back(true, ops[0]);
                return;
            }
            if (t == V::VpiNegedgeOp && !ops.empty()) {
                out.emplace_back(false, ops[0]);
                return;
            }
            if (t == V::VpiEventOrOp) {
                for (Node* o : ops) collect_edges(o, out, level);
                return;
            }
        }
        level = true;
    }

    void add_process(Node* p, Node* scope) {
        auto it = std::make_unique<Item>();
        it->lscope = it->rscope = scope;
        if (p->object_type() == OT::Initial) {
            it->k = IK::Initial;
            it->body = ref1(p, "Stmt");
            collect_block_vars(it->body, scope, false, nullptr);
            items_.push_back(std::move(it));
            return;
        }
        if (p->object_type() != OT::Always) return;
        int64_t at = p->get_field_int("VpiAlwaysType");
        Node* st = ref1(p, "Stmt");
        if (at == V::VpiAlwaysComb || at == V::VpiAlwaysLatch) {
            it->k = IK::Comb;
            it->body = st;
        } else if (st && st->object_type() == OT::EventControl) {
            std::vector<std::pair<bool, Node*>> edges;
            bool level = false;
            collect_edges(ref1(st, "VpiCondition"), edges, level);
            if (!ref1(st, "VpiCondition")) {
                it->k = IK::Comb;
                it->body = ref1(st, "Stmt");
            } else if (!edges.empty() && !level) {
                it->k = IK::Seq;
                it->edges = std::move(edges);
                it->body = ref1(st, "Stmt");
            } else if (edges.empty()) {
                it->k = IK::Comb;
                it->body = ref1(st, "Stmt");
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
        items_.push_back(std::move(it));
    }

    // ---------------- name resolution ----------------
    Ref lookup_name(const std::string& name, const Node* from) {
        for (const Node* p = from; p; p = p->parent) {
            auto it = scope_names_.find(p);
            if (it != scope_names_.end()) {
                auto jt = it->second.find(name);
                if (jt != it->second.end()) return jt->second;
            }
        }
        if (cur_fn_) {
            auto it = scope_names_.find(cur_fn_->node);
            if (it != scope_names_.end()) {
                auto jt = it->second.find(name);
                if (jt != it->second.end()) return jt->second;
            }
        }
        for (const Node* p = cur_scope_; p; p = p->parent) {
            auto it = scope_names_.find(p);
            if (it != scope_names_.end()) {
                auto jt = it->second.find(name);
                if (jt != it->second.end()) return jt->second;
            }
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
                case OT::RefObj: {
                    Ref r = resolve_actual(actual->get_field_ref("Actual_group"), actual->name(), actual);
                    return r;
                }
                case OT::Parameter:
                case OT::TypeParameter: {
                    Ref r;
                    r.param = actual;
                    return r;
                }
                case OT::BitSelect:
                case OT::PartSelect:
                case OT::IndexedPartSelect:
                case OT::Operation: {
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
        int64_t size = c->get_field_int("VpiSize");
        cv.sgn = c->get_field_int("VpiConstType") == V::VpiIntConst || ts_signed(c);
        auto digits = [&](int base, int bits) -> bool {
            uint64_t acc = 0;
            for (char ch : rest) {
                if (ch == '_') continue;
                unsigned d = 0;
                if (ch >= '0' && ch <= '9') d = static_cast<unsigned>(ch - '0');
                else if (ch >= 'a' && ch <= 'f') d = static_cast<unsigned>(ch - 'a' + 10);
                else if (ch >= 'A' && ch <= 'F') d = static_cast<unsigned>(ch - 'A' + 10);
                if (d >= static_cast<unsigned>(base)) d = 0; // x / z -> 0 in 2-state
                if (acc > (~uint64_t{0} - d) / static_cast<unsigned>(base)) return false;
                acc = acc * static_cast<unsigned>(base) + d;
            }
            (void)bits;
            cv.v = acc;
            return true;
        };
        if (pre == "INT") {
            cv.v = static_cast<uint64_t>(std::strtoll(rest.c_str(), nullptr, 10));
            cv.sgn = true;
        } else if (pre == "UINT" || pre == "DEC") {
            cv.v = std::strtoull(rest.c_str(), nullptr, 10);
        } else if (pre == "HEX") {
            if (!digits(16, 4)) return cv;
        } else if (pre == "BIN") {
            if (!digits(2, 1)) return cv;
        } else if (pre == "OCT") {
            if (!digits(8, 3)) return cv;
        } else {
            return cv;
        }
        if (size == -1 && pre == "BIN") {
            cv.fill = true;
            cv.w = 1;
        } else if (size > 0) {
            if (size > static_cast<int64_t>(kMaxWidth)) {
                if (cv.v != 0) return cv;
                size = 1;
            }
            cv.w = static_cast<uint32_t>(size);
        } else if (size == 0 && c->object_type() == OT::Constant && (pre == "HEX" || pre == "BIN")) {
            cv.w = 0;
        } else {
            cv.w = 32;
        }
        cv.v &= maskv(cv.w);
        cv.ok = true;
        return cv;
    }

    // ---------------- self-determined width/sign ----------------
    SW self(Node* n) {
        if (!n) return {1, false};
        if (auto it = self_memo_.find(n); it != self_memo_.end()) return it->second;
        SW r = self_impl(n);
        if (r.w > kMaxWidth) {
            err("expression wider than 64 bits (" + std::to_string(r.w) + ") is not supported");
            r.w = kMaxWidth;
        }
        self_memo_[n] = r;
        return r;
    }

    SW self_impl(Node* n) {
        switch (n->object_type()) {
            case OT::Constant: {
                ConstVal cv = parse_const(n);
                if (!cv.ok) {
                    err("unsupported constant '" + n->get_field_string("VpiValue") + "'");
                    return {1, false};
                }
                if (cv.fill) return {1, false};
                return {cv.w, cv.sgn};
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig) return {r.sig->w, r.sig->sgn};
                if (r.param) {
                    ConstVal cv = parse_const(r.param);
                    if (cv.ok) return {cv.w, cv.sgn};
                }
                err("unresolved reference '" + n->name() + "'");
                return {1, false};
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                if (b.arr) return {b.arr->ew, b.arr->esgn};
                return {1, false};
            }
            case OT::PartSelect: {
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                if (!l.ok || !r.ok) {
                    err("non-constant part-select bounds");
                    return {1, false};
                }
                int64_t a = static_cast<int64_t>(l.v), b = static_cast<int64_t>(r.v);
                return {static_cast<uint32_t>(std::max(a, b) - std::min(a, b) + 1), false};
            }
            case OT::IndexedPartSelect: {
                ConstVal w = parse_const(ref1(n, "Width_expr"));
                if (!w.ok) {
                    err("non-constant indexed part-select width");
                    return {1, false};
                }
                return {static_cast<uint32_t>(w.v), false};
            }
            case OT::FuncCall: {
                Fn* f = resolve_fn(n);
                if (!f) return {1, false};
                return {f->rw, f->rsgn};
            }
            case OT::SysFuncCall: {
                std::string nm = n->name();
                auto args = lst(n, "Tf_call_args");
                if ((nm == "$signed" || nm == "$unsigned") && args.size() == 1) {
                    SW a = self(args[0]);
                    return {a.w, nm == "$signed"};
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
            case V::VpiWildEqOp:
            case V::VpiWildNeqOp:
            case V::VpiGtOp:
            case V::VpiGeOp:
            case V::VpiLtOp:
            case V::VpiLeOp:
            case V::VpiLogAndOp:
            case V::VpiLogOrOp:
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
            case V::VpiConditionOp: {
                SW a = self(op(1)), b = self(op(2));
                return {std::max(a.w, b.w), a.s && b.s};
            }
            case V::VpiConcatOp: {
                uint32_t tot = 0;
                for (Node* o : ops) tot += self_concat_w(o);
                return {tot == 0 ? 1u : tot, false};
            }
            case V::VpiMultiConcatOp: {
                ConstVal c = parse_const(op(0));
                if (!c.ok) {
                    err("non-constant replication count");
                    return {1, false};
                }
                uint32_t bw = self_concat_w(op(1));
                uint64_t tot = c.v * bw;
                return {tot == 0 ? 1u : static_cast<uint32_t>(std::min<uint64_t>(tot, 4096)), false};
            }
            case V::VpiCastOp: {
                int64_t sz = n->get_field_int("VpiSize");
                SW a = self(op(0));
                if (sz > 0) return {static_cast<uint32_t>(sz), a.s};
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

    static std::string fit(const std::string& c, uint32_t w, bool S, uint32_t W) {
        if (w == W) return c;
        if (w > W) return and_mask(c, W);
        if (S) {
            std::string sx = "static_cast<uint64_t>(vsim_sext(" + c + ", " + std::to_string(w) + "))";
            return W >= 64 ? sx : "(" + sx + " & " + lit(maskv(W)) + ")";
        }
        return c;
    }

    std::string rd(Sig* s) {
        if (!s->local && cur_rw_) cur_rw_->reads.insert(s->id);
        return "static_cast<uint64_t>(" + s->cpp + ")";
    }

    std::string as_i64(Node* n) {
        SW s = self(n);
        std::string c = gen(n, s.w, s.s);
        if (s.s) return "vsim_sext(" + c + ", " + std::to_string(s.w) + ")";
        return "static_cast<int64_t>(" + c + ")";
    }

    Fn* resolve_fn(Node* call) {
        Node* f = ref1(call, "Function");
        Ref r = resolve_actual(f, call->name(), call);
        if (!r.fn) {
            err("unresolved function call '" + call->name() + "'");
            return nullptr;
        }
        return r.fn;
    }

    // Value of the expression evaluated in a W-bit context with signedness S (zero-extended, < 2^W).
    std::string gen(Node* n, uint32_t W, bool S) {
        if (!n) return "0ULL";
        if (W == 0) W = 1;
        if (W > kMaxWidth) W = kMaxWidth;
        if (n->object_type() == OT::Operation) {
            auto ops = lst(n, "Operands");
            int64_t t = n->get_field_int("VpiOpType");
            auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
            switch (t) {
                case V::VpiPlusOp:
                    return gen(op(0), W, S);
                case V::VpiMinusOp:
                    return and_mask("(0ULL - " + gen(op(0), W, S) + ")", W);
                case V::VpiBitNegOp:
                    return and_mask("(~" + gen(op(0), W, S) + ")", W);
                case V::VpiAddOp:
                    return and_mask("(" + gen(op(0), W, S) + " + " + gen(op(1), W, S) + ")", W);
                case V::VpiSubOp:
                    return and_mask("(" + gen(op(0), W, S) + " - " + gen(op(1), W, S) + ")", W);
                case V::VpiMultOp:
                    return and_mask("(" + gen(op(0), W, S) + " * " + gen(op(1), W, S) + ")", W);
                case V::VpiBitAndOp:
                    return "(" + gen(op(0), W, S) + " & " + gen(op(1), W, S) + ")";
                case V::VpiBitOrOp:
                    return "(" + gen(op(0), W, S) + " | " + gen(op(1), W, S) + ")";
                case V::VpiBitXorOp:
                    return "(" + gen(op(0), W, S) + " ^ " + gen(op(1), W, S) + ")";
                case V::VpiBitXNorOp:
                    return and_mask("(~(" + gen(op(0), W, S) + " ^ " + gen(op(1), W, S) + "))", W);
                case V::VpiDivOp:
                case V::VpiModOp: {
                    const bool div = t == V::VpiDivOp;
                    std::string a = gen(op(0), W, S), b = gen(op(1), W, S);
                    if (S) {
                        return and_mask(std::string("static_cast<uint64_t>(vsim_s") + (div ? "div(" : "mod(") + "vsim_sext(" + a + ", " +
                                            std::to_string(W) + "), vsim_sext(" + b + ", " + std::to_string(W) + ")))",
                                        W);
                    }
                    return std::string("vsim_u") + (div ? "div(" : "mod(") + a + ", " + b + ")";
                }
                case V::VpiLShiftOp:
                case V::VpiArithLShiftOp: {
                    SW sb = self(op(1));
                    return and_mask("vsim_shl(" + gen(op(0), W, S) + ", " + gen(op(1), sb.w, false) + ")", W);
                }
                case V::VpiRShiftOp: {
                    SW sb = self(op(1));
                    return "vsim_shr(" + gen(op(0), W, S) + ", " + gen(op(1), sb.w, false) + ")";
                }
                case V::VpiArithRShiftOp: {
                    SW sb = self(op(1));
                    if (S) {
                        return and_mask("static_cast<uint64_t>(vsim_sar(vsim_sext(" + gen(op(0), W, S) + ", " + std::to_string(W) + "), " +
                                            gen(op(1), sb.w, false) + "))",
                                        W);
                    }
                    return "vsim_shr(" + gen(op(0), W, S) + ", " + gen(op(1), sb.w, false) + ")";
                }
                case V::VpiConditionOp: {
                    SW sc = self(op(0));
                    return "((" + gen(op(0), sc.w, false) + " != 0) ? " + gen(op(1), W, S) + " : " + gen(op(2), W, S) + ")";
                }
                default:
                    break;
            }
        }
        // Self-determined result: compute at own width, then extend/truncate to W.
        SW sw = self(n);
        std::string c = gen_self(n, sw);
        (void)S;
        return fit(c, sw.w, S && sw.s, W);
    }

    std::string gen_self(Node* n, SW sw) {
        switch (n->object_type()) {
            case OT::Constant: {
                ConstVal cv = parse_const(n);
                if (!cv.ok) return "0ULL";
                return lit(cv.v & maskv(sw.w));
            }
            case OT::RefObj: {
                Ref r = resolve_ref(n);
                if (r.sig) return rd(r.sig);
                if (r.param) {
                    ConstVal cv = parse_const(r.param);
                    if (cv.ok) return lit(cv.v & maskv(sw.w));
                }
                return "0ULL";
            }
            case OT::BitSelect: {
                Ref b = base_of(n);
                Node* idx = ref1(n, "VpiIndex");
                if (b.arr) {
                    if (cur_rw_) cur_rw_->reads.insert(b.arr->id);
                    return "vsim_ard(" + b.arr->cpp + ", " + as_i64(idx) + ", " + std::to_string(b.arr->lo) + ")";
                }
                std::string base = gen_base_value(b, n);
                return "vsim_bit(" + base + ", " + as_i64(idx) + ")";
            }
            case OT::PartSelect: {
                Ref b = base_of(n);
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                int64_t lo = static_cast<int64_t>(std::min(l.v, r.v));
                std::string base = gen_base_value(b, n);
                return and_mask("(" + base + " >> " + std::to_string(lo) + ")", sw.w);
            }
            case OT::IndexedPartSelect: {
                Ref b = base_of(n);
                std::string base = gen_base_value(b, n);
                int64_t type = n->get_field_int("VpiIndexedPartSelectType");
                std::string bx = as_i64(ref1(n, "Base_expr"));
                std::string lo = type == V::VpiNegIndexed ? "(" + bx + " - " + std::to_string(sw.w - 1) + ")" : bx;
                return and_mask("vsim_shr(" + base + ", static_cast<uint64_t>(" + lo + "))", sw.w);
            }
            case OT::FuncCall: {
                Fn* f = resolve_fn(n);
                if (!f) return "0ULL";
                gen_fn(f);
                if (cur_rw_) {
                    cur_rw_->reads.insert(f->rwset.reads.begin(), f->rwset.reads.end());
                    cur_rw_->writes.insert(f->rwset.writes.begin(), f->rwset.writes.end());
                }
                auto args = lst(n, "Tf_call_args");
                std::string call = f->cpp + "(";
                for (size_t i = 0; i < f->params.size(); ++i) {
                    if (i) call += ", ";
                    if (i >= args.size()) {
                        call += "0ULL";
                        continue;
                    }
                    SW a = self(args[i]);
                    uint32_t W = std::max(a.w, f->params[i]->w);
                    std::string v = gen(args[i], W, a.s);
                    call += and_mask(v, f->params[i]->w);
                }
                return call + ")";
            }
            case OT::SysFuncCall: {
                auto args = lst(n, "Tf_call_args");
                SW a = self(args[0]);
                return gen(args[0], a.w, a.s);
            }
            case OT::Operation:
                return gen_op_self(n, sw);
            default:
                return "0ULL";
        }
    }

    std::string gen_base_value(const Ref& b, Node* sel) {
        if (b.sig) return rd(b.sig);
        if (b.expr) {
            SW s = self(b.expr);
            return gen(b.expr, s.w, false);
        }
        if (b.param) {
            ConstVal cv = parse_const(b.param);
            if (cv.ok) return lit(cv.v);
        }
        err("unresolved select base '" + sel->name() + "'");
        return "0ULL";
    }

    std::string gen_op_self(Node* n, SW sw) {
        auto ops = lst(n, "Operands");
        int64_t t = n->get_field_int("VpiOpType");
        auto op = [&](size_t i) { return i < ops.size() ? ops[i] : nullptr; };
        switch (t) {
            case V::VpiNotOp: {
                SW a = self(op(0));
                return "static_cast<uint64_t>(" + gen(op(0), a.w, false) + " == 0)";
            }
            case V::VpiUnaryAndOp:
            case V::VpiUnaryNandOp:
            case V::VpiUnaryOrOp:
            case V::VpiUnaryNorOp:
            case V::VpiUnaryXorOp:
            case V::VpiUnaryXNorOp: {
                SW a = self(op(0));
                std::string x = gen(op(0), a.w, false);
                switch (t) {
                    case V::VpiUnaryAndOp: return "static_cast<uint64_t>(" + x + " == " + lit(maskv(a.w)) + ")";
                    case V::VpiUnaryNandOp: return "static_cast<uint64_t>(" + x + " != " + lit(maskv(a.w)) + ")";
                    case V::VpiUnaryOrOp: return "static_cast<uint64_t>(" + x + " != 0)";
                    case V::VpiUnaryNorOp: return "static_cast<uint64_t>(" + x + " == 0)";
                    case V::VpiUnaryXorOp: return "static_cast<uint64_t>(vsim_par(" + x + "))";
                    default: return "static_cast<uint64_t>(vsim_par(" + x + ") ^ 1)";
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
                SW a = self(op(0)), b = self(op(1));
                uint32_t Wc = std::max(a.w, b.w);
                bool Sc = a.s && b.s;
                std::string x = gen(op(0), Wc, Sc), y = gen(op(1), Wc, Sc);
                const char* cmp = "==";
                switch (t) {
                    case V::VpiEqOp: case V::VpiCaseEqOp: case V::VpiWildEqOp: cmp = "=="; break;
                    case V::VpiNeqOp: case V::VpiCaseNeqOp: case V::VpiWildNeqOp: cmp = "!="; break;
                    case V::VpiGtOp: cmp = ">"; break;
                    case V::VpiGeOp: cmp = ">="; break;
                    case V::VpiLtOp: cmp = "<"; break;
                    default: cmp = "<="; break;
                }
                if (Sc && (t == V::VpiGtOp || t == V::VpiGeOp || t == V::VpiLtOp || t == V::VpiLeOp)) {
                    return std::string("static_cast<uint64_t>(vsim_sext(") + x + ", " + std::to_string(Wc) + ") " + cmp + " vsim_sext(" + y + ", " +
                           std::to_string(Wc) + "))";
                }
                return "static_cast<uint64_t>(" + x + " " + cmp + " " + y + ")";
            }
            case V::VpiLogAndOp:
            case V::VpiLogOrOp: {
                SW a = self(op(0)), b = self(op(1));
                return "static_cast<uint64_t>((" + gen(op(0), a.w, false) + " != 0) " + (t == V::VpiLogAndOp ? "&&" : "||") + " (" +
                       gen(op(1), b.w, false) + " != 0))";
            }
            case V::VpiConcatOp: {
                std::vector<std::pair<std::string, uint32_t>> parts;
                for (Node* o : ops) {
                    uint32_t w = self_concat_w(o);
                    if (w == 0) continue;
                    parts.emplace_back(gen(o, w, false), w);
                }
                std::string code;
                uint32_t shift = 0;
                for (size_t i = parts.size(); i-- > 0;) {
                    std::string term = shift ? "(" + parts[i].first + " << " + std::to_string(shift) + ")" : parts[i].first;
                    code = code.empty() ? term : code + " | " + term;
                    shift += parts[i].second;
                }
                return code.empty() ? "0ULL" : "(" + code + ")";
            }
            case V::VpiMultiConcatOp: {
                ConstVal c = parse_const(op(0));
                uint32_t bw = self_concat_w(op(1));
                if (!c.ok || bw == 0) return "0ULL";
                return "vsim_rep(" + gen(op(1), bw, false) + ", " + std::to_string(bw) + ", " + std::to_string(c.v) + ")";
            }
            case V::VpiCastOp: {
                SW a = self(op(0));
                int64_t sz = n->get_field_int("VpiSize");
                if (sz > 0) return fit(gen(op(0), a.w, a.s), a.w, a.s, static_cast<uint32_t>(sz));
                return gen(op(0), a.w, a.s);
            }
            default:
                (void)sw;
                return "0ULL";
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
                    lv.sig = r.sig;
                    lv.w = r.sig->w;
                    return lv;
                }
                err("unresolved assignment target '" + n->name() + "'");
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
                return compose(sub, as_i64(idx), 1);
            }
            case OT::PartSelect: {
                Ref b = base_of(n);
                ConstVal l = parse_const(ref1(n, "Left_range"));
                ConstVal r = parse_const(ref1(n, "Right_range"));
                int64_t lo = static_cast<int64_t>(std::min(l.v, r.v));
                int64_t hi = static_cast<int64_t>(std::max(l.v, r.v));
                return compose(lv_of_base(b, n), std::to_string(lo), static_cast<uint32_t>(hi - lo + 1));
            }
            case OT::IndexedPartSelect: {
                Ref b = base_of(n);
                ConstVal w = parse_const(ref1(n, "Width_expr"));
                std::string bx = as_i64(ref1(n, "Base_expr"));
                std::string lo = n->get_field_int("VpiIndexedPartSelectType") == V::VpiNegIndexed
                                     ? "(" + bx + " - " + std::to_string(w.v - 1) + ")" : bx;
                return compose(lv_of_base(b, n), lo, static_cast<uint32_t>(w.v));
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

    // Stores `val` (already masked to lv.w) into the target.
    void emit_store(const LV& lv, const std::string& val, bool nba, bool comb, std::string& o, int in) {
        const std::string I = ind_s(in);
        if (lv.concat) {
            const std::string cv = tmp();
            o += I + "{ const uint64_t " + cv + " = " + val + ";\n";
            uint32_t off = 0;
            for (size_t i = lv.parts.size(); i-- > 0;) {
                const LV& p = lv.parts[i];
                std::string v = and_mask(off ? "(" + cv + " >> " + std::to_string(off) + ")" : cv, p.w);
                emit_store(p, v, nba, comb, o, in + 1);
                off += p.w;
            }
            o += I + "}\n";
            return;
        }
        if (lv.sig) {
            Sig* s = lv.sig;
            if (!s->local) note_write(s->id);
            if (nba && !s->local) s->nba = true;
            const bool shadow = nba && !s->local;
            const std::string tgt = shadow ? "n_" + s->cpp : s->cpp;
            const std::string T = stype(s->w);
            std::string nv;
            std::string pre;
            if (!lv.slice) {
                nv = "static_cast<" + T + ">(" + val + ")";
            } else {
                const std::string l = tmp(), m = tmp();
                pre = I + "const int64_t " + l + " = " + lv.lo + ";\n" + I + "if (" + l + " >= 0 && " + l + " < " + std::to_string(s->w) +
                      ") {\n";
                pre += I + "  const uint64_t " + m + " = (" + lit(maskv(lv.w)) + " << " + l + ") & " + lit(maskv(s->w)) + ";\n";
                nv = "static_cast<" + T + ">((static_cast<uint64_t>(" + tgt + ") & ~" + m + ") | ((" + val + " << " + l + ") & " + m + "))";
            }
            const bool tr = track_ && comb && !s->local;
            std::string body;
            if (tr) {
                const std::string nt = tmp();
                body = "const " + T + " " + nt + " = " + nv + "; if (" + tgt + " != " + nt + ") { " + tgt + " = " + nt + "; _chg = true; }";
            } else {
                body = tgt + " = " + nv + ";";
            }
            if (!s->local && s->nba && !nba && !comb) body += " n_" + s->cpp + " = " + s->cpp + ";";
            if (lv.slice) {
                o += pre + I + "  " + body + "\n" + I + "}\n";
            } else {
                o += I + body + "\n";
            }
            return;
        }
        if (lv.arr) {
            Arr* a = lv.arr;
            note_write(a->id);
            if (nba) a->nba = true;
            const std::string T = stype(a->ew);
            const std::string i = tmp();
            o += I + "{ const int64_t " + i + " = (" + lv.idx + ") - (" + std::to_string(a->lo) + "LL);\n";
            o += I + "  if (static_cast<uint64_t>(" + i + ") < " + std::to_string(a->depth) + "ULL) {\n";
            std::string mk = lit(maskv(a->ew)), vv = val;
            if (lv.slice) {
                const std::string l = tmp();
                o += I + "    const int64_t " + l + " = " + lv.lo + ";\n";
                o += I + "    if (" + l + " >= 0 && " + l + " < " + std::to_string(a->ew) + ") {\n";
                mk = "((" + lit(maskv(lv.w)) + " << " + l + ") & " + lit(maskv(a->ew)) + ")";
                vv = "((" + val + " << " + l + ") & " + mk + ")";
            }
            const std::string mt = tmp(), vt = tmp();
            o += I + "    const uint64_t " + mt + " = " + mk + "; const uint64_t " + vt + " = " + vv + ";\n";
            if (nba) {
                o += I + "    q_" + a->cpp + ".push_back({static_cast<uint32_t>(" + i + "), " + mt + ", " + vt + "});\n";
            } else if (track_ && comb) {
                const std::string nt = tmp();
                o += I + "    const " + T + " " + nt + " = static_cast<" + T + ">((static_cast<uint64_t>(" + a->cpp + "[" + i + "]) & ~" + mt +
                     ") | " + vt + ");\n";
                o += I + "    if (" + a->cpp + "[" + i + "] != " + nt + ") { " + a->cpp + "[" + i + "] = " + nt + "; _chg = true; }\n";
            } else {
                o += I + "    " + a->cpp + "[" + i + "] = static_cast<" + T + ">((static_cast<uint64_t>(" + a->cpp + "[" + i + "]) & ~" + mt + ") | " +
                     vt + ");\n";
            }
            if (lv.slice) o += I + "    }\n";
            o += I + "  }\n" + I + "}\n";
            return;
        }
    }

    void gen_assign(Node* lhs, Node* rhs, bool blocking, bool comb, std::string& o, int in, Node* lscope, Node* rscope) {
        Node* save = cur_scope_;
        cur_scope_ = lscope;
        LV lv = parse_lv(lhs);
        cur_scope_ = rscope;
        SW rs = self(rhs);
        uint32_t W = std::max(lv.w, rs.w);
        std::string v = gen(rhs, W, rs.s);
        if (W > lv.w) v = and_mask(v, lv.w);
        cur_scope_ = lscope;
        emit_store(lv, v, !blocking, comb, o, in);
        cur_scope_ = save;
    }

    // ---------------- statements ----------------
    void gen_stmt(Node* s, std::string& o, int in, bool comb) {
        if (!s) return;
        const std::string I = ind_s(in);
        switch (s->object_type()) {
            case OT::NullStmt:
                return;
            case OT::Begin:
            case OT::NamedBegin:
                o += I + "{\n";
                for (Node* c : lst(s, "Stmts")) gen_stmt(c, o, in + 1, comb);
                o += I + "}\n";
                return;
            case OT::IfStmt:
            case OT::IfElse: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "if (" + gen(c, sc.w, false) + " != 0) {\n";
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
                if (s->get_field_int("VpiCaseType") != V::VpiCaseExact) {
                    err("only exact 'case' statements are supported (casex/casez/inside)");
                    return;
                }
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                uint32_t W = sc.w;
                bool Sg = sc.s;
                for (Node* ci : lst(s, "Case_items"))
                    for (Node* e : lst(ci, "VpiExprs")) {
                        SW se = self(e);
                        W = std::max(W, se.w);
                        Sg = Sg && se.s;
                    }
                const std::string cv = tmp();
                o += I + "{ const uint64_t " + cv + " = " + gen(c, W, Sg) + ";\n";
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
                        cond += cv + " == " + gen(e, W, Sg);
                    }
                    o += I + "  " + (first ? "" : "else ") + "if (" + cond + ") {\n";
                    gen_stmt(ref1(ci, "Stmt"), o, in + 2, comb);
                    o += I + "  }\n";
                    first = false;
                }
                if (has_def) {
                    if (first) {
                        o += I + "  {\n";
                    } else {
                        o += I + "  else {\n";
                    }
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
                    o += I + "    if (!(" + gen(c, sc.w, false) + " != 0)) break;\n";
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
            case OT::WhileStmt: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                o += I + "while (" + gen(c, sc.w, false) + " != 0) {\n";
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
                o += I + "} while (" + gen(c, sc.w, false) + " != 0);\n";
                return;
            }
            case OT::Repeat: {
                Node* c = ref1(s, "VpiCondition");
                SW sc = self(c);
                const std::string r = tmp(), n = tmp();
                o += I + "for (uint64_t " + r + " = 0, " + n + " = " + gen(c, sc.w, false) + "; " + r + " < " + n + "; ++" + r + ") {\n";
                loop_labels_.push_back("");
                gen_stmt(ref1(s, "VpiStmt"), o, in + 1, comb);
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
            case OT::ReturnStmt: {
                if (!cur_fn_) {
                    err("return outside of a function");
                    return;
                }
                if (Node* v = ref1(s, "VpiCondition")) {
                    SW sv = self(v);
                    uint32_t W = std::max(sv.w, cur_fn_->rw);
                    o += I + "return " + and_mask(gen(v, W, sv.s), cur_fn_->rw) + ";\n";
                } else {
                    o += I + "return _ret & " + lit(maskv(cur_fn_->rw)) + ";\n";
                }
                return;
            }
            case OT::Assignment:
                gen_assign(ref1(s, "Lhs"), ref1(s, "Rhs"), s->get_field_bool("VpiBlocking"), comb, o, in, cur_scope_, cur_scope_);
                return;
            case OT::SysTaskCall: {
                std::string nm = s->name();
                if (nm == "$finish" || nm == "$stop" || nm == "$fatal") o += I + "_finished = true;\n";
                return;
            }
            case OT::DelayControl:
                gen_stmt(ref1(s, "Stmt"), o, in, comb);
                return;
            default:
                err(std::string("unsupported statement ") + std::string(s->class_name()));
                return;
        }
    }

    void gen_fn(Fn* f) {
        if (f->generated || f->in_progress) return;
        f->in_progress = true;
        Fn* save_fn = cur_fn_;
        RW* save_rw = cur_rw_;
        Node* save_scope = cur_scope_;
        auto save_labels = std::move(loop_labels_);
        loop_labels_.clear();
        cur_fn_ = f;
        cur_rw_ = &f->rwset;
        cur_scope_ = f->node;
        std::string body;
        gen_stmt(ref1(f->node, "Stmt"), body, 1, false);
        std::string c = "  uint64_t " + f->cpp + "(";
        for (size_t i = 0; i < f->params.size(); ++i) {
            if (i) c += ", ";
            c += "uint64_t " + f->params[i]->cpp;
        }
        c += ") {\n    uint64_t _ret = 0;\n";
        for (Sig* l : f->locals) c += "    uint64_t " + l->cpp + " = 0;\n";
        c += body;
        c += "    return _ret & " + lit(maskv(f->rw)) + ";\n  }\n";
        f->code = std::move(c);
        f->generated = true;
        f->in_progress = false;
        cur_fn_ = save_fn;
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
        std::string e = "static_cast<uint8_t>(" + c + " & 1u)";
        auto it = edge_ids_.find(e);
        if (it != edge_ids_.end()) return it->second;
        int id = static_cast<int>(edge_code_.size());
        edge_code_.push_back(e);
        edge_ids_[e] = id;
        return id;
    }

    void gen_item(Item& it) {
        it.code.clear();
        it.rw = RW{};
        it.edge_use.clear();
        cur_rw_ = &it.rw;
        cur_scope_ = it.lscope;
        cur_fn_ = nullptr;
        loop_labels_.clear();
        switch (it.k) {
            case IK::Cont:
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
                gen_stmt(it.body, it.code, 2, false);
                break;
            case IK::Initial:
                gen_stmt(it.body, it.code, 2, false);
                break;
        }
        cur_rw_ = nullptr;
    }

    void gen_all() {
        edge_code_.clear();
        edge_ids_.clear();
        for (auto& it : items_) gen_item(*it);
    }

    void order_items() {
        std::vector<int> comb;
        for (size_t i = 0; i < items_.size(); ++i) {
            Item& it = *items_[i];
            if (it.k == IK::Cont || it.k == IK::Bind || it.k == IK::Comb) {
                it.is_static = it.rw.reads.empty();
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
                    if (succ[i].insert(j).second) indeg[j]++;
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
            }
    }

    // ---------------- assembly ----------------
    std::string assemble(const std::string& cls) {
        std::string o;
        o += "// Generated by velosim_cc (direct C++26 RTL compiler). Do not edit.\n#pragma once\n";
        o += "#include <array>\n#include <bit>\n#include <cstddef>\n#include <cstdint>\n#include <vector>\n\n";
        o += "namespace vsim_rt {\n";
        o += "static inline constexpr int64_t vsim_sext_c(uint64_t v, unsigned w) { return (w == 0u || w >= 64u) ? static_cast<int64_t>(v) : static_cast<int64_t>(v << (64u - w)) >> (64u - w); }\n";
        o += "struct Nba { uint32_t idx; uint64_t mask; uint64_t val; };\n";
        o += "}\n\n";
        o += "struct " + cls + " {\n";
        o += "  using Nba = vsim_rt::Nba;\n";
        o += "  static inline int64_t vsim_sext(uint64_t v, unsigned w) { return vsim_rt::vsim_sext_c(v, w); }\n";
        o += "  static inline uint64_t vsim_shl(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : (a << s); }\n";
        o += "  static inline uint64_t vsim_shr(uint64_t a, uint64_t s) { return s >= 64u ? 0ULL : (a >> s); }\n";
        o += "  static inline int64_t vsim_sar(int64_t a, uint64_t s) { return a >> (s >= 63u ? 63u : s); }\n";
        o += "  static inline uint64_t vsim_udiv(uint64_t a, uint64_t b) { return b == 0 ? 0ULL : a / b; }\n";
        o += "  static inline uint64_t vsim_umod(uint64_t a, uint64_t b) { return b == 0 ? 0ULL : a % b; }\n";
        o += "  static inline int64_t vsim_sdiv(int64_t a, int64_t b) { return (b == 0 || (a == INT64_MIN && b == -1)) ? 0 : a / b; }\n";
        o += "  static inline int64_t vsim_smod(int64_t a, int64_t b) { return (b == 0 || (a == INT64_MIN && b == -1)) ? 0 : a % b; }\n";
        o += "  static inline uint64_t vsim_bit(uint64_t v, int64_t i) { return (i >= 0 && i < 64) ? ((v >> i) & 1u) : 0ULL; }\n";
        o += "  static inline unsigned vsim_par(uint64_t v) { return static_cast<unsigned>(std::popcount(v) & 1); }\n";
        o += "  static inline uint64_t vsim_rep(uint64_t b, unsigned w, uint64_t n) { uint64_t r = 0; for (uint64_t i = 0; i < n; ++i) r |= (i * w < 64u) ? (b << (i * w)) : 0ULL; return r; }\n";
        o += "  template <class T, size_t N> static inline uint64_t vsim_ard(const std::array<T, N>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i - lo); return k < N ? static_cast<uint64_t>(a[k]) : 0ULL; }\n";
        o += "  template <class T> static inline uint64_t vsim_ard(const std::vector<T>& a, int64_t i, int64_t lo) { const uint64_t k = static_cast<uint64_t>(i - lo); return k < a.size() ? static_cast<uint64_t>(a[k]) : 0ULL; }\n\n";
        // ports
        o += "  // ---- ports ----\n";
        for (Sig* p : top_ports_) o += "  " + stype(p->w) + " " + p->cpp + " = 0;\n";
        o += "  // ---- internal state ----\n";
        for (auto& s : sigs_) {
            if (s->local) continue;
            if (std::find(top_ports_.begin(), top_ports_.end(), s.get()) != top_ports_.end()) continue;
            o += "  " + stype(s->w) + " " + s->cpp + " = 0;\n";
        }
        for (auto& s : sigs_)
            if (!s->local && s->nba) o += "  " + stype(s->w) + " n_" + s->cpp + " = 0;\n";
        for (auto& a : arrs_) {
            if (a->depth <= 65536) o += "  std::array<" + stype(a->ew) + ", " + std::to_string(a->depth) + "> " + a->cpp + "{};\n";
            else o += "  std::vector<" + stype(a->ew) + "> " + a->cpp + ";\n";
            if (a->nba) o += "  std::vector<Nba> q_" + a->cpp + ";\n";
        }
        for (size_t i = 0; i < edge_code_.size(); ++i) o += "  uint8_t prev_e" + std::to_string(i) + " = 0;\n";
        o += "  bool _chg = false;\n  bool _finished = false;\n\n";
        // functions
        for (auto& f : fns_)
            if (f->generated) o += f->code;
        // seq blocks
        int sid = 0;
        for (auto& it : items_)
            if (it->k == IK::Seq) {
                o += "  void seq" + std::to_string(sid++) + "() {\n" + it->code + "  }\n";
            }
        // init
        o += "  void init_static() {\n";
        for (auto& it : items_)
            if (it->is_static) o += it->code;
        o += "  }\n";
        o += "  void eval_comb() {\n";
        if (cyclic_) o += "    for (int _it = 0; _it < 32; ++_it) {\n    _chg = false;\n";
        for (int i : order_) o += items_[static_cast<size_t>(i)]->code;
        if (cyclic_) o += "    if (!_chg) break;\n    }\n";
        o += "  }\n";
        // constructor
        o += "  " + cls + "() {\n";
        for (auto& a : arrs_)
            if (a->depth > 65536) o += "    " + a->cpp + ".assign(" + std::to_string(a->depth) + ", 0);\n";
        o += "    init_var_values();\n";
        for (auto& it : items_)
            if (it->k == IK::Initial) o += "    {\n" + it->code + "    }\n";
        o += "    init_static();\n    eval_comb();\n";
        for (size_t i = 0; i < edge_code_.size(); ++i) o += "    prev_e" + std::to_string(i) + " = " + edge_code_[i] + ";\n";
        o += "  }\n";
        o += "  void init_var_values() {\n";
        o += init_code_;
        o += "  }\n";
        // eval
        o += "  void snap() {\n";
        for (auto& s : sigs_)
            if (!s->local && s->nba) o += "    n_" + s->cpp + " = " + s->cpp + ";\n";
        for (auto& a : arrs_)
            if (a->nba) o += "    q_" + a->cpp + ".clear();\n";
        o += "  }\n  void commit() {\n";
        for (auto& s : sigs_)
            if (!s->local && s->nba) o += "    " + s->cpp + " = n_" + s->cpp + ";\n";
        for (auto& a : arrs_)
            if (a->nba)
                o += "    for (const Nba& w : q_" + a->cpp + ") " + a->cpp + "[w.idx] = static_cast<" + stype(a->ew) + ">((static_cast<uint64_t>(" +
                     a->cpp + "[w.idx]) & ~w.mask) | w.val);\n";
        o += "  }\n";
        o += "  void eval() {\n    eval_comb();\n";
        if (!edge_code_.empty()) {
            o += "    for (int _i = 0; _i < 8; ++_i) {\n";
            for (size_t i = 0; i < edge_code_.size(); ++i) o += "      const uint8_t c" + std::to_string(i) + " = " + edge_code_[i] + ";\n";
            int k = 0;
            std::string any;
            for (auto& it : items_) {
                if (it->k != IK::Seq) continue;
                std::string t;
                for (auto& [id, pos] : it->edge_use) {
                    if (!t.empty()) t += " || ";
                    t += pos ? "(c" + std::to_string(id) + " && !prev_e" + std::to_string(id) + ")" : "(!c" + std::to_string(id) + " && prev_e" + std::to_string(id) + ")";
                }
                o += "      const bool t" + std::to_string(k) + " = " + (t.empty() ? "false" : t) + ";\n";
                any += (any.empty() ? "" : " || ") + std::string("t") + std::to_string(k);
                ++k;
            }
            for (size_t i = 0; i < edge_code_.size(); ++i) o += "      prev_e" + std::to_string(i) + " = c" + std::to_string(i) + ";\n";
            o += "      if (!(" + (any.empty() ? std::string("false") : any) + ")) break;\n      snap();\n";
            for (int j = 0; j < k; ++j) o += "      if (t" + std::to_string(j) + ") seq" + std::to_string(j) + "();\n";
            o += "      commit();\n      eval_comb();\n    }\n";
        }
        o += "  }\n  void final() {}\n};\n";
        return o;
    }

    std::string init_code_;

    void gen_init_values() {
        std::string o;
        cur_rw_ = nullptr;
        for (Node* v : init_exprs_) {
            auto it = sig_by_node_.find(v);
            if (it == sig_by_node_.end()) continue;
            Sig* s = it->second;
            cur_scope_ = v->parent;
            SW sw = self(s->init);
            uint32_t W = std::max(s->w, sw.w);
            std::string val = gen(s->init, W, sw.s);
            if (W > s->w) val = and_mask(val, s->w);
            o += "    " + s->cpp + " = static_cast<" + stype(s->w) + ">(" + val + ");\n";
        }
        init_code_ = o;
    }
};

EmitResult Gen::run() {
    auto designs = db_.designs();
    Node* top = nullptr;
    if (!designs.empty()) {
        auto tops = designs[0]->get_field_list("TopModules");
        if (!tops.empty()) top = tops[0];
    }
    if (!top) {
        err("no top module in the elaborated design");
        return std::move(res_);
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

    walk_scope(top, nullptr);
    // Top-level ports: expose with their Verilog names for Verilator-compatible testbenches.
    for (Node* port : lst(top, "Ports")) {
        Node* low = ref1(port, "Low_conn");
        Ref r = low ? resolve_actual(low, port->name(), top) : lookup_name(port->name(), top);
        if (!r.sig) {
            err("top-level port '" + port->name() + "' has no resolvable signal (unpacked/aggregate ports are not supported)");
            continue;
        }
        r.sig->cpp = sanitize(port->name());
        top_ports_.push_back(r.sig);
        res_.stats.ports++;
    }
    res_.stats.signals = 0;
    for (auto& s : sigs_)
        if (!s->local) res_.stats.signals++;
    res_.stats.arrays = arrs_.size();

    // Pass A: discover NBA targets and read/write sets; derive evaluation order.
    gen_all();
    order_items();
    res_.stats.comb_cyclic = cyclic_;
    // Final pass: emit code (with change tracking only when the comb graph is cyclic).
    track_ = cyclic_;
    gen_all();
    gen_init_values();
    if (res_.ok()) res_.header_source = assemble(cls);
    return std::move(res_);
}

} // namespace

EmitResult emit_cpp26_model(const UhdmDatabase& db, const EmitOptions& opts) {
    Gen g(db, opts);
    return g.run();
}

} // namespace velosim::compiler
