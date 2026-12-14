#include "velosim_gpu/ir.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <variant>

namespace velosim::gpu {

namespace {

struct JsonValue;
using JsonObject = std::vector<std::pair<std::string, JsonValue>>;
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

    const JsonValue* get(const std::string& key) const {
        if (!is_object()) return nullptr;
        for (const auto& kv : as_object()) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }
};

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
            obj.emplace_back(std::move(key), std::move(val));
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
    return static_cast<int>(v.as_int());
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

int op_arity(const std::string& kind) {
    if (kind == "not" || kind == "lnot" || kind == "neg" || kind == "pos" ||
        kind == "red_and" || kind == "red_or" || kind == "red_xor") {
        return 1;
    }
    if (kind == "add" || kind == "sub" || kind == "and" || kind == "or" ||
        kind == "xor" || kind == "xnor" || kind == "shl" || kind == "shr" ||
        kind == "eq" || kind == "ne" || kind == "lt" || kind == "le" ||
        kind == "gt" || kind == "ge" || kind == "land" || kind == "lor" ||
        kind == "concat") {
        return 2;
    }
    if (kind == "cond") return 3;
    return 0;
}

bool op_is_scalar(const std::string& kind) {
    return kind == "lnot" || kind == "red_and" || kind == "red_or" || kind == "red_xor" ||
           kind == "eq" || kind == "ne" || kind == "lt" || kind == "le" ||
           kind == "gt" || kind == "ge" || kind == "land" || kind == "lor";
}

std::unique_ptr<Expr> parse_expr(const JsonValue& j, const Design& d, int depth) {
    if (depth > kMaxIrDepth) throw std::runtime_error("Expression exceeds max depth.");
    if (!j.is_object()) throw std::runtime_error("Expression must be a JSON object.");

    auto e = std::make_unique<Expr>();
    e->kind = require_string(j, "kind");

    if (e->kind == "ref") {
        e->name = require_string(j, "name");
        const Signal* sig = d.find_signal(e->name);
        if (!sig) throw std::runtime_error("Unknown signal reference: " + e->name);
        e->signal_id = sig->id;
        e->width = sig->width;
        return e;
    }

    if (e->kind == "const") {
        e->bits = require_string(j, "bits");
        parse_const_bits(e->bits, e->aval, e->bval);
        e->width = static_cast<int>(e->bits.size());
        return e;
    }

    if (e->kind == "bitselect") {
        e->value = parse_expr(require_field(j, "value"), d, depth + 1);
        e->index = parse_expr(require_field(j, "index"), d, depth + 1);
        e->width = 1;
        return e;
    }

    if (e->kind == "partselect") {
        e->value = parse_expr(require_field(j, "value"), d, depth + 1);
        e->left = parse_int_field(j, "left");
        e->right = parse_int_field(j, "right");
        if (e->right < 0 || e->left < e->right || (e->left - e->right + 1) > kMaxGpuWordWidth) {
            throw std::runtime_error("Invalid partselect bounds for GPU subset.");
        }
        e->width = e->left - e->right + 1;
        return e;
    }

    int arity = op_arity(e->kind);
    if (arity == 0) {
        throw std::runtime_error("Unsupported GPU expression kind: " + e->kind);
    }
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
        const auto& items = require_field(j, "items");
        if (!items.is_array()) throw std::runtime_error("Block items must be an array.");
        for (const auto& item : items.as_array()) {
            s->items.push_back(parse_stmt(item, d, depth + 1));
        }
        return s;
    }

    if (s->kind == "nba" || s->kind == "blocking") {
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
        return s;
    }

    if (s->kind == "if") {
        s->condition = parse_expr(require_field(j, "condition"), d, depth + 1);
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
            s.name = require_string(sv, "name");
            s.width = parse_int_field(sv, "width");
            if (s.width < 1 || s.width > kMaxGpuWordWidth) {
                res.error = "GPU subset supports signal widths 1..64 bits (got " + std::to_string(s.width) + ").";
                return res;
            }
            s.direction = require_string(sv, "direction");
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
                const auto& target = require_field(c, "target");
                if (!target.is_object() || require_string(target, "kind") != "ref") {
                    throw std::runtime_error("Continuous assign target must be a signal ref.");
                }
                ca.target_name = require_string(target, "name");
                const Signal* sig = d.find_signal(ca.target_name);
                if (!sig) throw std::runtime_error("Unknown continuous assign target: " + ca.target_name);
                ca.target_id = sig->id;
                ca.value = parse_expr(require_field(c, "value"), d, 0);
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
          "kind": "xor",
          "args": [
            {
              "kind": "xor",
              "args": [
                {"kind": "shl", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "00000001"}]},
                {"kind": "shr", "args": [{"kind": "ref", "name": "state"}, {"kind": "const", "bits": "00000001"}]}
              ]
            },
            {
              "kind": "and",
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
