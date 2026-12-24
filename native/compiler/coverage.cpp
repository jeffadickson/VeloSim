// Finds the coverage points of an elaborated design and decides where each one is counted.
//
// The report format, the point names and the rules for what counts as a point follow Verilator, so that its data
// files and VeloSim's can be read by the same tools. A point is counted when control enters the code it describes.
// Verilator counts at the end of that code instead, which differs only if the code is left early.
#include "coverage.hpp"
#include "coverage_machines.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace velosim::compiler {
namespace {

using namespace vfe::uhdm;
using namespace coverage;

struct Place {
    std::string file;
    uint32_t line = 0, column = 0;
};

/// Calls `visit(child, field)` for the nodes that `n` owns, in declaration order of its fields.
template <class Visit>
void each_child(const Node* n, Visit visit) {
    static std::unordered_map<const UhdmClassSpec*, std::vector<std::pair<size_t, std::string>>> layouts;
    auto [it, fresh] = layouts.try_emplace(n->spec());
    if (fresh) {
        const auto* spec = n->spec();
        for (size_t c = 0; c < spec->chain_ids.size(); ++c) {
            const auto* base = UhdmSchema::by_class_id(spec->chain_ids[c]);
            for (size_t f = 0; f < base->fields.size(); ++f) {
                const std::string name(base->fields[f].name);
                const bool link = name.find("Actual") != std::string::npos || name.ends_with("ypespec") ||
                                  name.ends_with("ypespecs") || name == "Function" || name == "Task" || name == "Class_defn" ||
                                  name == "Attributes" || name == "VpiParent" || name == "Instance" || name == "Module_inst";
                if (!link) it->second.emplace_back(spec->chain_field_bases[c] + f, name);
            }
        }
    }
    // Later visits may add layouts, but map nodes stay in place.
    const auto& layout = it->second;
    for (const auto& [slot, name] : layout) {
        const auto& value = n->flat_values()[slot];
        if (const auto* one = std::get_if<Node*>(&value)) {
            if (*one) visit(*one, std::string_view(name));
        } else if (const auto* many = std::get_if<std::vector<Node*>>(&value)) {
            for (Node* child : *many)
                if (child) visit(child, std::string_view(name));
        }
    }
}

/// Whether evaluating the expression again could have effects or another result.
bool calls(const Node* n) {
    bool found = n->object_type() == OT::FuncCall || n->object_type() == OT::MethodFuncCall || n->object_type() == OT::SysFuncCall;
    each_child(n, [&](const Node* child, std::string_view) { found = found || calls(child); });
    return found;
}

/// Shell-style match with * and ?.
bool wild_match(std::string_view text, std::string_view pattern) {
    size_t t = 0, p = 0, star = std::string_view::npos, mark = 0;
    while (t < text.size()) {
        if (p < pattern.size() && (pattern[p] == '?' || (pattern[p] == text[t] && pattern[p] != '*'))) { ++t; ++p; }
        else if (p < pattern.size() && pattern[p] == '*') { star = p++; mark = t; }
        else if (star != std::string_view::npos) { p = star + 1; t = ++mark; }
        else return false;
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

/// Source lines by file, to find tokens whose positions the graph does not carry.
class SourceText {
public:
    /// The next token at or after a position, skipping blanks, comments and closing parentheses.
    std::optional<Place> token_after(const std::string& file, uint32_t line, uint32_t column) {
        return scan(file, line, column, [](std::string_view rest, char) { return rest.front() != ')'; });
    }
    std::optional<Place> find(const std::string& file, uint32_t line, uint32_t column, std::string_view word) {
        const auto letter = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$'; };
        return scan(file, line, column, [&](std::string_view rest, char before) {
            return rest.starts_with(word) &&
                   (!letter(word.front()) || (!letter(before) && (rest.size() == word.size() || !letter(rest[word.size()]))));
        });
    }

    /// The plain decimal number that a parameter declared here has by default, if it is one.
    std::optional<int64_t> default_number(const std::string& file, uint32_t line, uint32_t column) {
        std::string_view text = row(file, line);
        if (!column || column > text.size()) return {};
        text = text.substr(column - 1);
        const auto from = text.find_first_not_of(" \t", std::min(text.find('='), text.size() - 1) + 1);
        if (from == std::string_view::npos) return {};
        text = text.substr(from);
        int64_t number = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
        const auto next = text.find_first_not_of(" \t\r", static_cast<size_t>(end - text.data()));
        if (error != std::errc{} || (next != std::string_view::npos && text.find_first_of(",;)/", next) != next)) return {};
        return number;
    }

    /// What stands on the same line or an earlier one before a position, up to the last few characters.
    std::string before(const std::string& file, uint32_t line, uint32_t column) {
        for (uint32_t at = line; at >= 1; --at) {
            std::string_view text = row(file, at);
            if (at == line) text = text.substr(0, column ? column - 1 : 0);
            if (const auto comment = text.find("//"); comment != std::string_view::npos) text = text.substr(0, comment);
            if (const auto last = text.find_last_not_of(" \t\r"); last != std::string_view::npos) return std::string(text.substr(0, last + 1));
        }
        return {};
    }

    std::string_view row(const std::string& file, uint32_t line) {
        const auto& text = lines(file);
        return line >= 1 && line <= text.size() ? std::string_view(text[line - 1]) : std::string_view{};
    }

private:
    template <class Accept>
    std::optional<Place> scan(const std::string& file, uint32_t line, uint32_t column, Accept accept) {
        const auto& text = lines(file);
        bool comment = false;
        const uint32_t last = std::min<uint32_t>(static_cast<uint32_t>(text.size()), line + 200);
        for (uint32_t at = line; at >= 1 && at <= last; ++at, column = 1) {
            const std::string_view row = text[at - 1];
            for (size_t i = column ? column - 1 : 0; i < row.size(); ++i) {
                const auto rest = row.substr(i);
                if (comment) {
                    if (rest.starts_with("*/")) { comment = false; ++i; }
                    continue;
                }
                if (rest.starts_with("//")) break;
                if (rest.starts_with("/*")) { comment = true; ++i; continue; }
                if (std::isspace(static_cast<unsigned char>(rest.front()))) continue;
                if (accept(rest, i ? row[i - 1] : ' ')) return Place{file, at, static_cast<uint32_t>(i + 1)};
            }
        }
        return std::nullopt;
    }
    const std::vector<std::string>& lines(const std::string& file) {
        auto [it, fresh] = files_.try_emplace(file);
        if (fresh) {
            std::ifstream in(file);
            for (std::string row; std::getline(in, row);) it->second.push_back(std::move(row));
        }
        return it->second;
    }
    std::unordered_map<std::string, std::vector<std::string>> files_;
};

/// Where coverage is switched off, from comments in the source and from configuration files.
class Rules {
public:
    void pragma(const Node* a, std::string_view name) {
        const Mark mark{a->line_no, a->column_no, name == "coverage_on"};
        if (name == "coverage_on" || name == "coverage_off") regions_[a->file].push_back(mark);
        else if (name == "coverage_block_off") block_marks_[a->file].push_back(mark);
        else machine_marks_.push_back({std::string(name), {a->file, a->line_no, a->column_no}});
    }
    /// Whether a comment about state machines stands between two places.
    bool machine_mark(std::string_view name, const Place& from, const Place& to) const {
        const auto position = [](const Place& p) { return std::pair(p.line, p.column); };
        return std::any_of(machine_marks_.begin(), machine_marks_.end(), [&](const auto& m) {
            return m.first == name && m.second.file == from.file && position(from) <= position(m.second) && position(m.second) < position(to);
        });
    }
    const std::map<std::string, RegisterModule>& register_modules() const { return register_modules_; }
    void finish() {
        const auto order = [](const Mark& a, const Mark& b) { return std::pair(a.line, a.column) < std::pair(b.line, b.column); };
        for (auto& [file, marks] : regions_) std::stable_sort(marks.begin(), marks.end(), order);
        for (auto& [file, marks] : block_marks_) std::stable_sort(marks.begin(), marks.end(), order);
    }
    bool read(const std::string& path, std::string& error);

    bool on(const std::string& file, uint32_t line, uint32_t column) const {
        if (file.starts_with("<covergroup ")) return false;  // What the front end wrote for a covergroup is not the user's code.
        for (const auto& r : off_)
            if (wild_match(file, r.file) && line >= r.first && line <= r.last) return false;
        const auto it = regions_.find(file);
        if (it == regions_.end()) return true;
        bool on = true;
        for (const auto& m : it->second) {
            if (std::pair(m.line, m.column) > std::pair(line, column)) break;
            on = m.on;
        }
        return on;
    }
    struct Mark { uint32_t line, column; bool on; };
    std::span<const Mark> block_marks(const std::string& file) const {
        const auto it = block_marks_.find(file);
        return it == block_marks_.end() ? std::span<const Mark>{} : std::span<const Mark>(it->second);
    }
    bool block_off(const std::string& module, const std::string& block, const std::string& file, uint32_t line) const {
        for (const auto& b : block_off_) {
            if (!b.module.empty()) {
                if (!b.block.empty() && !block.empty() && wild_match(module, b.module) && wild_match(block, b.block)) return true;
            } else if (wild_match(file, b.file) && line >= b.first && line <= b.last) return true;
        }
        return false;
    }
    bool module_off(const std::string& module) const {
        return std::any_of(block_off_.begin(), block_off_.end(), [&](const Rule& b) {
            return !b.module.empty() && b.block.empty() && wild_match(module, b.module);
        });
    }

private:
    struct Rule {
        std::string file, module, block;
        uint32_t first = 0, last = ~0u;
    };
    std::map<std::string, std::vector<Mark>> regions_, block_marks_;
    std::vector<Rule> off_, block_off_;
    std::vector<std::pair<std::string, Place>> machine_marks_;
    std::map<std::string, RegisterModule> register_modules_;
};

bool Rules::read(const std::string& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) { error = "cannot read coverage rules '" + path + "'"; return false; }
    std::string text((std::istreambuf_iterator<char>(in)), {});
    // Split into words, keeping quoted text in one piece.
    std::vector<std::vector<std::string>> rows(1);
    for (size_t i = 0; i < text.size();) {
        const std::string_view rest = std::string_view(text).substr(i);
        if (rest.front() == '\n') { rows.emplace_back(); ++i; }
        else if (std::isspace(static_cast<unsigned char>(rest.front()))) ++i;
        else if (rest.starts_with("//")) i = std::min(text.find('\n', i), text.size());
        else if (rest.starts_with("/*")) {
            const auto end = text.find("*/", i);
            i = end == std::string::npos ? text.size() : end + 2;
        } else if (rest.front() == '"') {
            const auto end = std::min(text.find('"', i + 1), text.size());
            rows.back().push_back(text.substr(i + 1, end - i - 1));
            i = end + 1;
        } else {
            size_t end = i;
            while (end < text.size() && !std::isspace(static_cast<unsigned char>(text[end])) && text[end] != '"') ++end;
            rows.back().push_back(text.substr(i, end - i));
            i = end;
        }
    }
    for (const auto& row : rows) {
        if (!row.empty() && row[0] == "fsm_register_wrapper") {
            std::map<std::string, std::string> words;
            for (size_t i = 1; i + 1 < row.size(); i += 2) words[row[i]] = row[i + 1];
            register_modules_[words["-module"]] = {words["-d"], words["-q"], words["-clock"], words["-reset"], words["-reset_value"]};
            continue;
        }
        if (row.empty() || (row[0] != "coverage_off" && row[0] != "coverage_block_off")) continue;
        Rule rule;
        rule.file = "*";
        for (size_t i = 1; i + 1 < row.size(); i += 2) {
            if (row[i] == "-file") rule.file = row[i + 1];
            else if (row[i] == "-module") rule.module = row[i + 1];
            else if (row[i] == "-block") rule.block = row[i + 1];
            else if (row[i] == "-lines") {
                std::string span = row[i + 1];
                while (i + 2 < row.size() && (row[i + 2] == "-" || span.ends_with('-') || row[i + 2].starts_with('-')) &&
                       row[i + 2].find_first_not_of("-0123456789") == std::string::npos)
                    span += row[++i + 1];
                const auto dash = span.find('-');
                const auto number = [&](std::string_view digits, uint32_t& value) {
                    const auto [end, code] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
                    return code == std::errc{} && end == digits.data() + digits.size();
                };
                const bool ok = number(std::string_view(span).substr(0, dash), rule.first) &&
                                (dash == std::string::npos || number(std::string_view(span).substr(dash + 1), rule.last));
                if (!ok) { error = "bad line range '" + span + "' in '" + path + "'"; return false; }
                if (dash == std::string::npos) rule.last = rule.first;
            }
        }
        (row[0] == "coverage_off" ? off_ : block_off_).push_back(std::move(rule));
    }
    return true;
}

class Planner {
public:
    Planner(const UhdmDatabase& db, const CoverageOptions& options, const std::string& root, const CoverageTypes& types)
        : db_(db), opts_(options), root_(root), types_(types) {}
    CoveragePlan run();

private:
    /// Where code sits: the names to report it under.
    struct Scope {
        Node* node = nullptr;
        std::string page;   ///< Module or class name.
        std::string hier;   ///< Instance path.
        std::string blocks; ///< Generate blocks and named blocks inside the instance.
        bool in_class = false;
        bool off = false;
    };
    /// Code that one point counts.
    struct Block {
        std::string file;
        std::set<uint32_t> lines;
        bool on = true;
    };
    /// The statement that expression points are counted with.
    struct Site {
        const Node* stmt = nullptr;
        bool after = false;
    };
    struct Term {
        Node* expr = nullptr;
        int bit = -1;
        bool value = false;
        std::string text;
    };
    using Product = std::vector<Term>;
    using Products = std::optional<std::vector<Product>>; ///< Nothing if the expression has too many or cannot be covered.
    enum class Logic { None, And, Or, Xor, Not, Implies, ReduceAnd, ReduceOr, ReduceXor };
    struct Operator { Logic logic = Logic::None; bool inverted = false; };

    const UhdmDatabase& db_;
    const CoverageOptions& opts_;
    const std::string& root_;
    const CoverageTypes& types_;
    CoveragePlan plan_;
    Rules rules_;
    SourceText source_;
    Scope scope_;
    int unnamed_ = 0; ///< Blocks without a name so far, in this module.
    std::unordered_map<std::string, int> trace_names_;
    std::unordered_set<const Node*> done_;

    // ---- positions ----
    static Place start(const Node* n) { return {n->file, n->line_no, n->column_no}; }
    Place operator_place(Node* n) {
        if (n->object_type() == OT::Operation) {
            const auto operands = list(n, "Operands");
            const auto type = n->get_field_int("VpiOpType");
            const bool infix = operands.size() >= 2 && (type == op::Cond || type == op::Implies || type == op::Iff ||
                                                        (type >= op::Sub && type <= op::BitXnor) || (type >= 41 && type <= 43) || type == 69 || type == 70);
            if (infix && operands[0]->end_line_no)
                if (auto at = source_.token_after(operands[0]->file.empty() ? n->file : operands[0]->file, operands[0]->end_line_no, operands[0]->end_column_no))
                    return *at;
        }
        return start(n);
    }
    bool covered(const Node* n) const { return covered(start(n)); }
    bool covered(const Place& at) const { return !scope_.off && rules_.on(at.file, at.line, at.column); }

    // ---- points ----
    static std::string escape(std::string_view text) {
        std::string out;
        for (const char c : text) {
            if (std::isprint(static_cast<unsigned char>(c)) && c != '%' && c != '"') out += c;
            else {
                char hex[4];
                std::snprintf(hex, sizeof hex, "%%%02X", static_cast<unsigned>(static_cast<unsigned char>(c)));
                out += hex;
            }
        }
        return out;
    }
    static std::string field(std::string_view name, std::string_view value) {
        return "\001" + std::string(name) + "\002" + escape(value);
    }
    static std::string spans(const std::set<uint32_t>& lines) {
        std::string out;
        for (auto it = lines.begin(); it != lines.end();) {
            const uint32_t first = *it;
            uint32_t last = first;
            for (++it; it != lines.end() && *it == last + 1; ++it) last = *it;
            if (!out.empty()) out += ',';
            out += std::to_string(first);
            if (last != first) out += "-" + std::to_string(last);
        }
        return out;
    }
    int add(std::string_view kind, std::string_view comment, const Place& at, const std::string& lines, uint32_t shift = 0,
            const std::string& trace = {}) {
        CoveragePlan::Point p;
        p.key = field("f", at.file) + field("l", std::to_string(at.line)) + field("n", std::to_string(at.column + shift)) +
                field("t", kind) + field("page", "v_" + std::string(kind) + "/" + scope_.page) + field("o", comment);
        if (!lines.empty()) p.key += field("S", lines);
        p.hier = scope_.hier;
        p.scope = scope_.node;
        if (opts_.trace && !trace.empty() && !scope_.in_class) {
            p.trace = "vlCoverageLineTrace_" + std::filesystem::path(at.file).stem().string() + "__" + std::to_string(at.line) + "_" + trace;
            if (kind == "user") p.trace = trace + "_vlCoverageUserTrace";
            if (const int n = trace_names_[scope_.hier + "." + p.trace]++) p.trace += "_" + std::to_string(n);
        }
        plan_.points.push_back(std::move(p));
        return static_cast<int>(plan_.points.size()) - 1;
    }
    int add_block(std::string_view comment, const Place& at, const Block& b, bool branch = false, uint32_t shift = 0) {
        return add(branch ? "branch" : "line", comment, at, spans(b.lines), shift, std::string(comment));
    }
    void count_before(const Node* stmt, int point) { plan_.statements[stmt].before.push_back({point, {}}); }
    void count_after(const Node* stmt, int point) { plan_.statements[stmt].after.push_back({point, {}}); }

    // ---- lines ----
    bool counts_lines(const Block& b, const Node* n) const { return counts_lines(b, start(n)); }
    bool counts_lines(const Block& b, const Place& at) const { return opts_.line && b.on && covered(at); }
    void track(Block& b, const Place& at) const {
        if (at.line && counts_lines(b, at) && at.file == b.file) b.lines.insert(at.line);
    }
    static Block block_at(const Node* n) { return {n->file, {}, true}; }

    // ---- expressions ----
    Operator classify(Node* n) const;
    std::optional<std::string> folded_text(const std::string& file, uint32_t line, uint32_t first, uint32_t last);
    std::string text(Node* n, uint32_t context = 0, bool real = false);
    bool can_cover(Node* n);
    Products solve(Node* n, bool goal);
    Products leaf(Node* n, bool goal, int bit = -1);
    Products either(const Products& left, const Products& right) const;
    Products both(const Products& left, const Products& right) const;
    template <class Side> Products combine(Logic logic, bool goal, Side side);
    void cover_expression(Node* n, const Site& site, const Block& b);
    void expression(Node* n, const Site& site, Block& b, bool value, bool nested = false);

    // ---- statements ----
    static bool has_timing(const Node* n);
    static bool may_finish(const Node* n);
    static bool never_ends(const Node* n);
    static const Node* first_leaf(const Node* n);
    void count_run(const Node* body, int point);
    void count_loop(const Node* body, int point);
    void statement(Node* n, Block& b);
    void statements(Node* n, Block& b);
    void if_statement(Node* n, Block& b, bool chained);
    void loop(Node* n, Block& b);
    void procedure(Node* n, Node* body, const Place& at);

    // ---- declarations ----
    std::string module_name(const Node* n);
    void initializer(Node* variable);
    void task_or_function(Node* n);
    void cover(Node* n, Node* condition, Node* action);
    struct Bit {
        std::string name;
        uint32_t offset;
    };
    static bool packed_bits(Node* type, const std::string& name, uint32_t offset, std::vector<Bit>& out);
    static uint32_t packed_width(Node* type);
    void toggles(Node* n, bool port);
    void machines(Node* n);
    void instance(Node* n, const std::string& hier);
    void items(Node* n);
    void class_definition(Node* n);
};

// ---------------------------------------------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------------------------------------------

Planner::Operator Planner::classify(Node* n) const {
    if (n->object_type() != OT::Operation) return {};
    const bool one_bit = types_.width(n) == 1;
    switch (n->get_field_int("VpiOpType")) {
        case op::LogAnd: return {Logic::And};
        case op::LogOr: return {Logic::Or};
        case op::Not: return {Logic::Not};
        case op::Implies: return {Logic::Implies};
        case op::Iff: return {Logic::Xor, true};
        case op::RedAnd: return {Logic::ReduceAnd};
        case op::RedNand: return {Logic::ReduceAnd, true};
        case op::RedOr: return {Logic::ReduceOr};
        case op::RedNor: return {Logic::ReduceOr, true};
        case op::RedXor: return {Logic::ReduceXor};
        case op::RedXnor: return {Logic::ReduceXor, true};
        case op::BitAnd: return {one_bit ? Logic::And : Logic::None};
        case op::BitOr: return {one_bit ? Logic::Or : Logic::None};
        case op::BitXor: return {one_bit ? Logic::Xor : Logic::None};
        case op::BitXnor: return {one_bit ? Logic::Xor : Logic::None, true};
        case op::BitNeg: return {one_bit ? Logic::Not : Logic::None};
        default: return {};
    }
}

/// Terms are tested apart from the statement they come from. A term with a call keeps its value from there.
bool Planner::can_cover(Node* n) {
    if (n->object_type() == OT::FuncCall) {
        const Node* f = ref(n, "Function");
        if (!f || !f->get_field_bool("VpiAutomatic")) return false;
    }
    if (n->object_type() == OT::MethodFuncCall) return false;
    if (n->object_type() == OT::SysFuncCall) {
        static const std::set<std::string> varying = {"$time", "$stime", "$realtime", "$random", "$urandom", "$urandom_range"};
        if (varying.contains(n->name())) return false;
    }
    if (const Node* actual = ref(n, "Actual_group")) {
        if (actual->object_type() == OT::ClassVar) return false;
    }
    bool ok = true;
    each_child(n, [&](Node* child, std::string_view) { ok = ok && can_cover(child); });
    return ok;
}

Planner::Products Planner::leaf(Node* n, bool goal, int bit) {
    if (!can_cover(n)) return std::nullopt;
    std::string name = text(n);
    if (bit >= 0) name += "[" + std::to_string(bit) + "]";
    return std::vector<Product>{{Term{n, bit, goal, std::move(name)}}};
}

Planner::Products Planner::either(const Products& left, const Products& right) const {
    if (!left || !right || left->size() + right->size() > opts_.expr_max) return std::nullopt;
    auto out = *right;
    out.insert(out.end(), left->begin(), left->end());
    return out;
}

Planner::Products Planner::both(const Products& left, const Products& right) const {
    if (!left || !right) return std::nullopt;
    const auto same = [](const Term& a, const Term& b) {
        if (a.expr->object_type() == OT::RefObj && b.expr->object_type() == OT::RefObj && a.bit < 0 && b.bit < 0)
            if (const Node* x = ref(a.expr, "Actual_group")) return x == ref(b.expr, "Actual_group");
        return a.text == b.text;
    };
    std::vector<Product> out;
    for (const auto& l : *left)
        for (const auto& r : *right) {
            Product all = l;
            bool possible = true;
            for (const auto& term : r) {
                bool known = false;
                for (const auto& have : l)
                    if (same(have, term)) (have.value == term.value ? known : possible) = have.value == term.value;
                if (!known) all.push_back(term);
            }
            if (possible) out.push_back(std::move(all));
            if (out.size() > opts_.expr_max) return std::nullopt;
        }
    return out;
}

/// Combines the ways to give each side a value, from `side(right, value)`, into the ways to reach `goal`.
template <class Side>
Planner::Products Planner::combine(Logic logic, bool goal, Side side) {
    switch (logic) {
        case Logic::And: return goal ? both(side(false, true), side(true, true)) : either(side(false, false), side(true, false));
        case Logic::Or: return goal ? either(side(false, true), side(true, true)) : both(side(false, false), side(true, false));
        case Logic::Implies: return goal ? either(side(false, false), side(true, true)) : both(side(false, true), side(true, false));
        default: return either(both(side(false, false), side(true, goal)), both(side(false, true), side(true, !goal)));
    }
}

/// Every set of operand values that is enough to give `n` the value `goal`.
Planner::Products Planner::solve(Node* n, bool goal) {
    const auto operands = list(n, "Operands");
    if (n->object_type() == OT::Operation && n->get_field_int("VpiOpType") == op::Cast && operands.size() == 1 &&
        types_.width(n) == types_.width(operands[0]))
        return solve(operands[0], goal);
    const auto [logic, inverted] = classify(n);
    if (inverted) goal = !goal;
    switch (logic) {
        case Logic::None: return leaf(n, goal);
        case Logic::Not: return operands.size() == 1 ? solve(operands[0], !goal) : std::nullopt;
        case Logic::And: case Logic::Or: case Logic::Xor: case Logic::Implies:
            if (operands.size() != 2) return std::nullopt;
            return combine(logic, goal, [&](bool right, bool value) { return solve(operands[right], value); });
        case Logic::ReduceAnd: case Logic::ReduceOr: case Logic::ReduceXor: {
            if (operands.size() != 1) return std::nullopt;
            const uint32_t width = types_.width(operands[0]);
            const bool parity = logic == Logic::ReduceXor;
            if (width == 0 || (parity ? width >= 31 || (1u << width) > opts_.expr_max : width + 1 > opts_.expr_max)) return std::nullopt;
            const Logic each = logic == Logic::ReduceAnd ? Logic::And : logic == Logic::ReduceOr ? Logic::Or : Logic::Xor;
            const auto from = [&](auto&& self, uint32_t bit, bool want) -> Products {
                if (bit + 1 == width) return leaf(operands[0], want, static_cast<int>(bit));
                return combine(each, want, [&](bool right, bool value) {
                    return right ? self(self, bit + 1, value) : leaf(operands[0], value, static_cast<int>(bit));
                });
            };
            return from(from, 0, goal);
        }
    }
    return std::nullopt;
}

void Planner::cover_expression(Node* n, const Site& site, const Block& b) {
    if (!opts_.expr || !b.on || !site.stmt || !covered(n) || types_.width(n) != 1) return;
    const auto to_true = solve(n, true), to_false = solve(n, false);
    if (!to_true || !to_false || to_true->size() + to_false->size() > opts_.expr_max) return;
    const Place at = operator_place(n);
    int number = 0;
    for (const auto* ways : {&*to_true, &*to_false})
        for (const auto& way : *ways) {
            std::string comment = "(";
            CoverageHit hit;
            bool after = site.after;
            for (const auto& term : way) {
                if (!hit.when.empty()) comment += " && ";
                comment += term.text + (term.value ? "==1" : "==0");
                hit.when.push_back({term.expr, term.bit, term.value});
                if (calls(term.expr)) {
                    plan_.captures.try_emplace(term.expr, static_cast<int>(plan_.captures.size()));
                    after = true;
                }
            }
            comment += ways == &*to_true ? ") => 1" : ") => 0";
            hit.point = add("expr", comment, at, {}, 0, "expr_" + std::to_string(number++));
            auto& place = plan_.statements[site.stmt];
            (after ? place.after : place.before).push_back(std::move(hit));
        }
}

/// Finds the points inside an expression. `value` tells that the expression is what an assignment stores.
void Planner::expression(Node* n, const Site& site, Block& b, bool value, bool nested) {
    const auto operands = list(n, "Operands");
    const int64_t type = n->object_type() == OT::Operation ? n->get_field_int("VpiOpType") : 0;
    if (type == op::Cond && operands.size() == 3) {
        const Place at = operator_place(n);
        if (!nested) cover_expression(operands[0], site, b);
        if (!value || scope_.in_class || !counts_lines(b, at)) { track(b, at); return; }
        // The arms are values here, so counting has to happen while the condition is evaluated.
        Block yes{at.file, {}, true}, no{at.file, {}, true};
        expression(operands[1], site, yes, true, true);
        track(yes, at);
        const Place first = operator_place(operands[1]);
        CoverageChoice choice;
        choice.yes = {add_block("cond_then", first, yes, true)};
        expression(operands[2], site, no, true, true);
        choice.no = {add_block("cond_else", first, no, true, 1)};
        plan_.choices[operands[0]] = std::move(choice);
        return;
    }
    if (const auto logic = classify(n).logic; logic != Logic::None) {
        if (!nested) cover_expression(n, site, b);
        track(b, operator_place(n));
        return;
    }
    // The clause after `with` runs for each element, in a scope of its own.
    const bool method = n->object_type() == OT::MethodFuncCall;
    each_child(n, [&](Node* child, std::string_view name) {
        if (!method || name == "Prefix" || name == "Tf_call_args") expression(child, site, b, false, nested);
    });
    track(b, operator_place(n));
}

/// The front end replaces expressions over constants by their results. Their text comes from the source instead,
/// if it is a sum, difference or call of plain numbers.
std::optional<std::string> Planner::folded_text(const std::string& file, uint32_t line, uint32_t first, uint32_t last) {
    std::string_view rest = source_.row(file, line);
    if (!first || last <= first || rest.size() + 1 < last) return std::nullopt;
    rest = rest.substr(first - 1, last - first);
    if (rest.find_first_of("$+-") == std::string_view::npos) return std::nullopt;
    const auto skip = [&] { while (rest.starts_with(' ')) rest.remove_prefix(1); };
    const auto sum = [&](auto&& self) -> std::optional<std::string> {
        const auto term = [&]() -> std::optional<std::string> {
            skip();
            if (rest.starts_with('-')) {
                rest.remove_prefix(1);
                const auto inner = self(self);
                return inner ? std::optional("(- " + *inner + ")") : std::nullopt;
            }
            if (rest.starts_with('$')) {
                const auto open = rest.find('(');
                if (open == std::string_view::npos) return std::nullopt;
                const std::string name(rest.substr(0, open));
                rest.remove_prefix(open + 1);
                std::vector<std::string> arguments;
                for (;;) {
                    auto one = self(self);
                    if (!one) return std::nullopt;
                    arguments.push_back(std::move(*one));
                    const char next = rest.empty() ? '\0' : rest.front();
                    if (next != ',' && next != ')') return std::nullopt;
                    rest.remove_prefix(1);
                    if (next == ')') break;
                }
                if (name == "$signed" || name == "$unsigned") return arguments[0];
                std::string out = name + "(";
                for (size_t i = 0; i < arguments.size(); ++i) out += (i ? ", " : "") + arguments[i];
                return out + ")";
            }
            uint32_t value = 0;
            const auto [end, code] = std::from_chars(rest.data(), rest.data() + rest.size(), value);
            if (code != std::errc{} || (end != rest.data() + rest.size() && (*end == '.' || *end == '\''))) return std::nullopt;
            rest.remove_prefix(static_cast<size_t>(end - rest.data()));
            std::ostringstream out;
            out << "32'sh" << std::hex << value;
            return out.str();
        };
        auto left = term();
        for (skip(); left && (rest.starts_with('+') || rest.starts_with('-')); skip()) {
            const char sign = rest.front();
            rest.remove_prefix(1);
            const auto right = term();
            if (!right) return std::nullopt;
            left = "(" + *left + " " + sign + " " + *right + ")";
        }
        return left;
    };
    auto out = sum(sum);
    return rest.empty() ? out : std::nullopt;
}

/// Source-like text of an operand. Operators are fully parenthesized and constants carry their type.
std::string Planner::text(Node* n, uint32_t context, bool real) {
    if (real && !types_.is_real(n)) {
        const std::string inner = text(n);
        return types_.is_signed(n) ? "$itor($signed(" + inner + "))" : "$itor(" + inner + ")";
    }
    const auto operands = list(n, "Operands");
    switch (n->object_type()) {
        case OT::Constant: {
            const std::string value = n->get_field_string("VpiValue");
            const auto colon = value.find(':');
            const std::string kind = value.substr(0, colon), digits = colon == std::string::npos ? "" : value.substr(colon + 1);
            if (n->line_no == n->end_line_no)
                if (auto written = folded_text(n->file, n->line_no, n->column_no, n->end_column_no)) return *written;
            if (kind == "STRING") return "\"" + digits + "\"";
            if (kind == "REAL") {
                double number = 0;
                std::istringstream(digits) >> number;
                std::ostringstream out;
                out << number;
                return out.str();
            }
            uint32_t width = types_.width(n);
            bool is_signed = types_.is_signed(n);
            if (context > width) { width = context; is_signed = false; }
            uint64_t bits = 0;
            int base = 10;
            if (kind == "HEX") base = 16;
            else if (kind == "BIN") base = 2;
            else if (kind == "OCT") base = 8;
            const bool negative = digits.starts_with('-');
            const auto [end, code] = std::from_chars(digits.data() + negative, digits.data() + digits.size(), bits, base);
            if (code != std::errc{} || end != digits.data() + digits.size()) return std::to_string(width) + "'h" + digits;
            if (negative) bits = ~bits + 1;
            if (width < 64) bits &= (uint64_t{1} << width) - 1;
            std::ostringstream out;
            out << width << (is_signed ? "'sh" : "'h") << std::hex << bits;
            return out.str();
        }
        case OT::Operation: {
            const int64_t type = n->get_field_int("VpiOpType");
            static const std::map<int64_t, const char*> unary = {
                {op::Minus, "-"}, {op::Plus, "+"}, {op::Not, "!"}, {op::BitNeg, "~"}, {op::RedAnd, "&"}, {op::RedNand, "~&"},
                {op::RedOr, "|"}, {op::RedNor, "~|"}, {op::RedXor, "^"}, {op::RedXnor, "~^"}};
            static const std::map<int64_t, const char*> binary = {
                {op::Sub, "-"}, {12, "/"}, {13, "%"}, {14, "=="}, {15, "!="}, {16, "==="}, {17, "!=="}, {18, ">"}, {19, ">="},
                {20, "<"}, {21, "<="}, {22, "<<"}, {23, ">>"}, {24, "+"}, {25, "*"}, {op::LogAnd, "&&"}, {op::LogOr, "||"},
                {op::BitAnd, "&"}, {op::BitOr, "|"}, {op::BitXor, "^"}, {op::BitXnor, "~^"}, {41, "<<<"}, {42, ">>>"}, {43, "**"},
                {op::Implies, "->"}, {op::Iff, "<->"}, {69, "==?"}, {70, "!=?"}};
            if (type == op::Cast && operands.size() == 1) return text(operands[0], context, real);
            if (operands.size() == 1)
                if (const auto it = unary.find(type); it != unary.end())
                    return "(" + std::string(it->second) + " " + text(operands[0], context) + ")";
            if (operands.size() == 2)
                if (const auto it = binary.find(type); it != binary.end()) {
                    const bool logical = type == op::LogAnd || type == op::LogOr || type == op::Implies || type == op::Iff;
                    const bool shift = type == 22 || type == 23 || type == 41 || type == 42;
                    const bool as_real = !logical && (types_.is_real(operands[0]) || types_.is_real(operands[1]));
                    const uint32_t width = logical || shift || as_real ? 0 : std::max({context, types_.width(operands[0]), types_.width(operands[1])});
                    return "(" + text(operands[0], width, as_real) + " " + it->second + " " + text(operands[1], width, as_real) + ")";
                }
            if (type == op::Cond && operands.size() == 3)
                return "(" + text(operands[0]) + " ? " + text(operands[1], context) + " : " + text(operands[2], context) + ")";
            std::string out = "{";
            for (size_t i = 0; i < operands.size(); ++i) out += (i ? ", " : "") + text(operands[i]);
            return out + "}";
        }
        case OT::BitSelect: case OT::IndexedPartSelect: case OT::PartSelect: case OT::VarSelect: {
            const std::string name = n->name();
            const Node* base = ref(n, "Actual_group");
            const auto number = [&](Node* e) -> std::optional<std::string> {
                if (!e || e->object_type() != OT::Constant) return std::nullopt;
                const std::string value = e->get_field_string("VpiValue");
                return value.substr(value.find(':') + 1);
            };
            // Indexes are cut to the bits that the selected object needs.
            const uint32_t bits = base ? types_.width(const_cast<Node*>(base)) : 32;
            uint32_t top = 0;
            while ((uint64_t{1} << (top + 1)) < bits) ++top;
            const std::string cut = "[" + std::to_string(top) + ":0]";
            const auto index = [&](Node* e) { return text(e) + (types_.width(e) > top + 1 ? cut : ""); };
            if (n->object_type() == OT::BitSelect) {
                Node* at = ref(n, "VpiIndex");
                const auto digits = static_cast<uint32_t>(name.size());
                if (number(at) && n->line_no == n->end_line_no)
                    if (auto written = folded_text(n->file, n->line_no, n->column_no + digits + 1, n->end_column_no - 1u))
                        return name + "[" + *written + cut + "+:1]";
                if (auto value = number(at)) return name + "[" + *value + "]";
                return at ? name + "[" + index(at) + "+:1]" : name;
            }
            if (n->object_type() == OT::PartSelect) {
                const auto left = number(ref(n, "Left_range")), right = number(ref(n, "Right_range"));
                if (left && right) return name + "[" + *left + ":" + *right + "]";
                return name;
            }
            if (n->object_type() == OT::IndexedPartSelect) {
                Node* at = ref(n, "Base_expr");
                const auto width = number(ref(n, "Width_expr"));
                const bool down = n->get_field_int("VpiIndexedPartSelectType") == 2;
                if (at && width) return name + "[" + (number(at) ? *number(at) : index(at)) + (down ? "-:" : "+:") + *width + "]";
                return name;
            }
            std::string out = name;
            for (Node* e : list(n, "Exprs")) out += "[" + (number(e) ? *number(e) : index(e)) + "]";
            return out;
        }
        case OT::FuncCall: case OT::SysFuncCall: {
            std::string out = n->name() + "(";
            // These take real numbers.
            static const std::set<std::string> math = {"$ln", "$log10", "$exp", "$sqrt", "$pow", "$floor", "$ceil", "$sin", "$cos", "$tan", "$asin",
                "$acos", "$atan", "$atan2", "$hypot", "$sinh", "$cosh", "$tanh", "$asinh", "$acosh", "$atanh"};
            const bool reals = math.contains(n->name());
            const uint32_t width = n->name() == "$bitstoreal" ? 64 : 0;
            const auto arguments = list(n, "Tf_call_args");
            if (n->name() == "$changed" && arguments.size() == 1) return "(! $stable(" + text(arguments[0]) + "))";
            if (n->name() == "$itor" && arguments.size() == 1) return text(arguments[0], 0, true);
            if (n->name() == "$pow" && arguments.size() == 2)
                return "(" + text(arguments[0], 0, true) + " ** " + text(arguments[1], 0, true) + ")";
            if ((n->name() == "$signed" || n->name() == "$unsigned") && arguments.size() == 1) return text(arguments[0]);
            const char* comma = reals ? "," : ", ";
            for (size_t i = 0; i < arguments.size(); ++i) out += (i ? comma : "") + text(arguments[i], width, reals);
            if (arguments.empty() && n->object_type() == OT::SysFuncCall) return n->name();
            return out + ")";
        }
        default: return n->name();
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Statements
// ---------------------------------------------------------------------------------------------------------------

template <class Test>
bool any_statement(const Node* n, Test test, std::unordered_set<const Node*>& seen) {
    if (!n || !seen.insert(n).second) return false;
    if (test(n)) return true;
    if (const Node* task = ref(n, "Task"))
        if (any_statement(ref(task, "Stmt"), test, seen)) return true;
    bool found = false;
    each_child(n, [&](Node* child, std::string_view) { found = found || any_statement(child, test, seen); });
    return found;
}
template <class Test>
bool any_statement(const Node* n, Test test) {
    std::unordered_set<const Node*> seen;
    return any_statement(n, test, seen);
}

bool Planner::has_timing(const Node* n) {
    return any_statement(n, [](const Node* s) {
        switch (s->object_type()) {
            case OT::DelayControl: case OT::EventControl: case OT::RepeatControl: case OT::WaitStmt: case OT::WaitFork: case OT::ForkStmt:
            case OT::NamedFork: case OT::OrderedWait: case OT::ExpectStmt: case OT::MethodTaskCall: return true;
            default: return false;
        }
    });
}
bool Planner::may_finish(const Node* n) {
    return any_statement(n, [](const Node* s) {
        if (s->object_type() != OT::SysTaskCall) return false;
        const std::string name = s->name();
        return name == "$finish" || name == "$stop" || name == "$fatal" || name == "$exit";
    });
}
bool Planner::never_ends(const Node* n) {
    return any_statement(n, [](const Node* s) { return s->object_type() == OT::ForeverStmt; });
}

const Node* Planner::first_leaf(const Node* n) {
    while (n && (n->object_type() == OT::Begin || n->object_type() == OT::NamedBegin) && !list(n, "Stmts").empty())
        n = list(n, "Stmts")[0];
    return n;
}

/// Counts one run of a body. A run that takes simulated time counts once nothing is left to wait for.
void Planner::count_run(const Node* body, int point) {
    if (!body) return;
    if (!has_timing(body)) return count_before(first_leaf(body), point);
    if (body->object_type() == OT::Begin || body->object_type() == OT::NamedBegin) {
        const auto parts = list(body, "Stmts");
        size_t last = parts.size();
        while (last > 0 && !has_timing(parts[last - 1])) --last;
        if (last < parts.size()) return count_before(first_leaf(parts[last]), point);
        return count_run(parts[last - 1], point);
    }
    if (never_ends(body)) return;
    if (body->object_type() == OT::DelayControl || body->object_type() == OT::EventControl || body->object_type() == OT::WaitStmt) {
        Node* inner = ref(body, "Stmt");
        if (!inner) inner = ref(body, "VpiStmt");
        if (inner && inner->object_type() != OT::NullStmt) return count_run(inner, point);
    }
    count_after(body, point);
}

/// Applies the switches that turn a block off, and visits the statements up to there.
void Planner::statements(Node* n, Block& b) {
    const auto parts = list(n, "Stmts");
    std::vector<Rules::Mark> marks;
    const auto within = [](const Node* s, const Rules::Mark& m) {
        return std::pair(m.line, m.column) >= std::pair<uint32_t, uint32_t>(s->line_no, s->column_no) &&
               std::pair(m.line, m.column) < std::pair<uint32_t, uint32_t>(s->end_line_no, s->end_column_no);
    };
    for (const auto& m : rules_.block_marks(n->file))
        if (within(n, m) && std::none_of(parts.begin(), parts.end(), [&](const Node* s) { return within(s, m); })) marks.push_back(m);
    for (Node* s : parts) {
        if (!marks.empty() && std::pair<uint32_t, uint32_t>(s->line_no, s->column_no) > std::pair(marks[0].line, marks[0].column)) b.on = false;
        statement(s, b);
    }
    if (!marks.empty() || rules_.block_off(scope_.page, n->object_type() == OT::NamedBegin ? n->name() : "", n->file, n->line_no)) b.on = false;
}

void Planner::if_statement(Node* n, Block& b, bool chained) {
    Node* condition = ref(n, "VpiCondition");
    Node* yes = ref(n, "VpiStmt");
    Node* no = n->object_type() == OT::IfElse ? ref(n, "VpiElseStmt") : nullptr;
    if (b.on) {
        const bool more = no && (no->object_type() == OT::IfStmt || no->object_type() == OT::IfElse);
        Block then_block = block_at(n), else_block = block_at(n);
        if (yes) statement(yes, then_block);
        track(then_block, start(n));
        if (no) {
            if (more) if_statement(no, else_block, true);
            else statement(no, else_block);
        }
        CoverageChoice missing;
        const auto arm = [&](Node* body, int point, std::vector<int>& choice) {
            if (body && body->object_type() != OT::NullStmt) count_before(first_leaf(body), point);
            else choice.push_back(point);
        };
        const bool then_on = counts_lines(then_block, n), else_on = counts_lines(else_block, n);
        const Place at = start(n);
        if (more) {
            if (then_on) arm(yes, add_block("elsif", at, then_block), missing.yes);
        } else {
            const bool branch = !(chained && no) && then_on && else_on;
            if (then_on) arm(yes, add_block("if", at, then_block, branch), missing.yes);
            if (else_on) arm(no, add_block("else", at, else_block, branch, 1), missing.no);
        }
        if (!missing.empty()) plan_.choices[condition] = std::move(missing);
    }
    if (condition) {
        Block unused = b; // The line of a condition says nothing about the code after it.
        expression(condition, {n, false}, unused, false);
    }
}

void Planner::count_loop(const Node* body, int point) {
    const bool jumps = any_statement(body, [](const Node* s) { return s->object_type() == OT::ContinueStmt; });
    if (has_timing(body) && !jumps) count_after(body, point);
    else count_before(first_leaf(body), point);
}

void Planner::loop(Node* n, Block&) {
    Block own = block_at(n);
    Node* condition = ref(n, "VpiCondition");
    Node* body = ref(n, "VpiStmt");
    if (!body) body = ref(n, "Stmt");
    const bool empty = !body || body->object_type() == OT::NullStmt ||
                       ((body->object_type() == OT::Begin || body->object_type() == OT::NamedBegin) && list(body, "Stmts").empty());
    const Place at = start(n);
    if (n->object_type() == OT::DoWhile) {
        if (body) statement(body, own);
        Block again = block_at(n);
        again.on = own.on;
        if (condition) {
            const Place test = operator_place(condition);
            track(own, test);
            CoverageChoice choice;
            if (counts_lines(own, test)) {
                const int point = add_block("block", test, own);
                if (empty) choice.yes = choice.no = {point};
                else count_loop(body, point);
            }
            expression(condition, {empty ? n : body, true}, again, false);
            if (counts_lines(again, at)) choice.yes.push_back(add_block("block", at, again));
            if (!choice.empty()) plan_.choices[condition] = std::move(choice);
        }
        return;
    }
    const auto steps = list(n, "VpiForIncStmts");
    Site site{empty ? nullptr : body, true};
    if (!steps.empty()) site.stmt = steps[steps.size() - 1];
    if (condition) {
        if (n->object_type() != OT::Repeat) expression(condition, site, own, false);
        else track(own, start(condition));
    }
    if (body) statement(body, own);
    for (Node* s : steps) statement(s, own);
    if (!counts_lines(own, at)) return;
    const int point = add_block("block", at, own);
    if (!steps.empty()) count_after(steps[steps.size() - 1], point);
    else if (!empty) count_loop(body, point);
    else if (condition && n->object_type() != OT::Repeat) plan_.choices[condition].yes.push_back(point);
}

void Planner::statement(Node* n, Block& b) {
    if (!n) return;
    const std::string blocks = scope_.blocks;
    switch (n->object_type()) {
        case OT::NullStmt: return;
        case OT::NamedBegin:
        case OT::Begin:
            if (n->object_type() == OT::NamedBegin) scope_.blocks += tail_name(n->name()) + ".";
            types_.enter(n);
            for (Node* v : list(n, "Variables")) track(b, start(v));
            statements(n, b);
            track(b, start(n));
            scope_.blocks = blocks;
            return;
        case OT::ForkStmt:
        case OT::NamedFork:
            for (Node* s : list(n, "Stmts")) statement(s, b);
            track(b, start(n));
            return;
        case OT::IfStmt:
        case OT::IfElse: if_statement(n, b, false); return;
        case OT::ForStmt:
            for (Node* s : list(n, "VpiForInitStmts")) statement(s, b);
            loop(n, b);
            return;
        case OT::WhileStmt: case OT::DoWhile: loop(n, b); return;
        case OT::Repeat:
            if (Node* count = ref(n, "VpiCondition")) expression(count, {n, false}, b, false);
            loop(n, b);
            return;
        case OT::ForeverStmt: loop(n, b); return;
        case OT::CaseStmt: {
            if (Node* value = ref(n, "VpiCondition")) expression(value, {n, false}, b, false);
            track(b, start(n));
            for (Node* item : list(n, "Case_items")) {
                if (!counts_lines(b, item)) continue;
                const auto exprs = list(item, "VpiExprs");
                Place at = start(item);
                const Node* before = exprs.empty() ? nullptr : exprs[exprs.size() - 1];
                if (auto colon = !before ? std::nullopt : before->end_line_no ? source_.find(at.file, before->end_line_no, before->end_column_no, ":")
                                                                                : source_.find(at.file, at.line, at.column, ":"))
                    at = *colon; // The default is reported at its keyword instead.
                Block own = block_at(item);
                Node* body = ref(item, "Stmt");
                statement(body, own);
                if (!counts_lines(own, at)) continue;
                track(own, at);
                if (body) count_before(first_leaf(body), add_block("case", at, own));
            }
            return;
        }
        case OT::Cover: cover(n, ref(n, "VpiProperty"), ref(n, "Stmt")); return;
        case OT::ImmediateCover: cover(n, ref(n, "Expr"), ref(n, "Stmt")); return;
        case OT::SysTaskCall:
            if (const std::string name = n->name(); name == "$stop" || name == "$fatal") { b.on = false; return; }
            break;
        default: break;
    }
    const bool assigns = n->object_type() == OT::Assignment || n->object_type() == OT::AssignStmt;
    each_child(n, [&](Node* child, std::string_view name) {
        if (name == "Stmt" || name == "VpiStmt" || name == "Else_stmt" || name == "VpiElseStmt" || name == "Stmts") statement(child, b);
        else if (name == "Assertion" || name == "Property_spec") return;
        else expression(child, {n, false}, b, assigns && name == "Rhs");
    });
    track(b, start(n));
}

void Planner::procedure(Node* n, Node* body, const Place& at) {
    Block own{at.file, {}, true};
    if (body && body->object_type() == OT::Begin && n != body && (n->object_type() == OT::Function || n->object_type() == OT::Task)) {
        // The declared body has no keywords of its own.
        types_.enter(body);
        statements(body, own);
    } else {
        statement(body, own);
    }
    if (!counts_lines(own, at)) return;
    track(own, at);
    const int point = add_block("block", at, own);
    // The first wait of an always procedure belongs to its trigger.
    while (body && body->object_type() == OT::EventControl && n->object_type() == OT::Always) body = ref(body, "Stmt");
    count_run(body, point);
}

// ---------------------------------------------------------------------------------------------------------------
// Declarations
// ---------------------------------------------------------------------------------------------------------------

/// A module's name, with the parameter values that set this instance apart.
std::string Planner::module_name(const Node* n) {
    std::string name = tail_name(n->def_name().empty() ? n->name() : n->def_name());
    std::map<char, int> used;
    std::string suffix;
    for (const Node* assign : list(n, "Param_assigns")) {
        const Node* parameter = ref(assign, "Lhs");
        if (!parameter || parameter->get_field_bool("VpiLocalParam")) continue;
        const std::string own = parameter->name();
        const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(own.empty() ? 'Z' : own[0])));
        const char letter = parameter->object_type() == OT::TypeParameter ? 'T' : upper >= 'A' && upper <= 'Z' ? upper : 'Z';
        int index = used[letter]++;
        if (!assign->get_field_bool("VpiOverriden")) continue;
        const Node* value = ref(assign, "Rhs");
        const std::string text = value ? value->get_field_string("VpiValue") : "";
        const auto colon = text.find(':');
        const std::string kind = text.substr(0, colon);
        const auto mark = [&](const std::string& spelled) {
            suffix += std::string("_") + letter;
            for (; index; index /= 26) suffix += static_cast<char>('A' + index % 25);
            suffix += spelled;
        };
        int64_t number = 0;
        const char* first = text.data() + colon + 1;
        if (colon != std::string::npos && (kind == "INT" || kind == "UINT") &&
            std::from_chars(first, text.data() + text.size(), number).ec == std::errc{}) {
            // A value written out that equals the default does not make another module.
            if (source_.default_number(parameter->file, parameter->line_no, parameter->column_no) == number) continue;
            std::ostringstream digits;
            digits << std::hex << (number < 0 ? static_cast<uint64_t>(static_cast<uint32_t>(number)) : static_cast<uint64_t>(number));
            mark(digits.str());
        } else mark("z1");
    }
    return suffix.empty() ? name : name + "_" + suffix;
}

/// A cover property, sequence or statement. It has a point of its own, whatever surrounds it.
void Planner::cover(Node* n, Node* condition, Node* action) {
    Place at = start(n);
    if (auto keyword = source_.find(at.file, at.line, at.column, "cover")) at = *keyword;
    const std::string blocks = scope_.blocks;
    if (!n->name().empty()) scope_.blocks += tail_name(n->name()) + ".";
    Block own{at.file, {}, true};
    if (condition) expression(condition, {}, own, false);
    if (action) statement(action, own);
    own.on = true;
    track(own, at);
    if (opts_.user && covered(at)) {
        // Verilator reports the names of enclosing blocks in their mangled form.
        const std::string path = scope_.blocks.substr(0, scope_.blocks.empty() ? 0 : scope_.blocks.size() - 1);
        const std::string name = tail_name(path);
        const int point = add("user", path.empty() ? "cover" : name, at, spans(own.lines), 0, path.empty() ? "cover" : name);
        if (!path.empty()) {
            auto& hier = plan_.points[static_cast<size_t>(point)].hier;
            hier += '.';
            for (const char c : path) hier += c == '.' ? "__DOT__" : c == '[' ? "__BRA__" : c == ']' ? "__KET__" : std::string(1, c);
        }
        plan_.covers[n] = point;
    }
    scope_.blocks = blocks;
}

std::optional<int64_t> constant_value(const Node* n) {
    if (!n || n->object_type() != OT::Constant) return std::nullopt;
    const std::string value = n->get_field_string("VpiValue");
    const auto colon = value.find(':');
    int64_t number = 0;
    if (colon == std::string::npos) return std::nullopt;
    const auto [end, code] = std::from_chars(value.data() + colon + 1, value.data() + value.size(), number);
    if (code != std::errc{} || end != value.data() + value.size()) return std::nullopt;
    return number;
}

struct Bounds { int64_t left, right; };
std::optional<Bounds> bounds(const Node* range) {
    const auto left = constant_value(ref(range, "Left_expr")), right = constant_value(ref(range, "Right_expr"));
    if (!left || !right) return std::nullopt;
    return Bounds{*left, *right};
}
uint32_t extent(const Bounds& b) { return static_cast<uint32_t>(std::max(b.left, b.right) - std::min(b.left, b.right) + 1); }

/// Number of bits of an integral type, or 0 for anything else.
uint32_t Planner::packed_width(Node* type) {
    std::vector<Bit> bits;
    return packed_bits(type, "", 0, bits) ? static_cast<uint32_t>(bits.size()) : 0;
}

/// Lists the bits of an integral type with their report names. Only the first member of a union counts.
bool Planner::packed_bits(Node* type, const std::string& name, uint32_t offset, std::vector<Bit>& out) {
    type = resolved_type(type);
    if (!type || out.size() > 65536) return false;
    const auto declared = list(type, "Ranges");
    std::vector<Node*> ranges(declared.begin(), declared.end());
    switch (type->object_type()) {
        case OT::LogicTypespec: case OT::BitTypespec: case OT::PackedArrayTypespec: {
            Node* element = ref(type, "Elem_typespec");
            if (type->object_type() == OT::LogicTypespec && element) {
                // The ranges go down to the bits, so leave out those inside an element.
                uint64_t inside = 1;
                while (!ranges.empty() && inside < packed_width(element)) {
                    const auto b = bounds(ranges.back());
                    if (!b) return false;
                    inside *= extent(*b);
                    ranges.pop_back();
                }
            }
            const auto expand = [&](auto&& self, size_t dim, const std::string& prefix, uint32_t at) -> bool {
                if (dim == ranges.size()) {
                    if (element) return packed_bits(element, prefix, at, out);
                    out.push_back({prefix, at});
                    return true;
                }
                const auto range = bounds(ranges[dim]);
                if (!range) return false;
                uint32_t step = element ? packed_width(element) : 1;
                for (size_t inner = dim + 1; inner < ranges.size(); ++inner) {
                    const auto b = bounds(ranges[inner]);
                    if (!b) return false;
                    step *= extent(*b);
                }
                for (uint32_t i = 0; i < extent(*range); ++i) {
                    const int64_t index = range->left >= range->right ? range->right + i : range->right - i;
                    if (!self(self, dim + 1, prefix + "[" + std::to_string(index) + "]", at + i * step)) return false;
                }
                return true;
            };
            return expand(expand, 0, name, offset);
        }
        case OT::EnumTypespec: {
            if (Node* base = ref(type, "Base_typespec")) return packed_bits(base, name, offset, out);
            for (uint32_t i = 0; i < 32; ++i) out.push_back({name + "[" + std::to_string(i) + "]", offset + i});
            return true;
        }
        case OT::StructTypespec: {
            if (!type->get_field_bool("VpiPacked")) return false;
            const auto members = list(type, "Members");
            for (size_t i = members.size(); i-- > 0;) {
                const size_t before = out.size();
                if (!packed_bits(ref(members[i], "Typespec"), name + "." + members[i]->name(), offset, out)) return false;
                offset += static_cast<uint32_t>(out.size() - before);
            }
            return true;
        }
        case OT::UnionTypespec: {
            const auto members = list(type, "Members");
            if (!type->get_field_bool("VpiPacked") || members.empty()) return false;
            return packed_bits(ref(members[0], "Typespec"), name + "." + members[0]->name(), offset, out);
        }
        default: break;
    }
    uint32_t width = 0;
    switch (type->object_type()) {
        case OT::ByteTypespec: width = 8; break;
        case OT::ShortIntTypespec: width = 16; break;
        case OT::IntTypespec: case OT::IntegerTypespec: width = 32; break;
        case OT::LongIntTypespec: case OT::TimeTypespec: width = 64; break;
        default: return false;
    }
    for (uint32_t i = 0; i < width; ++i) out.push_back({name + "[" + std::to_string(i) + "]", offset + i});
    return true;
}

/// Points for the bits of a signal, unless it is constant, not integral, or too wide to be worth it.
void Planner::toggles(Node* n, bool port) {
    if (!opts_.toggle || !n->line_no || !covered(n) || n->get_field_bool("VpiConstantVariable")) return;
    const std::string name = tail_name(n->name());
    if (!opts_.underscore && (name.starts_with('_') || scope_.blocks.find("._") != std::string::npos || scope_.blocks.starts_with('_'))) return;
    const bool array = n->object_type() == OT::ArrayVar || n->object_type() == OT::ArrayNet || n->object_type() == OT::RegArray;
    Node* element = n;
    std::vector<Bounds> dims;
    if (array) {
        if (const auto kind = n->get_field_int("VpiArrayType"); kind != 0 && kind != 1) return;
        for (Node* r : list(n, "Ranges")) {
            const auto b = bounds(r);
            if (!b) return;
            dims.push_back(*b);
        }
        for (const char* field : {"Variables", "Regs", "Nets"})
            if (const auto inner = list(n, field); !inner.empty()) { element = inner[0]; break; }
        if (element == n || dims.empty()) return;
    }
    Node* const type = resolved_type(ref(element, "Typespec"));
    if (!type) return;
    if (!port) {
        // Integers, times and enumerations count as data, not as signals.
        switch (type->object_type()) {
            case OT::LogicTypespec: case OT::BitTypespec: case OT::PackedArrayTypespec: case OT::StructTypespec: case OT::UnionTypespec: break;
            case OT::EnumTypespec: break;
            default: return;
        }
    }
    std::vector<Bit> bits;
    if (!packed_bits(type, "", 0, bits) || bits.empty()) return;
    uint64_t elements = 1;
    for (const auto& d : dims) elements *= extent(d);
    if (elements * bits.size() > opts_.max_width) return;
    std::stable_sort(bits.begin(), bits.end(), [](const Bit& a, const Bit& b) { return a.offset < b.offset; });
    CoverageToggle toggle;
    toggle.variable = n;
    toggle.point = static_cast<int>(plan_.points.size());
    for (uint32_t e = 0; e < elements; ++e) {
        std::string index;
        uint32_t rest = e;
        for (size_t d = dims.size(); d-- > 0;) {
            const uint32_t size = extent(dims[d]);
            index = "[" + std::to_string(std::min(dims[d].left, dims[d].right) + rest % size) + "]" + index;
            rest /= size;
        }
        for (const auto& bit : bits) {
            for (const char* edge : {":0->1", ":1->0"}) add("toggle", scope_.blocks + name + index + bit.name + edge, start(n), {});
            toggle.bits.push_back({e, bit.offset});
        }
    }
    plan_.toggles.push_back(std::move(toggle));
}

/// States and transitions of the state machines in a scope.
void Planner::machines(Node* n) {
    if (!opts_.fsm) return;
    const auto marked = [&](const Node* v, std::string_view mark) {
        const Place name{v->file, v->line_no, v->column_no + static_cast<uint32_t>(tail_name(v->name()).size())};
        const auto next = source_.token_after(name.file, name.line, name.column);
        return next && rules_.machine_mark(mark, name, *next);
    };
    const MachineQuery query{types_, rules_.register_modules(), [&](const Node* v) { return marked(v, "fsm_arc_include_cond"); }};
    for (const auto& found : find_machines(n, query)) {
        // Verilator looks for machines after it has merged the design into one module, unless told not to.
        const std::string prefix = root_.empty() ? "" : root_ + ".";
        const std::string path = scope_.hier.starts_with(prefix) ? scope_.hier.substr(prefix.size()) : scope_.hier;
        const std::string name = path + "." + scope_.blocks + tail_name(found.variable->name());
        const Scope outer = scope_;
        if (opts_.keep_modules) scope_.hier += "." + path;
        else {
            scope_.hier = prefix + "TOP";
            scope_.page = "$root";
        }
        // `unique` and `priority` come before the statement proper.
        Place at = start(found.site);
        const std::string_view text = source_.row(at.file, at.line);
        if (at.column && at.column <= text.size() && (text.substr(at.column - 1).starts_with("uni") || text.substr(at.column - 1).starts_with("pri"))) {
            const auto kind = found.site->object_type() == OT::CaseStmt ? found.site->get_field_int("VpiCaseType") : 0;
            if (auto keyword = source_.find(at.file, at.line, at.column, kind == 0 ? "if" : kind == 2 ? "casex" : kind == 3 ? "casez" : "case")) at = *keyword;
        }
        const auto point = [&](std::string_view kind, const std::string& comment, const std::string& from, const std::string& to, const std::string& tag) {
            const int index = add(kind, name + "::" + comment, at, {});
            auto& key = plan_.points[static_cast<size_t>(index)].key;
            key += field("Fv", name);
            if (!from.empty()) key += field("Ff", from);
            key += field("Ft", to);
            if (!tag.empty()) key += field("Fg", tag);
            return index;
        };
        CoverageMachine machine;
        machine.variable = found.variable;
        machine.reset = found.reset;
        machine.reset_low = found.reset_low;
        for (const auto& s : found.states) machine.states.push_back({s.value, point("fsm_state", s.label, "", s.label, "")});
        const std::string reset = marked(found.variable, "fsm_reset_arc") ? "reset_include" : "reset";
        for (const auto& arc : found.arcs) {
            const std::string& to = found.states[arc.target].label;
            CoverageMachine::Arc out{static_cast<int>(arc.source), static_cast<int>(arc.target), 0};
            switch (arc.from) {
                case MachineArc::From::State: {
                    const std::string& from = found.states[arc.source].label;
                    out.point = point("fsm_arc", from + "->" + to, from, to, "");
                    break;
                }
                case MachineArc::From::Reset:
                    out.source = CoverageMachine::kReset;
                    out.point = point("fsm_arc", "ANY->" + to + "[" + reset + "]", "ANY", to, reset);
                    break;
                case MachineArc::From::Default:
                    out.source = CoverageMachine::kDefault;
                    out.point = point("fsm_arc", "default->" + to, "default", to, "default");
                    break;
            }
            machine.arcs.push_back(out);
        }
        scope_ = outer;
        const Node* body = ref(found.trigger, "Stmt");
        while (body && body->object_type() == OT::EventControl) body = ref(body, "Stmt");
        plan_.clocked[first_leaf(body)].push_back(static_cast<int>(plan_.machines.size()));
        plan_.machines.push_back(std::move(machine));
    }
}

void Planner::initializer(Node* variable) {
    Node* value = ref(variable, "Expr");
    if (!value || !opts_.line || !covered(variable) || value->object_type() == OT::DelayControl) return;
    Place at = operator_place(value);
    if (!value->line_no) {
        at = start(variable);
        if (auto sign = source_.find(at.file, at.line, at.column, "="))
            if (auto first = source_.token_after(sign->file, sign->line, sign->column + 1)) at = *first;
    }
    Block own{at.file, {}, true};
    expression(value, {}, own, true);
    track(own, at);
    const int point = add_block("block", at, own);
    if (scope_.in_class && variable->get_field_bool("VpiAutomatic")) plan_.constructed[scope_.node].push_back(point);
    else plan_.startup.push_back(point);
}

void Planner::task_or_function(Node* n) {
    if (!n || !done_.insert(n).second) return;
    Node* body = ref(n, "Stmt");
    if (!body || !n->line_no) return;
    types_.enter(n);
    Place at = start(n);
    const std::string name = tail_name(n->name());
    if (auto token = source_.find(at.file, at.line, at.column, name)) at = *token;
    procedure(n, body, at);
}

void Planner::items(Node* n) {
    types_.enter(n);
    std::set<std::string> ports;
    for (Node* p : list(n, "Ports")) ports.insert(p->name());
    for (const char* kind : {"Variables", "Nets"})
        for (Node* v : list(n, kind)) {
            initializer(v);
            toggles(v, ports.contains(v->name()));
        }
    for (Node* a : list(n, "Assertions"))
        if (a->object_type() == OT::Cover) cover(a, ref(a, "VpiProperty"), ref(a, "Stmt"));
    for (Node* a : list(n, "Cont_assigns")) {
        types_.enter(n);
        Block own = block_at(a);
        each_child(a, [&](Node* child, std::string_view name) { expression(child, {a, false}, own, name == "Rhs"); });
    }
    for (Node* p : list(n, "Process")) {
        types_.enter(n);
        Place at = start(p);
        procedure(p, ref(p, "Stmt"), at);
    }
    machines(n);
    for (Node* f : list(n, "Task_funcs")) task_or_function(f);
    for (Node* c : list(n, "Class_defns")) class_definition(c);
    const Scope outer = scope_;
    for (Node* array : list(n, "Gen_scope_arrays"))
        for (Node* g : list(array, "Gen_scopes")) {
            scope_.node = g;
            std::string name = tail_name(g->name());
            // A block that stands alone is not part of a generate construct, although it is numbered like one.
            if (name.starts_with("genblk") && !name.ends_with(']') && (!list(g, "Variables").empty() || !list(g, "Nets").empty())) {
                const std::string lead = source_.before(g->file, g->line_no, g->column_no);
                if (!lead.empty() && !lead.ends_with(')') && !lead.ends_with(':') && !lead.ends_with("else")) name = "unnamedblk" + std::to_string(++unnamed_);
            }
            scope_.blocks = outer.blocks + name + ".";
            items(g);
        }
    scope_ = outer;
    for (const char* kind : {"Modules", "Interfaces", "Programs"})
        for (Node* child : list(n, kind)) instance(child, outer.hier + "." + outer.blocks + tail_name(child->name()));
    scope_ = outer;
}

void Planner::instance(Node* n, const std::string& hier) {
    const Scope outer = scope_;
    scope_ = {n, module_name(n), hier, {}, false, false};
    scope_.off = rules_.module_off(scope_.page);
    const int unnamed = std::exchange(unnamed_, 0);
    items(n);
    unnamed_ = unnamed;
    scope_ = outer;
}

void Planner::class_definition(Node* n) {
    if (!n || n->file.empty() || !done_.insert(n).second) return;
    const Scope outer = scope_;
    std::string full = n->full_name();
    if (full.empty()) full = n->name();
    if (full.starts_with("std::")) return;
    const auto split = full.rfind("::");
    const std::string name = split == std::string::npos ? full : full.substr(split + 2);
    std::string owner = split == std::string::npos ? "$unit" : full.substr(0, split);
    if (const auto at = owner.rfind('@'); at != std::string::npos) owner.erase(0, at + 1);
    scope_ = {n, name, (root_.empty() ? "" : root_ + ".") + owner + "::" + name + "__Vclpkg", {}, true, false};
    types_.enter(n);
    for (Node* v : list(n, "Variables")) initializer(v);
    bool constructor = false;
    for (Node* f : list(n, "Task_funcs")) {
        constructor |= f->name() == "new";
        task_or_function(f);
    }
    if (!constructor && opts_.line && covered(n)) {
        Block own = block_at(n);
        track(own, start(n));
        plan_.constructed[n].push_back(add_block("block", start(n), own));
    }
    scope_ = outer;
}

CoveragePlan Planner::run() {
    for (const auto& path : opts_.rules) {
        std::string error;
        if (!rules_.read(path, error)) plan_.errors.push_back(std::move(error));
    }
    for (Node* design : db_.designs()) {
        for (Node* top : list(design, "TopModules"))
            for (Node* a : list(top, "Attributes"))
                if (const std::string name = a->name(); name.starts_with("vfe.pragma.")) rules_.pragma(a, std::string_view(name).substr(11));
        rules_.finish();
        const std::string prefix = root_.empty() ? "" : root_ + ".";
        for (Node* p : list(design, "AllPackages")) {
            if (p->file.empty() || p->name() == "std") continue;
            scope_ = {p, tail_name(p->name()), prefix + tail_name(p->name()), {}, false, false};
            for (Node* v : list(p, "Variables")) initializer(v);
            for (Node* f : list(p, "Task_funcs")) task_or_function(f);
        }
        for (Node* top : list(design, "TopModules")) instance(top, prefix + tail_name(top->name()));
        for (Node* c : list(design, "AllClasses")) class_definition(c);
        scope_ = {design, "$unit", prefix + "$unit", {}, false, false};
        for (Node* f : list(design, "Task_funcs")) task_or_function(f);
    }
    return std::move(plan_);
}

} // namespace

bool parse_coverage_option(std::span<const char* const> args, size_t& i, CoverageOptions& options) {
    const std::string_view arg = args[i];
    static constexpr std::pair<std::string_view, bool CoverageOptions::*> flags[] = {
        {"--coverage-line", &CoverageOptions::line},     {"--coverage-toggle", &CoverageOptions::toggle},
        {"--coverage-user", &CoverageOptions::user},     {"--coverage-expr", &CoverageOptions::expr},
        {"--coverage-fsm", &CoverageOptions::fsm},       {"--coverage-underscore", &CoverageOptions::underscore},
        {"--trace-coverage", &CoverageOptions::trace},
        {"--coverage-keep-modules", &CoverageOptions::keep_modules}};
    for (const auto& [name, flag] : flags)
        if (arg == name) { options.*flag = true; ++i; return true; }
    if (i + 1 >= args.size()) return false;
    const std::string_view value = args[i + 1];
    if (arg == "--coverage-rules") options.rules.emplace_back(value);
    else if (arg == "--coverage-expr-max" || arg == "--coverage-max-width") {
        uint32_t& limit = arg == "--coverage-expr-max" ? options.expr_max : options.max_width;
        const auto [end, code] = std::from_chars(value.data(), value.data() + value.size(), limit);
        if (code != std::errc{} || end != value.data() + value.size()) return false;
    } else return false;
    i += 2;
    return true;
}

CoveragePlan plan_coverage(const UhdmDatabase& db, const CoverageOptions& options, const std::string& scope_root,
                           const CoverageTypes& types) {
    return Planner(db, options, scope_root, types).run();
}

} // namespace velosim::compiler
