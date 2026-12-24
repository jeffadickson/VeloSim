#include "velosim_gpu/ir.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <variant>

namespace velosim::gpu {

namespace {

struct JsonValue;
struct JsonMember;
using JsonObject = std::vector<JsonMember>;
using JsonArray = std::vector<JsonValue>;

struct JsonValue {
    std::variant<std::nullptr_t, bool, int64_t, std::string, JsonArray, JsonObject> data;

    bool is_null() const { return std::holds_alternative<std::nullptr_t>(data); }
    bool is_bool() const { return std::holds_alternative<bool>(data); }
    bool is_int() const { return std::holds_alternative<int64_t>(data); }
    bool is_string() const { return std::holds_alternative<std::string>(data); }
    bool is_array() const { return std::holds_alternative<JsonArray>(data); }
    bool is_object() const { return std::holds_alternative<JsonObject>(data); }

    bool as_bool() const { return std::get<bool>(data); }
    int64_t as_int() const { return std::get<int64_t>(data); }
    const std::string& as_string() const { return std::get<std::string>(data); }
    const JsonArray& as_array() const { return std::get<JsonArray>(data); }
    const JsonObject& as_object() const { return std::get<JsonObject>(data); }

    const JsonValue* get(const std::string& key) const;
};

// A named struct rather than std::pair: pair needs JsonValue complete, and JsonValue needs this.
struct JsonMember {
    std::string first;
    JsonValue second;
};

const JsonValue* JsonValue::get(const std::string& key) const {
    if (!is_object()) return nullptr;
    for (const auto& kv : as_object()) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

class JsonParser {
public:
    explicit JsonParser(const std::string& src) : src_(src) {}

    JsonValue parse() {
        skip_ws();
        JsonValue v = parse_value(0);
        skip_ws();
        if (pos_ != src_.size()) {
            throw std::runtime_error("Unexpected trailing characters in JSON.");
        }
        return v;
    }

private:
    const std::string& src_;
    std::size_t pos_ = 0;

    void skip_ws() {
        while (pos_ < src_.size() &&
               (src_[pos_] == ' ' || src_[pos_] == '\t' || src_[pos_] == '\n' || src_[pos_] == '\r')) {
            ++pos_;
        }
    }

    char peek() const {
        if (pos_ >= src_.size()) throw std::runtime_error("Unexpected end of JSON.");
        return src_[pos_];
    }

    char get() {
        char c = peek();
        ++pos_;
        return c;
    }

    JsonValue parse_value(int depth) {
        if (depth > kMaxIrDepth) {
            throw std::runtime_error("JSON nesting exceeds maximum depth.");
        }
        skip_ws();
        char c = peek();
        if (c == '{') return parse_object(depth + 1);
        if (c == '[') return parse_array(depth + 1);
        if (c == '"') return JsonValue{parse_string()};
        if (c == 't') { expect("true"); return JsonValue{true}; }
        if (c == 'f') { expect("false"); return JsonValue{false}; }
        if (c == 'n') { expect("null"); return JsonValue{nullptr}; }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return JsonValue{parse_int()};
        throw std::runtime_error("Invalid JSON token.");
    }

    void expect(const char* lit) {
        for (const char* p = lit; *p; ++p) {
            if (get() != *p) throw std::runtime_error(std::string("Expected literal ") + lit);
        }
    }

    std::string parse_string() {
        if (get() != '"') throw std::runtime_error("Expected '\"'.");
        std::string out;
        while (pos_ < src_.size()) {
            char c = get();
            if (c == '"') return out;
            if (c == '\\') {
                char esc = get();
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: throw std::runtime_error("Unsupported JSON escape.");
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("Unterminated JSON string.");
    }

    int64_t parse_int() {
        std::size_t start = pos_;
        if (src_[pos_] == '-') ++pos_;
        if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            throw std::runtime_error("Invalid JSON integer.");
        }
        while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
        }
        if (pos_ < src_.size() && (src_[pos_] == '.' || src_[pos_] == 'e' || src_[pos_] == 'E')) {
            throw std::runtime_error("Floating-point numbers are not supported in velosim.rtl.v1.");
        }
        return std::stoll(src_.substr(start, pos_ - start));
    }

    JsonValue parse_array(int depth) {
        if (get() != '[') throw std::runtime_error("Expected '['.");
        JsonArray arr;
        skip_ws();
        if (peek() == ']') { get(); return JsonValue{std::move(arr)}; }
        while (true) {
            arr.push_back(parse_value(depth));
            skip_ws();
            char c = get();
            if (c == ']') break;
            if (c != ',') throw std::runtime_error("Expected ',' or ']' in JSON array.");
        }
        return JsonValue{std::move(arr)};
    }

    JsonValue parse_object(int depth) {
        if (get() != '{') throw std::runtime_error("Expected '{'.");
        JsonObject obj;
        skip_ws();
        if (peek() == '}') { get(); return JsonValue{std::move(obj)}; }
        while (true) {
            skip_ws();
            std::string key = parse_string();
            for (const auto& kv : obj) {
                if (kv.first == key) {
                    throw std::runtime_error("Duplicate JSON property: " + key);
                }
            }
            skip_ws();
            if (get() != ':') throw std::runtime_error("Expected ':' in JSON object.");
            JsonValue val = parse_value(depth);
            obj.push_back(JsonMember{std::move(key), std::move(val)});
            skip_ws();
            char c = get();
            if (c == '}') break;
            if (c != ',') throw std::runtime_error("Expected ',' or '}' in JSON object.");
        }
        return JsonValue{std::move(obj)};
    }
};

const JsonValue& require_field(const JsonValue& obj, const std::string& key) {
    const JsonValue* v = obj.get(key);
    if (!v) throw std::runtime_error("Missing required field: " + key);
    return *v;
}

std::string require_string(const JsonValue& obj, const std::string& key) {
    const auto& v = require_field(obj, key);
    if (!v.is_string()) throw std::runtime_error("Field '" + key + "' must be a string.");
    return v.as_string();
}

int parse_int_field(const JsonValue& obj, const std::string& key) {
    const auto& v = require_field(obj, key);
    if (!v.is_int()) throw std::runtime_error("Field '" + key + "' must be an integer.");
    if (v.as_int() < std::numeric_limits<int>::min() || v.as_int() > std::numeric_limits<int>::max()) {
        throw std::runtime_error("Field '" + key + "' is out of range.");
    }
    return static_cast<int>(v.as_int());
}

// A field this loader does not understand could change what the design means, so it is an error.
void check_fields(const JsonValue& obj, std::initializer_list<const char*> allowed) {
    if (!obj.is_object()) throw std::runtime_error("Expected a JSON object.");
    for (const auto& kv : obj.as_object()) {
        if (std::none_of(allowed.begin(), allowed.end(), [&](const char* a) { return kv.first == a; })) {
            throw std::runtime_error("Unsupported field in GPU subset: " + kv.first);
        }
    }
}

bool is_identifier(const std::string& name) {
    if (name.empty() || name.size() > 128) return false;
    auto alpha = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    if (!alpha(name[0])) return false;
    return std::all_of(name.begin(), name.end(), [&](char c) { return alpha(c) || (c >= '0' && c <= '9'); });
}

void parse_const_bits(const std::string& bits, uint64_t& aval, uint64_t& bval) {
    if (bits.empty() || static_cast<int>(bits.size()) > kMaxGpuWordWidth) {
        throw std::runtime_error("Constant bit-width must be 1..64.");
    }
    aval = 0;
    bval = 0;
    for (char c : bits) {
        aval <<= 1;
        bval <<= 1;
        if (c == '1') {
            aval |= 1ULL;
        } else if (c == '0') {
            // 0, 0
        } else if (c == 'x' || c == 'X') {
            aval |= 1ULL;
            bval |= 1ULL;
        } else if (c == 'z' || c == 'Z') {
            bval |= 1ULL;
        } else {
            throw std::runtime_error("Invalid four-state bit literal character.");
        }
    }
}

// Operator names and meanings are those of velosim.rtl.v1 (src/VeloSim.Core/RtlDesign.cs):
// "not", "and" and "or" are logical; the bitwise forms are "bitnot", "bitand", "bitor", ...
int op_arity(const std::string& kind) {
    if (kind == "not" || kind == "bitnot" || kind == "neg" || kind == "pos" ||
        kind == "redand" || kind == "rednand" || kind == "redor" || kind == "rednor" ||
        kind == "redxor" || kind == "redxnor") {
        return 1;
    }
    if (kind == "add" || kind == "sub" || kind == "and" || kind == "or" ||
        kind == "bitand" || kind == "bitor" || kind == "bitxor" || kind == "bitxnor" ||
        kind == "shl" || kind == "shr" || kind == "eq" || kind == "neq" ||
        kind == "lt" || kind == "le" || kind == "gt" || kind == "ge" || kind == "concat") {
        return 2;
    }
    if (kind == "cond") return 3;
    return 0;
}

bool op_is_comparison(const std::string& kind) {
    return kind == "eq" || kind == "neq" || kind == "lt" || kind == "le" || kind == "gt" || kind == "ge";
}

bool op_is_scalar(const std::string& kind) {
    return op_is_comparison(kind) || kind == "not" || kind == "and" || kind == "or" ||
           kind == "redand" || kind == "rednand" || kind == "redor" || kind == "rednor" ||
           kind == "redxor" || kind == "redxnor";
}

// Widen context-determined operators to the width of the expression or assignment around them, so
// that for example the carry of an 8-bit add survives into a 9-bit target. Everything else keeps its
// own width and zero-extends, because the subset is unsigned.
void apply_context_width(Expr& e, int context) {
    if (e.value) apply_context_width(*e.value, 0);
    if (e.index) apply_context_width(*e.index, 0);
    if (e.args.empty()) return;
    if (op_is_comparison(e.kind)) {
        const int w = std::max(e.args[0]->width, e.args[1]->width);
        for (auto& a : e.args) apply_context_width(*a, w);
        return;
    }
    if (op_is_scalar(e.kind) || e.kind == "concat") {
        for (auto& a : e.args) apply_context_width(*a, 0);
        return;
    }
    e.width = std::max(e.width, context);
    if (e.kind == "shl" || e.kind == "shr") {
        apply_context_width(*e.args[0], e.width);
        apply_context_width(*e.args[1], 0);
    } else if (e.kind == "cond") {
        apply_context_width(*e.args[0], 0);
        apply_context_width(*e.args[1], e.width);
        apply_context_width(*e.args[2], e.width);
    } else {
        for (auto& a : e.args) apply_context_width(*a, e.width);
    }
}

// True when an expression can produce X or Z even if every signal is two-state.
bool can_introduce_unknown(const Expr& e) {
    if (e.kind == "const") return e.bval != 0;
    if (e.kind == "partselect" && e.left >= e.value->width) return true;
    if (e.kind == "bitselect") {
        const bool in_range = e.index->kind == "const"
            ? e.index->aval < static_cast<uint64_t>(e.value->width)
            : e.index->width <= 6 && (1 << e.index->width) <= e.value->width;
        if (!in_range) return true;
    }
    if (e.value && can_introduce_unknown(*e.value)) return true;
    if (e.index && can_introduce_unknown(*e.index)) return true;
    return std::any_of(e.args.begin(), e.args.end(), [](const auto& a) { return can_introduce_unknown(*a); });
}

void collect_reads(const Expr& e, std::set<std::size_t>& reads) {
    if (e.kind == "ref") reads.insert(e.signal_id);
    if (e.value) collect_reads(*e.value, reads);
    if (e.index) collect_reads(*e.index, reads);
    for (const auto& a : e.args) collect_reads(*a, reads);
}

struct StmtUse {
    std::set<std::size_t> reads, blocking, nba;
    bool can_introduce_unknown = false;
};

void collect_use(const Stmt& s, StmtUse& use) {
    for (const auto* e : {s.value.get(), s.condition.get()}) {
        if (!e) continue;
        collect_reads(*e, use.reads);
        use.can_introduce_unknown |= can_introduce_unknown(*e);
    }
    if (s.kind == "blocking") use.blocking.insert(s.target_id);
    if (s.kind == "nba") use.nba.insert(s.target_id);
    for (const auto& item : s.items) collect_use(*item, use);
    if (s.then_branch) collect_use(*s.then_branch, use);
    if (s.else_branch) collect_use(*s.else_branch, use);
}

// Order continuous assigns so one pass settles them, whatever order the source lists them in.
void sort_continuous(Design& d) {
    std::vector<int> writer(d.signals.size(), -1);
    for (std::size_t i = 0; i < d.continuous.size(); ++i) writer[d.continuous[i].target_id] = static_cast<int>(i);
    const std::size_t n = d.continuous.size();
    std::vector<std::vector<std::size_t>> dependents(n);
    std::vector<std::size_t> pending(n, 0), ready;
    for (std::size_t i = 0; i < n; ++i) {
        std::set<std::size_t> reads;
        collect_reads(*d.continuous[i].value, reads);
        for (std::size_t r : reads) {
            if (writer[r] < 0) continue;
            dependents[static_cast<std::size_t>(writer[r])].push_back(i);
            ++pending[i];
        }
        if (pending[i] == 0) ready.push_back(i);
    }
    std::vector<ContinuousAssign> sorted;
    for (std::size_t k = 0; k < ready.size(); ++k) {
        const std::size_t i = ready[k];
        for (std::size_t dep : dependents[i]) {
            if (--pending[dep] == 0) ready.push_back(dep);
        }
        sorted.push_back(std::move(d.continuous[i]));
    }
    if (sorted.size() != n) throw std::runtime_error("Combinational cycle in continuous assigns.");
    d.continuous = std::move(sorted);
}

// The same writer rules RtlDesign enforces, plus the clock may not be read as data.
void validate_design(Design& d) {
    StmtUse body, init;
    if (d.body) collect_use(*d.body, body);
    if (d.initialization) collect_use(*d.initialization, init);
    std::set<std::size_t> continuous_writes, continuous_reads;
    bool unknown = body.can_introduce_unknown || init.can_introduce_unknown;
    for (const auto& ca : d.continuous) {
        if (!continuous_writes.insert(ca.target_id).second) {
            throw std::runtime_error("Multiple continuous assigns to signal: " + ca.target_name);
        }
        collect_reads(*ca.value, continuous_reads);
        unknown |= can_introduce_unknown(*ca.value);
    }
    if (!d.has_clock && (!body.blocking.empty() || !body.nba.empty())) {
        throw std::runtime_error("Clockless designs require an empty body.");
    }
    if (d.has_clock) {
        const Signal& clk = d.signals[d.clock_id];
        if (clk.width != 1 || clk.direction != "input") throw std::runtime_error("Clock must be a scalar input.");
        if (body.reads.count(d.clock_id) || init.reads.count(d.clock_id) || continuous_reads.count(d.clock_id)) {
            throw std::runtime_error("GPU subset does not support reading the clock as data.");
        }
    }
    if (!init.nba.empty()) throw std::runtime_error("Initialization requires blocking assignments.");
    for (const auto& s : d.signals) {
        const bool cont = continuous_writes.count(s.id) != 0;
        const bool blocking = body.blocking.count(s.id) != 0;
        if (blocking && body.nba.count(s.id)) {
            throw std::runtime_error("Signal mixes blocking and nonblocking assignments: " + s.name);
        }
        if (cont && (blocking || body.nba.count(s.id) || init.blocking.count(s.id))) {
            throw std::runtime_error("Conflicting continuous writer: " + s.name);
        }
        if (blocking && continuous_reads.count(s.id)) {
            throw std::runtime_error("Blocking target is read by continuous logic: " + s.name);
        }
        if (init.reads.count(s.id) && (cont || s.direction == "input")) {
            throw std::runtime_error("Initialization cannot read an input or continuous target: " + s.name);
        }
    }
    if (unknown) d.all_two_state = false;
    sort_continuous(d);
}

std::unique_ptr<Expr> parse_expr(const JsonValue& j, const Design& d, int depth) {
    if (depth > kMaxIrDepth) throw std::runtime_error("Expression exceeds max depth.");
    if (!j.is_object()) throw std::runtime_error("Expression must be a JSON object.");

    auto e = std::make_unique<Expr>();
    e->kind = require_string(j, "kind");

    if (e->kind == "ref") {
        check_fields(j, {"kind", "name"});
        e->name = require_string(j, "name");
        const Signal* sig = d.find_signal(e->name);
        if (!sig) throw std::runtime_error("Unknown signal reference: " + e->name);
        e->signal_id = sig->id;
        e->width = sig->width;
        return e;
    }

    if (e->kind == "const") {
        check_fields(j, {"kind", "bits", "signed"});
        if (const auto* sg = j.get("signed")) {
            if (!sg->is_bool()) throw std::runtime_error("Constant signed must be boolean.");
            if (sg->as_bool()) throw std::runtime_error("GPU subset v0 supports unsigned constants only.");
        }
        e->bits = require_string(j, "bits");
        parse_const_bits(e->bits, e->aval, e->bval);
        e->width = static_cast<int>(e->bits.size());
        return e;
    }

    if (e->kind == "bitselect") {
        check_fields(j, {"kind", "value", "index"});
        e->value = parse_expr(require_field(j, "value"), d, depth + 1);
        e->index = parse_expr(require_field(j, "index"), d, depth + 1);
        e->width = 1;
        return e;
    }

    if (e->kind == "partselect") {
        check_fields(j, {"kind", "value", "left", "right"});
        e->value = parse_expr(require_field(j, "value"), d, depth + 1);
        e->left = parse_int_field(j, "left");
        e->right = parse_int_field(j, "right");
        if (e->right < 0 || e->left < e->right || e->left - e->right >= kMaxGpuWordWidth) {
            throw std::runtime_error("Invalid partselect bounds for GPU subset.");
        }
        e->width = e->left - e->right + 1;
        return e;
    }

    int arity = op_arity(e->kind);
    if (arity == 0) {
        throw std::runtime_error("Unsupported GPU expression kind: " + e->kind);
    }
    check_fields(j, {"kind", "args"});
    const auto& args_val = require_field(j, "args");
    if (!args_val.is_array() || static_cast<int>(args_val.as_array().size()) != arity) {
        throw std::runtime_error("Invalid arity for expression kind: " + e->kind);
    }
    for (const auto& a : args_val.as_array()) {
        e->args.push_back(parse_expr(a, d, depth + 1));
    }

    if (op_is_scalar(e->kind)) {
        e->width = 1;
    } else if (e->kind == "shl" || e->kind == "shr") {
        e->width = e->args[0]->width;
    } else if (e->kind == "cond") {
        e->width = std::max(e->args[1]->width, e->args[2]->width);
    } else if (e->kind == "concat") {
        e->width = e->args[0]->width + e->args[1]->width;
    } else if (arity == 1) {
        e->width = e->args[0]->width;
    } else {
        e->width = std::max(e->args[0]->width, e->args[1]->width);
    }
    if (e->width < 1 || e->width > kMaxGpuWordWidth) {
        throw std::runtime_error("GPU expression width must be 1..64 bits.");
    }
    return e;
}

std::unique_ptr<Stmt> parse_stmt(const JsonValue& j, const Design& d, int depth) {
    if (depth > kMaxIrDepth) throw std::runtime_error("Statement exceeds max depth.");
    if (!j.is_object()) throw std::runtime_error("Statement must be a JSON object.");

    auto s = std::make_unique<Stmt>();
    s->kind = require_string(j, "kind");

    if (s->kind == "block") {
        check_fields(j, {"kind", "items"});
        const auto& items = require_field(j, "items");
        if (!items.is_array()) throw std::runtime_error("Block items must be an array.");
        for (const auto& item : items.as_array()) {
            s->items.push_back(parse_stmt(item, d, depth + 1));
        }
        return s;
    }

    if (s->kind == "nba" || s->kind == "blocking") {
        check_fields(j, {"kind", "target", "value"});
        const auto& target = require_field(j, "target");
        if (!target.is_object() || require_string(target, "kind") != "ref") {
            throw std::runtime_error("GPU subset currently requires direct signal ref assignment targets.");
        }
        s->target_name = require_string(target, "name");
        const Signal* sig = d.find_signal(s->target_name);
        if (!sig) throw std::runtime_error("Unknown assignment target signal: " + s->target_name);
        if (sig->direction == "input") {
            throw std::runtime_error("Cannot assign to input signal: " + s->target_name);
        }
        s->target_id = sig->id;
        s->value = parse_expr(require_field(j, "value"), d, depth + 1);
        apply_context_width(*s->value, sig->width);
        return s;
    }

    if (s->kind == "if") {
        check_fields(j, {"kind", "condition", "then", "else"});
        s->condition = parse_expr(require_field(j, "condition"), d, depth + 1);
        apply_context_width(*s->condition, 0);
        s->then_branch = parse_stmt(require_field(j, "then"), d, depth + 1);
        s->else_branch = parse_stmt(require_field(j, "else"), d, depth + 1);
        return s;
    }

    throw std::runtime_error("Unsupported GPU statement kind: " + s->kind);
}

} // namespace

LoadResult load_rtl_json(const std::string& json_text) {
    LoadResult res;
    if (json_text.size() > kMaxIrBytes) {
        res.error = "RTL JSON exceeds 4 MiB transport bound.";
        return res;
    }
    try {
        JsonParser parser(json_text);
        JsonValue root = parser.parse();
        if (!root.is_object()) {
            res.error = "RTL JSON root must be an object.";
            return res;
        }

        Design d;
        d.format = require_string(root, "format");
        if (d.format != "velosim.rtl.v1") {
            res.error = "Unsupported RTL format (expected velosim.rtl.v1): " + d.format;
            return res;
        }

        for (const auto& kv : root.as_object()) {
            for (const char* name : {"covergroups", "properties", "named_events"}) {
                if (kv.first == name && !(kv.second.is_array() && kv.second.as_array().empty())) {
                    res.error = std::string("GPU subset v0 does not lower ") + name + ".";
                    return res;
                }
            }
        }
        check_fields(root, {"format", "signals", "memories", "continuous", "clock", "body", "combinational",
                            "initialization", "covergroups", "properties", "named_events"});

        if (const auto* mems = root.get("memories")) {
            if (!mems->is_array() || !mems->as_array().empty()) {
                res.error = "GPU subset v0 does not yet lower memories.";
                return res;
            }
        }
        if (const auto* comb = root.get("combinational")) {
            if (!comb->is_array() || !comb->as_array().empty()) {
                res.error = "GPU subset v0 does not yet lower combinational blocks (use continuous assigns or clocked body).";
                return res;
            }
        }

        const auto& sigs = require_field(root, "signals");
        if (!sigs.is_array() || sigs.as_array().empty()) {
            res.error = "RTL design must declare at least one signal.";
            return res;
        }
        for (const auto& sv : sigs.as_array()) {
            Signal s;
            check_fields(sv, {"name", "width", "direction", "path", "signed", "two_state"});
            s.name = require_string(sv, "name");
            // The name is written into the shader as a comment, so it must not be able to end one.
            if (!is_identifier(s.name)) throw std::runtime_error("Invalid signal name.");
            s.width = parse_int_field(sv, "width");
            if (s.width < 1 || s.width > kMaxGpuWordWidth) {
                res.error = "GPU subset supports signal widths 1..64 bits (got " + std::to_string(s.width) + ").";
                return res;
            }
            s.direction = require_string(sv, "direction");
            if (s.direction != "input" && s.direction != "output" && s.direction != "internal") {
                throw std::runtime_error("Invalid signal direction: " + s.direction);
            }
            if (const auto* ts = sv.get("two_state")) {
                if (!ts->is_bool()) throw std::runtime_error("Signal two_state must be boolean.");
                s.two_state = ts->as_bool();
            }
            if (const auto* sg = sv.get("signed")) {
                if (!sg->is_bool()) throw std::runtime_error("Signal signed must be boolean.");
                s.is_signed = sg->as_bool();
                if (s.is_signed) {
                    res.error = "GPU subset v0 supports unsigned signals only.";
                    return res;
                }
            }
            if (!s.two_state) d.all_two_state = false;
            if (d.signal_map.count(s.name)) {
                res.error = "Duplicate signal declaration: " + s.name;
                return res;
            }
            s.id = d.signals.size();
            d.signal_map[s.name] = s.id;
            d.signals.push_back(std::move(s));
        }

        if (const auto* clk = root.get("clock")) {
            if (!clk->is_null()) {
                if (!clk->is_string()) throw std::runtime_error("clock must be a string.");
                d.clock_name = clk->as_string();
                const Signal* csig = d.find_signal(d.clock_name);
                if (!csig) {
                    res.error = "Declared clock signal not found: " + d.clock_name;
                    return res;
                }
                d.has_clock = true;
                d.clock_id = csig->id;
            }
        }

        if (const auto* cont = root.get("continuous")) {
            if (!cont->is_array()) throw std::runtime_error("continuous must be an array.");
            for (const auto& c : cont->as_array()) {
                ContinuousAssign ca;
                check_fields(c, {"target", "value"});
                const auto& target = require_field(c, "target");
                if (!target.is_object() || require_string(target, "kind") != "ref") {
                    throw std::runtime_error("Continuous assign target must be a signal ref.");
                }
                ca.target_name = require_string(target, "name");
                const Signal* sig = d.find_signal(ca.target_name);
                if (!sig) throw std::runtime_error("Unknown continuous assign target: " + ca.target_name);
                if (sig->direction == "input") {
                    throw std::runtime_error("Cannot assign to input signal: " + ca.target_name);
                }
                ca.target_id = sig->id;
                ca.value = parse_expr(require_field(c, "value"), d, 0);
                apply_context_width(*ca.value, sig->width);
                d.continuous.push_back(std::move(ca));
            }
        }

        if (const auto* init = root.get("initialization")) {
            if (!init->is_null()) {
                d.initialization = parse_stmt(*init, d, 0);
            }
        }

        if (const auto* body = root.get("body")) {
            if (!body->is_null()) {
                d.body = parse_stmt(*body, d, 0);
            }
        }

        validate_design(d);
        res.ok = true;
        res.design = std::move(d);
    } catch (const std::exception& ex) {
        res.ok = false;
        res.error = ex.what();
    }
    return res;
}

LoadResult load_rtl_file(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        LoadResult res;
        res.error = "Failed to open RTL JSON file: " + path;
        return res;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return load_rtl_json(oss.str());
}

Design make_builtin_ca90_150_design() {
    // 64-bit maximal-length Rule 90/150 LHCA matching jeffadickson/random-verilog:
    //   RULE_MASK = 64'h4797_B2C9_5720_7246
    //   s_next = (s << 1) ^ (s >> 1) ^ (s & RULE_MASK)
    const std::string json = R"({
      "format": "velosim.rtl.v1",
      "signals": [
        {"name": "clk", "width": 1, "direction": "input", "two_state": true},
        {"name": "state", "width": 64, "direction": "output", "two_state": true}
      ],
      "memories": [],
      "initialization": {"kind": "block", "items": []},
      "continuous": [],
      "combinational": [],
      "clock": "clk",
      "body": {
        "kind": "nba",
        "target": {"kind": "ref", "name": "state"},
        "value": {
          "kind": "bitxor",
          "args": [
            {
              "kind": "bitxor",
              "args": [
                {"kind": "shl", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "00000001"}]},
                {"kind": "shr", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "00000001"}]}
              ]
            },
            {
              "kind": "bitand",
              "args": [
                {"kind": "ref", "name": "state"},
                {"kind": "const", "bits": "0100011110010111101100101100100101010111001000000111001001000110"}
              ]
            }
          ]
        }
      }
    })";
    auto res = load_rtl_json(json);
    if (!res.ok) {
        throw std::runtime_error("Internal error building builtin CA 90/150 design: " + res.error);
    }
    return std::move(res.design);
}

} // namespace velosim::gpu
